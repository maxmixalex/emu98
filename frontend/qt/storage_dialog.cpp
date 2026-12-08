#include "storage_dialog.hpp"
#include "localization.hpp"

#include <QFile>
#include <QFileDialog>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QSignalBlocker>
#include <QPushButton>
#include <QStyle>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>
#include <QVBoxLayout>

#include <algorithm>
#include <map>
#include <set>
#include <utility>

namespace emu98::desktop {
namespace {
constexpr int path_role = Qt::UserRole + 1;
bool filter_item(QTreeWidgetItem& item, const QString& query) {
    bool child_matches = false;
    for (int i = 0; i < item.childCount(); ++i)
        if (filter_item(*item.child(i), query))
            child_matches = true;
    const bool matches = !item.parent() || query.isEmpty() || child_matches ||
                         item.data(0, path_role).toString().contains(query, Qt::CaseInsensitive);
    item.setHidden(!matches);
    if (!query.isEmpty() && child_matches)
        item.setExpanded(true);
    return matches;
}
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

StoragePanel::StoragePanel(SessionRuntime& runtime, std::function<void(bool)> on_busy,
                           std::function<void()> on_import, QWidget* parent)
    : QWidget(parent), runtime_(runtime), on_busy_(std::move(on_busy)) {
    setObjectName(QStringLiteral("storage-panel"));
    setMinimumWidth(220);
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(6, 6, 6, 6);
    auto* bar = new QHBoxLayout;
    refresh_ = caption(new QPushButton(this), "Refresh");
    refresh_->setObjectName(QStringLiteral("storage-refresh"));
    refresh_->setIcon(style()->standardIcon(QStyle::SP_BrowserReload));
    import_ = caption(new QPushButton(this), "Import…");
    import_->setIcon(style()->standardIcon(QStyle::SP_DialogOpenButton));
    export_ = caption(new QPushButton(this), "Export…");
    export_->setObjectName(QStringLiteral("storage-export"));
    export_->setIcon(style()->standardIcon(QStyle::SP_DialogSaveButton));
    hint(export_, "Export a supported guest 8.3 file to a new local file");
    bar->addWidget(refresh_);
    bar->addWidget(import_);
    bar->addWidget(export_);
    bar->addStretch();
    layout->addLayout(bar);
    filter_ = placeholder(new QLineEdit(this), "Filter files");
    filter_->setObjectName(QStringLiteral("storage-filter"));
    filter_->setClearButtonEnabled(true);
    layout->addWidget(filter_);
    tree_ = new QTreeWidget(this);
    tree_->setObjectName(QStringLiteral("storage-tree"));
    tree_->setColumnCount(2);
    tree_->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    tree_->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    tree_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tree_->setSelectionMode(QAbstractItemView::SingleSelection);
    tree_->setAlternatingRowColors(true);
    layout->addWidget(tree_, 1);
    status_ = new QLabel(this);
    status_->setObjectName(QStringLiteral("storage-status"));
    status_->setWordWrap(true);
    status_->setTextFormat(Qt::PlainText);
    layout->addWidget(status_);
    connect(refresh_, &QPushButton::clicked, this, [this] { reload(); });
    connect(export_, &QPushButton::clicked, this, [this] { export_selected(); });
    connect(import_, &QPushButton::clicked, this,
            [callback = std::move(on_import)] { callback(); });
    connect(tree_, &QTreeWidget::itemSelectionChanged, this, [this] { update_controls(); });
    connect(filter_, &QLineEdit::textChanged, this, [this] { apply_filter(); });
    connect(&timer_, &QTimer::timeout, this, [this] { poll(); });
    timer_.start(20);
    retranslate();
    update_controls();
}

void StoragePanel::retranslate() {
    retranslate_children(this);
    tree_->setHeaderLabels({ui("Name"), ui("Bytes")});
    if (tree_->topLevelItemCount())
        tree_->topLevelItem(0)->setText(0, ui("Storage memory"));
    if (!busy() && !catalog_valid_ && entries_.empty())
        status_->setText(loaded_ ? ui("Refresh to read storage") : ui("No ROM"));
    else if (catalog_valid_ && !busy())
        status_->setText(ui("Free: %1 KiB").arg(capacity_ / 1024.0, 0, 'f', 1));
}

void StoragePanel::set_loaded(bool loaded) {
    loaded_ = loaded;
    if (!loaded_)
        invalidate();
    update_controls();
}

void StoragePanel::set_available(bool available) {
    available_ = available;
    update_controls();
}

void StoragePanel::set_import_allowed(bool allowed) {
    import_allowed_ = allowed;
    update_controls();
}

void StoragePanel::invalidate() {
    if (busy())
        return;
    catalog_valid_ = false;
    entries_.clear();
    tree_->clear();
    filter_->clear();
    status_->setText(loaded_ ? ui("Refresh to read storage") : ui("No ROM"));
    update_controls();
}

bool StoragePanel::busy() const {
    return catalog_.has_value() || export_task_.has_value();
}

std::optional<std::size_t> StoragePanel::selected() const {
    if (auto* item = tree_->currentItem(); catalog_valid_ && item && !item->isHidden()) {
        bool ok = false;
        const auto index = item->data(0, Qt::UserRole).toULongLong(&ok);
        if (ok && index < entries_.size())
            return std::size_t(index);
    }
    return std::nullopt;
}

void StoragePanel::update_controls() {
    const auto row = selected();
    const bool available = loaded_ && available_ && !busy();
    refresh_->setEnabled(available);
    import_->setEnabled(available && import_allowed_);
    tree_->setEnabled(available);
    filter_->setEnabled(available && catalog_valid_);
    export_->setEnabled(available && row && exportable(entries_[*row]));
}

void StoragePanel::reload() {
    if (busy() || !loaded_ || !available_)
        return;
    // Keep the old tree while reading; preserve its selection and open folders on success.
    catalog_valid_ = false;
    on_busy_(true);
    try {
        catalog_.emplace(
            runtime_.submit([](Session& session) { return session.storage_catalog(); }));
        status_->setText(ui("Reading…"));
    } catch (const std::exception& e) {
        entries_.clear();
        tree_->clear();
        on_busy_(false);
        status_->setText(QString::fromUtf8(e.what()));
    }
    update_controls();
}

void StoragePanel::export_selected() {
    const auto row = selected();
    if (busy() || !loaded_ || !available_ || !row || !exportable(entries_[*row]))
        return;
    const auto entry = entries_[*row];
    const auto path =
        QFileDialog::getSaveFileName(this, ui("Export file"), QString::fromStdString(entry.name),
                                     {}, nullptr, QFileDialog::DontConfirmOverwrite);
    if (path.isEmpty())
        return;
    const auto guest = entry.directory.empty() ? entry.name : entry.directory + "/" + entry.name;
    on_busy_(true);
    try {
        output_ = path;
        export_task_.emplace(
            runtime_.submit([guest](Session& session) { return session.export_storage(guest); }));
        status_->setText(ui("Exporting…"));
    } catch (const std::exception& e) {
        on_busy_(false);
        status_->setText(QString::fromUtf8(e.what()));
    }
    update_controls();
}

void StoragePanel::populate() {
    const QSignalBlocker block(tree_);
    const auto selected_path = tree_->currentItem()
                                   ? tree_->currentItem()->data(0, path_role).toString()
                                   : QString{};
    std::set<QString> expanded;
    for (QTreeWidgetItemIterator it(tree_); *it; ++it)
        if ((*it)->isExpanded())
            expanded.insert((*it)->data(0, path_role).toString());
    tree_->clear();
    auto* root = new QTreeWidgetItem(tree_, {ui("Storage memory")});
    root->setIcon(0, style()->standardIcon(QStyle::SP_DriveHDIcon));
    root->setData(0, path_role, QStringLiteral("/"));
    std::map<QString, QTreeWidgetItem*> folders;
    for (std::size_t i = 0; i < entries_.size(); ++i) {
        const auto& entry = entries_[i];
        auto* parent = root;
        QString path;
        for (const auto& part :
             QString::fromStdString(entry.directory).split(QLatin1Char('/'), Qt::SkipEmptyParts)) {
            path += QLatin1Char('/') + part;
            auto& folder = folders[path];
            if (!folder) {
                folder = new QTreeWidgetItem(parent, {part});
                folder->setIcon(0, style()->standardIcon(QStyle::SP_DirIcon));
                folder->setData(0, path_role, path);
            }
            parent = folder;
        }
        auto* item = new QTreeWidgetItem(
            parent, {QString::fromStdString(entry.name), QString::number(entry.size)});
        item->setData(0, Qt::UserRole, qulonglong(i));
        item->setData(0, path_role, path + QLatin1Char('/') + QString::fromStdString(entry.name));
        item->setIcon(0, style()->standardIcon(QStyle::SP_FileIcon));
    }
    root->setExpanded(true);
    for (QTreeWidgetItemIterator it(tree_); *it; ++it) {
        const auto path = (*it)->data(0, path_role).toString();
        if (expanded.contains(path))
            (*it)->setExpanded(true);
        if (path == selected_path)
            tree_->setCurrentItem(*it);
    }
    apply_filter();
}

void StoragePanel::apply_filter() {
    const auto query = filter_->text().trimmed();
    for (int i = 0; i < tree_->topLevelItemCount(); ++i)
        filter_item(*tree_->topLevelItem(i), query);
    update_controls();
}

void StoragePanel::poll() {
    using namespace std::chrono_literals;
    const bool was_busy = busy();
    try {
        if (catalog_ && catalog_->wait_for(0ms) == std::future_status::ready) {
            auto task = std::move(*catalog_);
            catalog_.reset();
            auto catalog = task.get();
            entries_ = std::move(catalog.entries);
            capacity_ = catalog.free_bytes;
            catalog_valid_ = true;
            populate();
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
        if (!catalog_valid_) {
            entries_.clear();
            tree_->clear();
        }
        status_->setText(QString::fromUtf8(e.what()));
    }
    if (was_busy && !busy())
        on_busy_(false);
    update_controls();
}
} // namespace emu98::desktop
