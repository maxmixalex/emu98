#include "storage_dialog.hpp"
#include "localization.hpp"

#include <QAction>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QHeaderView>
#include <QInputDialog>
#include <QItemSelectionModel>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QSignalBlocker>
#include <QPushButton>
#include <QStyle>
#include <QStringList>
#include <QTemporaryDir>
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
// QTreeWidget::selectedItems() omits hidden items. Destructive operations
// and import destination selection must consider the complete selection.
QList<QTreeWidgetItem*> all_selected_items(QTreeWidget& tree) {
    QList<QTreeWidgetItem*> result;
    for (QTreeWidgetItemIterator it(&tree, QTreeWidgetItemIterator::Selected); *it; ++it)
        result.push_back(*it);
    return result;
}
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
bool host_component(std::string_view name) {
    // Win32 reserves these names even with an extension; enforce portable output names.
    return name != "CON" && name != "PRN" && name != "AUX" && name != "NUL" &&
           !(name.size() == 4 && (name.starts_with("COM") || name.starts_with("LPT")) &&
             name.back() >= '1' && name.back() <= '9');
}
bool filename_component(std::string_view name) {
    const auto dot = name.find('.');
    return dot != std::string_view::npos && component(name.substr(0, dot), 8) &&
           component(name.substr(dot + 1), 3);
}
bool exportable(const UsbEntry& entry) {
    const auto dot = entry.name.find('.');
    return entry.size > 0 && entry.size <= 768 * 1024 &&
           (entry.directory.empty() || component(entry.directory, 8)) &&
           filename_component(entry.name) &&
           host_component(std::string_view(entry.name).substr(0, dot)) &&
           host_component(entry.directory);
}
void write_new_file(const QString& path, std::span<const u8> bytes) {
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::NewOnly))
        throw Fault(ui("Output exists or is not writable").toStdString());
    if (file.write(reinterpret_cast<const char*>(bytes.data()), qint64(bytes.size())) !=
            qint64(bytes.size()) ||
        !file.flush()) {
        file.close();
        file.remove();
        throw Fault(ui("Export write failed").toStdString());
    }
}
} // namespace

std::vector<std::size_t> selected_storage_rows(QTreeWidget& tree, std::size_t entry_count) {
    std::vector<std::size_t> rows;
    for (QTreeWidgetItemIterator it(&tree); *it; ++it) {
        const auto* item = *it;
        bool ok = false;
        const auto index = item->data(0, Qt::UserRole).toULongLong(&ok);
        if (!ok || index >= entry_count || item->isHidden())
            continue;
        for (const auto* ancestor = item; ancestor; ancestor = ancestor->parent()) {
            if (ancestor->isSelected()) {
                rows.push_back(std::size_t(index));
                break;
            }
        }
    }
    return rows;
}

void render_storage_tree(QTreeWidget& tree, std::span<const UsbEntry> entries) {
    auto* root = new QTreeWidgetItem(&tree, {ui("Storage memory")});
    root->setIcon(0, tree.style()->standardIcon(QStyle::SP_DriveHDIcon));
    root->setData(0, path_role, QStringLiteral("/"));
    std::map<QString, QTreeWidgetItem*> folders;
    for (std::size_t i = 0; i < entries.size(); ++i) {
        const auto& entry = entries[i];
        auto* parent = root;
        QString path;
        for (const auto& part :
             QString::fromStdString(entry.directory).split(QLatin1Char('/'), Qt::SkipEmptyParts)) {
            path += QLatin1Char('/') + part;
            auto& folder = folders[path];
            if (!folder) {
                folder = new QTreeWidgetItem(parent, {part});
                folder->setIcon(0, tree.style()->standardIcon(QStyle::SP_DirIcon));
                folder->setData(0, path_role, path);
            }
            parent = folder;
        }
        if (entry.name.empty())
            continue;
        auto* item = new QTreeWidgetItem(
            parent, {QString::fromStdString(entry.name), QString::number(entry.size)});
        item->setData(0, Qt::UserRole, qulonglong(i));
        item->setData(0, path_role, path + QLatin1Char('/') + QString::fromStdString(entry.name));
        item->setIcon(0, tree.style()->standardIcon(QStyle::SP_FileIcon));
    }
    root->setExpanded(true);
}

std::optional<StorageSelection> storage_delete_selection(QTreeWidget& tree,
                                                         std::span<const UsbEntry> entries) {
    const auto selected = all_selected_items(tree);
    if (selected.isEmpty() || selected.size() > qsizetype(Session::export_file_limit))
        return std::nullopt;
    StorageSelection result{StorageEdit::delete_files, {}};
    for (const auto* item : selected) {
        if (item->isHidden())
            return std::nullopt;
        bool ok = false;
        const auto index = item->data(0, Qt::UserRole).toULongLong(&ok);
        if (ok && index < entries.size()) {
            const auto& entry = entries[std::size_t(index)];
            if (!exportable(entry))
                return std::nullopt;
            result.paths.push_back(entry.directory.empty() ? entry.name
                                                           : entry.directory + "/" + entry.name);
        } else if (selected.size() == 1 && item->parent() && !item->childCount()) {
            const auto path = item->data(0, path_role).toString().mid(1).toStdString();
            if (!component(path, 8) || !std::ranges::any_of(entries, [&](const UsbEntry& entry) {
                    return entry.directory == path && entry.name.empty() && entry.size == 0;
                }))
                return std::nullopt;
            result.edit = StorageEdit::delete_empty_directory;
            result.paths.push_back(path);
        } else {
            // Do not treat a selected folder or root as recursive deletion.
            return std::nullopt;
        }
    }
    return result;
}

std::optional<std::string> storage_import_directory(QTreeWidget& tree,
                                                    std::span<const UsbEntry> entries) {
    const auto selected = all_selected_items(tree);
    if (selected.isEmpty())
        return std::string{};
    if (selected.size() != 1 || selected.front()->isHidden())
        return std::nullopt;
    const auto* item = selected.front();
    if (!item->parent())
        return std::string{};
    bool ok = false;
    const auto index = item->data(0, Qt::UserRole).toULongLong(&ok);
    auto directory = ok && index < entries.size()
                         ? entries[std::size_t(index)].directory
                         : item->data(0, path_role).toString().mid(1).toStdString();
    if (directory.empty() ||
        (component(directory, 8) && std::ranges::any_of(entries, [&](const UsbEntry& entry) {
             return entry.directory == directory && entry.name.empty() && entry.size == 0;
         })))
        return directory;
    return std::nullopt;
}

std::optional<StorageSelection> storage_rename_selection(QTreeWidget& tree,
                                                         std::span<const UsbEntry> entries) {
    const auto selected = all_selected_items(tree);
    if (selected.size() != 1 || selected.front()->isHidden() || !selected.front()->parent())
        return std::nullopt;
    const auto* item = selected.front();
    bool ok = false;
    const auto index = item->data(0, Qt::UserRole).toULongLong(&ok);
    if (ok && index < entries.size()) {
        const auto& entry = entries[std::size_t(index)];
        if (!exportable(entry))
            return std::nullopt;
        return StorageSelection{
            StorageEdit::rename_file,
            {entry.directory.empty() ? entry.name : entry.directory + "/" + entry.name}};
    }
    const auto dir = item->data(0, path_role).toString().mid(1).toStdString();
    if (!component(dir, 8) || !std::ranges::any_of(entries, [&](const UsbEntry& entry) {
            return entry.directory == dir && entry.name.empty() && entry.size == 0;
        }))
        return std::nullopt;
    return StorageSelection{StorageEdit::rename_directory, {dir}};
}

StoragePanel::StoragePanel(SessionRuntime& runtime, std::function<void(bool)> on_busy,
                           std::function<void(std::string)> on_import,
                           std::function<void()> on_mutated, QWidget* parent)
    : QWidget(parent), runtime_(runtime), on_busy_(std::move(on_busy)),
      on_mutated_(std::move(on_mutated)) {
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
    hint(export_, "Export selected files or folders (filtered files only)");
    bar->addWidget(refresh_);
    bar->addWidget(import_);
    bar->addWidget(export_);
    manage_ = caption(new QPushButton(this), "Manage");
    manage_->setObjectName(QStringLiteral("storage-manage"));
    auto* menu = new QMenu(manage_);
    mkdir_ = caption(new QAction(menu), "New folder…");
    mkdir_->setObjectName(QStringLiteral("storage-mkdir"));
    mkdir_->setIcon(style()->standardIcon(QStyle::SP_FileDialogNewFolder));
    delete_ = caption(new QAction(menu), "Delete…");
    delete_->setObjectName(QStringLiteral("storage-delete"));
    delete_->setIcon(style()->standardIcon(QStyle::SP_TrashIcon));
    rename_ = caption(new QAction(menu), "Rename…");
    rename_->setObjectName(QStringLiteral("storage-rename"));
    menu->addAction(mkdir_);
    menu->addAction(rename_);
    menu->addAction(delete_);
    manage_->setMenu(menu);
    bar->addWidget(manage_);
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
    tree_->setSelectionMode(QAbstractItemView::ExtendedSelection);
    tree_->addAction(mkdir_);
    tree_->addAction(rename_);
    tree_->addAction(delete_);
    tree_->setContextMenuPolicy(Qt::ActionsContextMenu);
    tree_->setAlternatingRowColors(true);
    layout->addWidget(tree_, 1);
    status_ = new QLabel(this);
    status_->setObjectName(QStringLiteral("storage-status"));
    status_->setWordWrap(true);
    status_->setTextFormat(Qt::PlainText);
    layout->addWidget(status_);
    connect(refresh_, &QPushButton::clicked, this, [this] { reload(); });
    connect(export_, &QPushButton::clicked, this, [this] { export_selected(); });
    connect(mkdir_, &QAction::triggered, this, [this] { create_directory(); });
    connect(delete_, &QAction::triggered, this, [this] { delete_selected(); });
    connect(rename_, &QAction::triggered, this, [this] { rename_selected(); });
    connect(import_, &QPushButton::clicked, this, [this, callback = std::move(on_import)] {
        if (auto directory = import_directory())
            callback(std::move(*directory));
    });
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
    update_controls();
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
    return catalog_.has_value() || export_task_.has_value() || edit_task_.has_value();
}

std::vector<std::size_t> StoragePanel::selected() const {
    return catalog_valid_ ? selected_storage_rows(*tree_, entries_.size())
                          : std::vector<std::size_t>{};
}

bool StoragePanel::can_export(std::span<const std::size_t> rows) const {
    if (rows.empty() || rows.size() > Session::export_file_limit)
        return false;
    std::size_t total = 0;
    for (const auto index : rows) {
        const auto& entry = entries_[index];
        if (!exportable(entry) || entry.size > Session::export_byte_limit - total)
            return false;
        total += entry.size;
    }
    return true;
}

std::optional<std::string> StoragePanel::import_directory() const {
    if (!catalog_valid_)
        return std::string{};
    return storage_import_directory(*tree_, entries_);
}

void StoragePanel::update_controls() {
    const auto rows = selected();
    const bool available = loaded_ && available_ && !busy();
    refresh_->setEnabled(available);
    const auto target = import_directory();
    import_->setEnabled(available && import_allowed_ && target.has_value());
    import_->setToolTip(
        target ? ui("Import into %1")
                     .arg(target->empty() ? ui("Storage memory") : QString::fromStdString(*target))
               : ui("Select one file or folder to choose the import destination"));
    tree_->setEnabled(available);
    filter_->setEnabled(available && catalog_valid_);
    export_->setEnabled(available && can_export(rows));
    const bool editable = available && catalog_valid_ && import_allowed_;
    manage_->setEnabled(editable);
    mkdir_->setEnabled(editable);
    delete_->setEnabled(editable && storage_delete_selection(*tree_, entries_).has_value());
    rename_->setEnabled(editable && storage_rename_selection(*tree_, entries_).has_value());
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
    const auto rows = selected();
    if (busy() || !loaded_ || !available_ || !can_export(rows))
        return;
    std::vector<std::string> guests;
    guests.reserve(rows.size());
    for (const auto index : rows) {
        const auto& entry = entries_[index];
        guests.push_back(entry.directory.empty() ? entry.name : entry.directory + "/" + entry.name);
    }
    QString path;
    if (rows.size() == 1) {
        path = QFileDialog::getSaveFileName(this, ui("Export file"),
                                            QString::fromStdString(entries_[rows.front()].name), {},
                                            nullptr, QFileDialog::DontConfirmOverwrite);
    } else {
        path = QFileDialog::getExistingDirectory(this, ui("Choose parent folder for export"));
    }
    if (path.isEmpty())
        return;
    on_busy_(true);
    try {
        output_ = path;
        export_task_.emplace(runtime_.submit([guests = std::move(guests)](Session& session) {
            return session.export_storage_batch(guests);
        }));
        status_->setText(ui("Exporting…"));
    } catch (const std::exception& e) {
        on_busy_(false);
        status_->setText(QString::fromUtf8(e.what()));
    }
    update_controls();
}

void StoragePanel::create_directory() {
    if (!mkdir_->isEnabled())
        return;
    bool ok = false;
    const auto name =
        QInputDialog::getText(this, ui("New folder…"),
                              ui("Folder name (1–8 ASCII letters, digits or underscores)"),
                              QLineEdit::Normal, {}, &ok)
            .trimmed()
            .toUpper();
    if (!ok)
        return;
    const auto guest = name.toStdString();
    if (!component(guest, 8)) {
        QMessageBox::warning(this, ui("New folder…"), ui("Invalid folder name"));
        return;
    }
    start_edit({StorageEdit::create_directory, {guest}});
}

void StoragePanel::delete_selected() {
    if (!delete_->isEnabled())
        return;
    auto selection = storage_delete_selection(*tree_, entries_);
    if (selection)
        start_edit(std::move(*selection));
}

void StoragePanel::rename_selected() {
    if (!rename_->isEnabled())
        return;
    auto selection = storage_rename_selection(*tree_, entries_);
    if (!selection)
        return;
    const auto& source = selection->paths.front();
    const auto slash = source.find('/');
    const auto name = slash == std::string::npos ? source : source.substr(slash + 1);
    bool ok = false;
    const auto next = QInputDialog::getText(this, ui("Rename…"), ui("New name"), QLineEdit::Normal,
                                            QString::fromStdString(name), &ok)
                          .trimmed()
                          .toUpper()
                          .toStdString();
    if (!ok || next == name)
        return;
    if (!(selection->edit == StorageEdit::rename_directory ? component(next, 8)
                                                           : filename_component(next))) {
        QMessageBox::warning(this, ui("Rename…"), ui("Invalid name"));
        return;
    }
    selection->paths.push_back(slash == std::string::npos ? next
                                                          : source.substr(0, slash + 1) + next);
    start_edit(std::move(*selection));
}

void StoragePanel::start_edit(StorageSelection selection) {
    if (busy() || !loaded_ || !available_ || !catalog_valid_ || !import_allowed_)
        return;
    QStringList paths;
    for (const auto& path : selection.paths)
        paths.push_back(QString::fromStdString(path));
    const bool creating = selection.edit == StorageEdit::create_directory;
    const bool renaming = selection.edit == StorageEdit::rename_file ||
                          selection.edit == StorageEdit::rename_directory;
    const auto title = creating ? ui("New folder…") : renaming ? ui("Rename…") : ui("Delete…");
    const auto question =
        creating   ? ui("Create this folder and restart the calculator?")
        : renaming ? ui("Rename this item (including folder contents) and restart the calculator?")
                   : ui("Delete these items and restart the calculator?");
    QMessageBox confirm(QMessageBox::Question, title, question,
                        QMessageBox::Yes | QMessageBox::Cancel, this);
    const auto summary = paths.mid(0, 5).join(QLatin1Char('\n'));
    confirm.setInformativeText(
        ui("Volatile RAM will be lost on success.") + QStringLiteral("\n\n") + summary +
        (paths.size() > 5 ? QStringLiteral("\n… (%1)").arg(paths.size()) : QString{}));
    confirm.setTextFormat(Qt::PlainText);
    confirm.setDetailedText(paths.join(QLatin1Char('\n')));
    confirm.setDefaultButton(QMessageBox::Cancel);
    if (confirm.exec() != QMessageBox::Yes)
        return;
    on_busy_(true);
    try {
        edit_task_.emplace(runtime_.submit([request = std::move(selection)](Session& session) {
            return session.edit_storage(request.edit, request.paths);
        }));
        status_->setText(ui("Updating storage…"));
    } catch (const std::exception& e) {
        on_busy_(false);
        status_->setText(QString::fromUtf8(e.what()));
    }
    update_controls();
}

void StoragePanel::populate() {
    const QSignalBlocker block(tree_);
    std::set<QString> selected_paths;
    for (const auto* item : all_selected_items(*tree_))
        selected_paths.insert(item->data(0, path_role).toString());
    const auto current_path =
        tree_->currentItem() ? tree_->currentItem()->data(0, path_role).toString() : QString{};
    std::set<QString> expanded;
    for (QTreeWidgetItemIterator it(tree_); *it; ++it)
        if ((*it)->isExpanded())
            expanded.insert((*it)->data(0, path_role).toString());
    tree_->clear();
    render_storage_tree(*tree_, entries_);
    for (QTreeWidgetItemIterator it(tree_); *it; ++it) {
        const auto path = (*it)->data(0, path_role).toString();
        if (expanded.contains(path))
            (*it)->setExpanded(true);
        if (path == current_path)
            tree_->setCurrentItem(*it, 0, QItemSelectionModel::NoUpdate);
        if (selected_paths.contains(path))
            (*it)->setSelected(true);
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
        if (edit_task_ && edit_task_->wait_for(0ms) == std::future_status::ready) {
            auto task = std::move(*edit_task_);
            edit_task_.reset();
            auto catalog = task.get();
            entries_ = std::move(catalog.entries);
            capacity_ = catalog.free_bytes;
            catalog_valid_ = true;
            populate();
            on_mutated_();
            status_->setText(ui("Free: %1 KiB").arg(capacity_ / 1024.0, 0, 'f', 1));
        }
        if (export_task_ && export_task_->wait_for(0ms) == std::future_status::ready) {
            auto task = std::move(*export_task_);
            export_task_.reset();
            const auto files = task.get();
            if (files.size() == 1) {
                write_new_file(output_, files.front().data);
                status_->setText(
                    ui("Exported %1 bytes").arg(qulonglong(files.front().data.size())));
            } else {
                // The new directory is exclusively ours and automatically removed on failure.
                QTemporaryDir folder(QDir(output_).filePath(QStringLiteral("Emu98-export-XXXXXX")));
                if (!folder.isValid())
                    throw Fault(ui("Could not create export folder").toStdString());
                const QDir destination(folder.path());
                for (const auto& file : files) {
                    const auto relative = QString::fromStdString(file.name);
                    const auto slash = relative.indexOf(QLatin1Char('/'));
                    if (slash >= 0 && !destination.mkpath(relative.left(slash)))
                        throw Fault(ui("Could not create export folder").toStdString());
                    write_new_file(destination.filePath(relative), file.data);
                }
                folder.setAutoRemove(false);
                status_->setText(ui("Exported %1 files to %2")
                                     .arg(qulonglong(files.size()))
                                     .arg(QDir::toNativeSeparators(folder.path())));
            }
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
