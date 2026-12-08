#include "storage_dialog.hpp"
#include "localization.hpp"

#include <QCloseEvent>
#include <QFile>
#include <QFileDialog>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

#include <algorithm>

namespace emu98::desktop {
namespace {
bool component(std::string_view name, std::size_t maximum) {
    return !name.empty() && name.size() <= maximum && std::ranges::all_of(name, [](char c) {
        return (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
    });
}
bool exportable(const UsbEntry& entry) {
    const auto dot = entry.name.find('.');
    return entry.size > 0 && entry.size <= 768 * 1024 &&
           (entry.directory.empty() || component(entry.directory, 8)) && dot != std::string::npos &&
           component(std::string_view(entry.name).substr(0, dot), 8) &&
           component(std::string_view(entry.name).substr(dot + 1), 3);
}
} // namespace

StorageDialog::StorageDialog(SessionRuntime& runtime, QWidget* parent)
    : QDialog(parent), runtime_(runtime) {
    setObjectName(QStringLiteral("storage-dialog"));
    setWindowTitle(ui("Storage"));
    resize(580, 420);
    auto* layout = new QVBoxLayout(this);
    table_ = new QTableWidget(0, 3, this);
    table_->setObjectName(QStringLiteral("storage-table"));
    table_->setHorizontalHeaderLabels({ui("Folder"), ui("Name"), ui("Bytes")});
    table_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    table_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    table_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    table_->verticalHeader()->hide();
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->setSelectionMode(QAbstractItemView::SingleSelection);
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    layout->addWidget(table_, 1);
    auto* bar = new QHBoxLayout;
    status_ = new QLabel(this);
    status_->setObjectName(QStringLiteral("storage-status"));
    status_->setWordWrap(true);
    refresh_ = new QPushButton(ui("Refresh"), this);
    refresh_->setObjectName(QStringLiteral("storage-refresh"));
    export_ = new QPushButton(ui("Export…"), this);
    export_->setObjectName(QStringLiteral("storage-export"));
    export_->setToolTip(ui("Export a supported guest 8.3 file to a new local file"));
    close_ = new QPushButton(ui("Close"), this);
    close_->setObjectName(QStringLiteral("storage-close"));
    bar->addWidget(status_, 1);
    bar->addWidget(refresh_);
    bar->addWidget(export_);
    bar->addWidget(close_);
    layout->addLayout(bar);
    connect(refresh_, &QPushButton::clicked, this, [this] { reload(); });
    connect(export_, &QPushButton::clicked, this, [this] { export_selected(); });
    connect(close_, &QPushButton::clicked, this, [this] { reject(); });
    connect(table_, &QTableWidget::itemSelectionChanged, this, [this] { update_controls(); });
    connect(&timer_, &QTimer::timeout, this, [this] { poll(); });
    timer_.start(20);
    reload();
}

bool StorageDialog::busy() const {
    return catalog_.has_value() || export_task_.has_value();
}

void StorageDialog::update_controls() {
    const auto row = table_->currentRow();
    refresh_->setEnabled(!busy());
    close_->setEnabled(!busy());
    table_->setEnabled(!busy());
    export_->setEnabled(!busy() && row >= 0 && std::size_t(row) < entries_.size() &&
                        exportable(entries_[std::size_t(row)]));
}

void StorageDialog::reload() {
    if (busy())
        return;
    entries_.clear();
    table_->setRowCount(0);
    try {
        catalog_.emplace(
            runtime_.submit([](Session& session) { return session.storage_catalog(); }));
        status_->setText(ui("Reading…"));
    } catch (const std::exception& e) {
        status_->setText(QString::fromUtf8(e.what()));
    }
    update_controls();
}

void StorageDialog::export_selected() {
    const auto row = table_->currentRow();
    if (busy() || row < 0 || std::size_t(row) >= entries_.size())
        return;
    const auto& entry = entries_[std::size_t(row)];
    if (!exportable(entry))
        return;
    const auto path =
        QFileDialog::getSaveFileName(this, ui("Export file"), QString::fromStdString(entry.name),
                                     {}, nullptr, QFileDialog::DontConfirmOverwrite);
    if (path.isEmpty())
        return;
    const auto guest = entry.directory.empty() ? entry.name : entry.directory + "/" + entry.name;
    try {
        output_ = path;
        export_task_.emplace(
            runtime_.submit([guest](Session& session) { return session.export_storage(guest); }));
        status_->setText(ui("Exporting…"));
    } catch (const std::exception& e) {
        status_->setText(QString::fromUtf8(e.what()));
    }
    update_controls();
}

void StorageDialog::poll() {
    using namespace std::chrono_literals;
    try {
        if (catalog_ && catalog_->wait_for(0ms) == std::future_status::ready) {
            auto task = std::move(*catalog_);
            catalog_.reset();
            auto catalog = task.get();
            entries_ = std::move(catalog.entries);
            capacity_ = catalog.free_bytes;
            table_->setRowCount(0);
            table_->setRowCount(int(entries_.size()));
            for (std::size_t i = 0; i < entries_.size(); ++i) {
                const auto& entry = entries_[i];
                table_->setItem(int(i), 0,
                                new QTableWidgetItem(QString::fromStdString(entry.directory)));
                table_->setItem(int(i), 1,
                                new QTableWidgetItem(QString::fromStdString(entry.name)));
                table_->setItem(int(i), 2, new QTableWidgetItem(QString::number(entry.size)));
            }
            status_->setText(ui("Free: %1 KiB").arg(capacity_ / 1024.0, 0, 'f', 1));
        }
        if (export_task_ && export_task_->wait_for(0ms) == std::future_status::ready) {
            auto task = std::move(*export_task_);
            export_task_.reset();
            const auto blob = task.get();
            QFile file(output_);
            if (!file.open(QIODevice::WriteOnly | QIODevice::NewOnly))
                throw Fault(ui("Output exists or is not writable").toStdString());
            if (file.write(reinterpret_cast<const char*>(blob.data()), qint64(blob.size())) !=
                    qint64(blob.size()) ||
                !file.flush()) {
                file.close();
                file.remove();
                throw Fault(ui("Export write failed").toStdString());
            }
            status_->setText(ui("Exported %1 bytes").arg(qulonglong(blob.size())));
        }
    } catch (const std::exception& e) {
        status_->setText(QString::fromUtf8(e.what()));
    }
    update_controls();
}

void StorageDialog::reject() {
    if (!busy())
        QDialog::reject();
}

void StorageDialog::closeEvent(QCloseEvent* event) {
    if (busy())
        event->ignore();
    else
        QDialog::closeEvent(event);
}
} // namespace emu98::desktop
