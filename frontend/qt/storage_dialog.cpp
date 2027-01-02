#include <QApplication>
#include "validated_input.hpp"
#include "rom_dialogs.hpp"
#include <QSaveFile>
#include "resource_library.hpp"
#include "storage_dialog.hpp"
#include "import_conflicts.hpp"
#include "localization.hpp"
#include "emu98/msc_mount.hpp"
#include "emu98/storage_path.hpp"
#include <QGridLayout>
#include <QCursor>
#include <QCheckBox>
#include "app_settings.hpp"
#include <QPainter>
#include <QFrame>
#include <QDialog>
#include <QDialogButtonBox>
#include <QTextDocument>
#include <QProgressBar>
#include <QEventLoop>
#include <QScopeGuard>
#include <QMainWindow>

#include <QAction>
#include <QKeySequence>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QHeaderView>
#include <QInputDialog>
#include <QItemSelectionModel>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QStringDecoder>
#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <iconv.h>
#endif
#include <QLineEdit>
#include <QMap>
#include <QMenu>
#include <QMessageBox>
#include <QSignalBlocker>
#include <QPushButton>
#include <QStyle>
#include <QStringList>
#include <QTemporaryDir>
#include <QTemporaryFile>
#include <QFileInfo>
#include <QDropEvent>
#include <QPainterPath>
#include <QDragEnterEvent>
#include <QMimeData>
#include <QPersistentModelIndex>
#include <QUrl>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>
#include <QVBoxLayout>

#include <algorithm>
#include <array>
#include <map>
#include <limits>
#include <set>
#include <utility>

namespace emu98::desktop {
QIcon sd_card_icon() {
    QPixmap image(64, 64);
    image.fill(Qt::transparent);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing);
    QPainterPath path;
    path.moveTo(10, 6);
    path.lineTo(40, 6);
    path.lineTo(54, 20);
    path.lineTo(54, 59);
    path.lineTo(10, 59);
    path.closeSubpath();
    p.setBrush(QColor(47, 85, 133));
    p.setPen(QPen(QColor(35, 53, 79), 3, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.drawPath(path);
    for (int x = 15; x < 40; x += 7)
        p.fillRect(x, 10, 4, 13, QColor(255, 199, 81));
    p.fillRect(15, 31, 34, 21, QColor(236, 243, 248));
    p.fillRect(15, 31, 34, 6, QColor(66, 162, 221));
    return QIcon(image);
}
static QIcon main_memory_icon() {
    return QApplication::style()->standardIcon(QStyle::SP_DriveHDIcon);
}

class CapacityChart final : public QWidget {
  public:
    explicit CapacityChart(QWidget* parent) : QWidget(parent) {
        setObjectName(QStringLiteral("storage-capacity-chart"));
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    }
    QSize sizeHint() const override {
        return QSize(100, 100);
    }
    QSize minimumSizeHint() const override {
        return QSize(0, 0);
    }
    void set_usage(u64 total, u64 used, u64 reclaimable = 0) {
        if (total_ == total && used_ == used && reclaimable_ == reclaimable)
            return;
        total_ = total;
        used_ = used;
        reclaimable_ = reclaimable;
        update();
    }
    // Deliberately independent of Active/Inactive QPalette groups. A disk
    // property chart must not lose its used segment when focus changes.
    static QColor used_color() {
        return QColor(30, 157, 210);
    }
    static QColor free_color() {
        return QColor(167, 171, 176);
    }
    static QColor reclaim_color() {
        return QColor(225, 173, 55);
    }

  protected:
    void paintEvent(QPaintEvent*) override {
        if (!total_)
            return;
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setClipRect(rect());
        const int extent = std::min({width(), height(), 100});
        if (extent < 12)
            return;
        const int thickness = std::max(1, extent * 16 / 100);
        const int diameter = extent - thickness - 2;
        const QRectF circle((width() - diameter) / 2.0, (height() - diameter) / 2.0, diameter,
                            diameter);
        painter.setPen(QPen(free_color(), thickness, Qt::SolidLine, Qt::FlatCap));
        painter.drawEllipse(circle);
        painter.setPen(QPen(used_color(), thickness, Qt::SolidLine, Qt::FlatCap));
        if (used_ == total_)
            painter.drawEllipse(circle);
        else if (used_)
            painter.drawArc(circle, 90 * 16, -int(5760.0 * double(used_) / double(total_)));
        if (reclaimable_) {
            painter.setPen(QPen(reclaim_color(), thickness, Qt::SolidLine, Qt::FlatCap));
            const int start = int(5760.0 * double(used_) / double(total_));
            const int end = int(5760.0 * double(used_ + reclaimable_) / double(total_));
            painter.drawArc(circle, 90 * 16 - start, start - end);
        }
    }

  private:
    u64 total_ = 0, used_ = 0, reclaimable_ = 0;
};
namespace {
class StorageDropTree final : public QTreeWidget {
  public:
    explicit StorageDropTree(QWidget* parent) : QTreeWidget(parent) {
        expand_timer_.setSingleShot(true);
        expand_timer_.setInterval(650);
        connect(&expand_timer_, &QTimer::timeout, this, [this] {
            if (target_.isValid())
                expand(target_);
        });
    }
    void show_exam_message(bool locked) {
        const auto next =
            locked ? ui("Storage is unavailable during examination mode.") : QString{};
        if (message_ == next)
            return;
        message_ = next;
        setAccessibleDescription(message_);
        viewport()->update();
    }
    void drawRow(QPainter* painter, const QStyleOptionViewItem& option,
                 const QModelIndex& index) const override {
        auto row = option;
        // Ask the platform's tree style to show the drop target. This leaves
        // both the current index and the user's multi-selection intact.
        if (target_.isValid() && index == target_)
            row.state |= QStyle::State_MouseOver | QStyle::State_Selected;
        QTreeWidget::drawRow(painter, row, index);
    }
    void paintEvent(QPaintEvent* event) override {
        if (message_.isEmpty()) {
            QTreeWidget::paintEvent(event);
            return;
        }
        QPainter painter(viewport());
        painter.fillRect(viewport()->rect(), palette().base());
        painter.setPen(palette().color(QPalette::Active, QPalette::Text));
        painter.drawText(viewport()->rect().adjusted(8, 0, -8, 0),
                         Qt::AlignCenter | Qt::TextWordWrap, message_);
    }
    void highlight(QTreeWidgetItem* item) {
        const auto index = item ? indexFromItem(item) : QModelIndex{};
        if (index == target_ && (item || !hovering_))
            return;
        target_ = index;
        expand_timer_.stop();
        viewport()->update();
        hovering_ = item != nullptr;
        if (item && item->childCount() && !item->isExpanded())
            expand_timer_.start();
    }

  private:
    QString message_;
    QPersistentModelIndex target_;
    bool hovering_ = false;
    QTimer expand_timer_;
};
constexpr int path_role = Qt::UserRole + 1;
constexpr int main_index_role = Qt::UserRole + 3;
constexpr int main_group_role = Qt::UserRole + 4;
bool main_row(const QTreeWidgetItem* item) {
    return item &&
           (item->data(0, path_role).toString().startsWith(QStringLiteral("@ram")) ||
            item->data(0, main_index_role).isValid() || item->data(0, main_group_role).toBool());
}
bool main_archive_target(const QTreeWidgetItem* item) {
    if (!item || item->isHidden())
        return false;
    const auto path = item->data(0, path_role).toString();
    return main_row(item) || path == QStringLiteral("/@MainMem") ||
           path.startsWith(QStringLiteral("/@MainMem/"));
}
QString sd_path_label(std::span<const std::u16string> path) {
    auto label = ui("SD card");
    for (const auto& part : path)
        label += QLatin1Char('/') + QString::fromStdU16String(part);
    return label;
}
constexpr int sd_size_role = Qt::UserRole + 2;
bool sd_row(const QTreeWidgetItem* item) {
    return item && item->data(0, path_role).toString().startsWith(QStringLiteral("@sd"));
}
// QTreeWidget::selectedItems() omits hidden items. Destructive operations
// and import destination selection must consider the complete selection.
QList<QTreeWidgetItem*> all_selected_items(QTreeWidget& tree) {
    QList<QTreeWidgetItem*> result;
    for (QTreeWidgetItemIterator it(&tree, QTreeWidgetItemIterator::Selected); *it; ++it)
        result.push_back(*it);
    return result;
}
// Include filtered-out names when detecting collisions. A filter never
// authorizes replacing an item that the user has not confirmed.
std::vector<CopyName> directory_names(QTreeWidget& tree, const std::vector<UsbEntry>& entries,
                                      bool sd, const QStringList& target) {
    auto parent = sd ? QStringLiteral("@sd") : QString{};
    if (!target.isEmpty())
        parent += QLatin1Char('/') + target.join('/');
    if (parent.isEmpty())
        parent = QStringLiteral("/");
    std::vector<CopyName> names;
    const auto label = (sd ? ui("SD card") : ui("Storage memory")) +
                       (target.isEmpty() ? QString{} : QLatin1Char('/') + target.join('/'));
    for (QTreeWidgetItemIterator it(&tree); *it; ++it) {
        const auto* row = *it;
        if (!row->parent() || row->parent()->data(0, path_role).toString() != parent)
            continue;
        const auto name = row->data(0, path_role).toString().section('/', -1);
        bool file = false;
        const auto value = row->data(0, sd ? sd_size_role : Qt::UserRole).toULongLong(&file);
        const auto size = file && !sd ? entries.at(std::size_t(value)).size : value;
        names.push_back({name, label, size, !file});
    }
    return names;
}
bool filter_item(QTreeWidgetItem& item, const QString& query) {
    bool child_matches = false;
    for (int i = 0; i < item.childCount(); ++i)
        if (filter_item(*item.child(i), query))
            child_matches = true;
    const bool matches = !item.parent() || query.isEmpty() || child_matches ||
                         item.data(0, path_role).toString().contains(query, Qt::CaseInsensitive) ||
                         item.text(0).contains(query, Qt::CaseInsensitive);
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
QString display_name(std::string_view name, int encoding) {
    const auto escaped = QByteArray(name.data(), qsizetype(name.size()));
    if (encoding < 0 || encoding >= int(std::size(filename_codecs)) ||
        !filename_codecs[encoding].name || !escaped.contains('%'))
        return QString::fromLatin1(escaped);
    const auto raw = QByteArray::fromPercentEncoding(escaped);
    if (encoding == 0) {
        QStringDecoder utf8(QStringDecoder::Utf8, QStringConverter::Flag::Stateless);
        const QString decoded = utf8(raw);
        return utf8.hasError() ? QString::fromLatin1(escaped) : decoded;
    }
    const auto& codec = filename_codecs[encoding];
#ifdef Q_OS_WIN
    const UINT page = codec.windows_page;
    const auto size = MultiByteToWideChar(page, MB_ERR_INVALID_CHARS, raw.constData(),
                                          int(raw.size()), nullptr, 0);
    if (size > 0) {
        std::wstring wide(std::size_t(size), L'\0');
        if (MultiByteToWideChar(page, MB_ERR_INVALID_CHARS, raw.constData(), int(raw.size()),
                                wide.data(), size) == size)
            return QString::fromStdWString(wide);
    }
#else
    iconv_t converter = iconv_open("UTF-8", codec.name);
    // POSIX specifies (iconv_t)-1 as the iconv_open failure sentinel.
    // NOLINTNEXTLINE(performance-no-int-to-ptr)
    if (converter != reinterpret_cast<iconv_t>(-1)) {
        auto input = raw;
        char* in = input.data();
        std::size_t left = std::size_t(input.size());
        std::array<char, 128> buffer{};
        char* out = buffer.data();
        std::size_t space = buffer.size();
        const auto result = iconv(converter, &in, &left, &out, &space);
        iconv_close(converter);
        if (result != std::size_t(-1) && !left)
            return QString::fromUtf8(buffer.data(), qsizetype(buffer.size() - space));
    }
#endif
    return QString::fromLatin1(escaped);
}
// Existing catalog entries are byte identities, not new host filenames.
bool fat_directory(std::string_view name) {
    return fat_storage_path(name).has_value() && !fat_mainmem_path(name);
}
bool editable_file(const UsbEntry& entry, bool fat) {
    if (fat) {
        const auto path = entry.directory.empty() ? entry.name : entry.directory + "/" + entry.name;
        return !entry.name.empty() && fat_directory(path);
    }
    return catalog_file_path(entry.directory.empty() ? entry.name
                                                     : entry.directory + "/" + entry.name)
        .has_value();
}
bool safe_export_component(const std::string& component_name) {
    return component_name != "." && component_name != ".." &&
           component_name.find_first_of("/\\:*?\"<>|") == std::string::npos &&
           (component_name.empty() ||
            (component_name.back() != '.' && component_name.back() != ' ')) &&
           host_component(QByteArray(component_name.data(), qsizetype(component_name.size()))
                              .toUpper()
                              .toStdString()
                              .substr(0, component_name.find('.')));
}
bool exportable(const UsbEntry& entry, bool fat) {
    // The protocol core validates canonical raw names and the exact catalog.
    // Host paths retain safe escaped bytes for reversible batch exports.
    if (fat) {
        const auto path = entry.directory.empty() ? entry.name : entry.directory + "/" + entry.name;
        const auto components = fat_storage_path(path);
        return !entry.name.empty() && components &&
               std::ranges::all_of(*components, [&](const auto& part) {
                   return safe_export_component(fat_storage_name(part));
               });
    }
    return !entry.name.empty() && entry.size > 0 && entry.size <= native_storage_capacity &&
           safe_export_component(entry.directory) && safe_export_component(entry.name);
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
        if (!ok || index >= entry_count)
            continue;
        for (const auto* ancestor = item; ancestor; ancestor = ancestor->parent()) {
            if (!ancestor->isHidden() && ancestor->isSelected()) {
                rows.push_back(std::size_t(index));
                break;
            }
        }
    }
    return rows;
}

void render_storage_tree(QTreeWidget& tree, std::span<const UsbEntry> entries, int size_style,
                         int filename_encoding, bool fat) {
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
                folder = new QTreeWidgetItem(
                    parent, {fat ? part : display_name(part.toStdString(), filename_encoding)});
                folder->setToolTip(0, part);
                folder->setIcon(0, fat && path == QStringLiteral("/@MainMem")
                                       ? main_memory_icon()
                                       : tree.style()->standardIcon(QStyle::SP_DirIcon));
                folder->setData(0, path_role, path);
            }
            parent = folder;
        }
        if (entry.name.empty())
            continue;
        auto* item = new QTreeWidgetItem(parent, {fat ? QString::fromStdString(entry.name)
                                                      : display_name(entry.name, filename_encoding),
                                                  display_size(entry.size, size_style)});
        item->setToolTip(0, QString::fromStdString(entry.name));
        item->setToolTip(1, QString::number(entry.size) + QStringLiteral(" B"));
        item->setData(0, Qt::UserRole, qulonglong(i));
        item->setData(0, path_role, path + QLatin1Char('/') + QString::fromStdString(entry.name));
        item->setIcon(0, tree.style()->standardIcon(QStyle::SP_FileIcon));
    }
    root->setExpanded(true);
}

std::optional<StorageSelection>
storage_delete_selection(QTreeWidget& tree, std::span<const UsbEntry> entries, bool fat) {
    const auto selected = all_selected_items(tree);
    if (selected.isEmpty())
        return std::nullopt;
    StorageSelection result{StorageEdit::delete_files, {}};
    for (const auto* item : selected) {
        if (item->isHidden())
            return std::nullopt;
        bool ok = false;
        const auto index = item->data(0, Qt::UserRole).toULongLong(&ok);
        if (ok && index < entries.size()) {
            const auto& entry = entries[std::size_t(index)];
            if (!editable_file(entry, fat))
                return std::nullopt;
            result.paths.push_back(entry.directory.empty() ? entry.name
                                                           : entry.directory + "/" + entry.name);
        } else if (selected.size() == 1 && item->parent() && !item->childCount()) {
            const auto path = item->data(0, path_role).toString().mid(1).toStdString();
            if (!(fat ? fat_directory(path) : bool(decode_storage_component(path, 8))) ||
                !std::ranges::any_of(entries, [&](const UsbEntry& entry) {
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

static std::optional<std::string>
storage_item_directory(const QTreeWidgetItem* item, std::span<const UsbEntry> entries, bool fat) {
    if (!item || item->isHidden() || sd_row(item) || main_row(item))
        return std::nullopt;
    if (!item->parent())
        return std::string{};
    bool ok = false;
    const auto index = item->data(0, Qt::UserRole).toULongLong(&ok);
    auto directory = ok && index < entries.size()
                         ? entries[std::size_t(index)].directory
                         : item->data(0, path_role).toString().mid(1).toStdString();
    if (directory.empty() || ((fat ? fat_directory(directory) : component(directory, 8)) &&
                              std::ranges::any_of(entries, [&](const UsbEntry& entry) {
                                  return entry.directory == directory;
                              })))
        return directory;
    return std::nullopt;
}

std::optional<std::string> storage_import_directory(QTreeWidget& tree,
                                                    std::span<const UsbEntry> entries, bool fat) {
    const auto selected = all_selected_items(tree);
    if (selected.isEmpty())
        return std::string{};
    if (selected.size() != 1)
        return std::nullopt;
    return storage_item_directory(selected.front(), entries, fat);
}

std::optional<StorageSelection>
storage_rename_selection(QTreeWidget& tree, std::span<const UsbEntry> entries, bool fat) {
    const auto selected = all_selected_items(tree);
    if (selected.size() != 1 || selected.front()->isHidden() || !selected.front()->parent())
        return std::nullopt;
    const auto* item = selected.front();
    bool ok = false;
    const auto index = item->data(0, Qt::UserRole).toULongLong(&ok);
    if (ok && index < entries.size()) {
        const auto& entry = entries[std::size_t(index)];
        if (!editable_file(entry, fat) ||
            (!fat && (!entry.size || entry.size > native_storage_capacity)))
            return std::nullopt;
        return StorageSelection{
            StorageEdit::rename_file,
            {entry.directory.empty() ? entry.name : entry.directory + "/" + entry.name}};
    }
    const auto dir = item->data(0, path_role).toString().mid(1).toStdString();
    if (!(fat ? fat_directory(dir) : bool(decode_storage_component(dir, 8))) ||
        !std::ranges::any_of(entries, [&](const UsbEntry& entry) {
            return entry.directory == dir && entry.name.empty() && entry.size == 0;
        }))
        return std::nullopt;
    return StorageSelection{StorageEdit::rename_directory, {dir}};
}

StoragePanel::StoragePanel(SessionRuntime& runtime,
                           std::function<void(bool, const QString&)> on_busy,
                           std::function<void(const QStringList&, std::string, bool)> on_import,
                           std::function<void()> on_mutated, QWidget* parent)
    : QWidget(parent), runtime_(runtime), on_busy_(std::move(on_busy)),
      on_import_(std::move(on_import)), on_mutated_(std::move(on_mutated)) {
    setObjectName(QStringLiteral("storage-panel"));
    setMinimumWidth(360);
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(6, 6, 6, 6);
    auto* bar = new QHBoxLayout;
    refresh_ = caption(new QPushButton(this), "Refresh");
    refresh_->setObjectName(QStringLiteral("storage-refresh"));
    refresh_->setIcon(style()->standardIcon(QStyle::SP_BrowserReload));
    import_ = caption(new QPushButton(this), "Import…");
    import_->setObjectName(QStringLiteral("storage-import"));
    import_->setIcon(style()->standardIcon(QStyle::SP_DialogOpenButton));
    export_ = caption(new QPushButton(this), "Export…");
    export_->setObjectName(QStringLiteral("storage-export"));
    export_->setIcon(style()->standardIcon(QStyle::SP_DialogSaveButton));
    hint(export_, "Export selected files or folders");
    bar->addWidget(refresh_);
    auto_refresh_ = caption(new QCheckBox(this), "Auto refresh");
    auto_refresh_->setObjectName(QStringLiteral("storage-auto-refresh"));
    auto_refresh_->setChecked(
        AppSettings().value(QStringLiteral("storage/auto-refresh"), true).toBool());
    connect(auto_refresh_, &QCheckBox::toggled, this, [this](bool enabled) {
        AppSettings().setValue(QStringLiteral("storage/auto-refresh"), enabled);
        update_refresh_indicator();
    });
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
    copy_ = caption(new QAction(menu), "Copy");
    paste_ = caption(new QAction(menu), "Paste");
    copy_->setObjectName(QStringLiteral("storage-copy"));
    paste_->setObjectName(QStringLiteral("storage-paste"));
    copy_->setShortcut(QKeySequence::Copy);
    paste_->setShortcut(QKeySequence::Paste);
    copy_->setShortcutContext(Qt::WidgetWithChildrenShortcut);
    paste_->setShortcutContext(Qt::WidgetWithChildrenShortcut);
    connect(copy_, &QAction::triggered, this, [this] { copy_selected(); });
    connect(paste_, &QAction::triggered, this, [this] { paste_selected(); });
    menu->addAction(copy_);
    menu->addAction(paste_);
    menu->addSeparator();
    menu->addAction(mkdir_);
    menu->addAction(rename_);
    menu->addAction(delete_);
    menu->addSeparator();
    optimize_ = caption(new QAction(menu), "Optimize storage…");
    optimize_->setObjectName(QStringLiteral("storage-optimize"));
    menu->addAction(optimize_);
    connect(optimize_, &QAction::triggered, this,
            [this] { start_edit({StorageEdit::optimize, {}}); });
    manage_->setMenu(menu);
    bar->addWidget(manage_);
    bar->addStretch();
    layout->addLayout(bar);
    filter_ = placeholder(new QLineEdit(this), "Filter files");
    filter_->setObjectName(QStringLiteral("storage-filter"));
    filter_->setClearButtonEnabled(true);
    layout->addWidget(filter_);
    tree_ = new StorageDropTree(this);
    tree_->addAction(copy_);
    tree_->addAction(paste_);
    setAcceptDrops(true);
    installEventFilter(this);
    tree_->setDragDropMode(QAbstractItemView::DropOnly);
    tree_->setAcceptDrops(true);
    tree_->setMouseTracking(true);
    tree_->viewport()->setAcceptDrops(true);
    tree_->viewport()->installEventFilter(this);
    tree_->setObjectName(QStringLiteral("storage-tree"));
    tree_->setColumnCount(2);
    tree_->setIndentation(15);
    tree_->header()->setStretchLastSection(false);
    tree_->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    tree_->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    tree_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tree_->setSelectionMode(QAbstractItemView::ExtendedSelection);
    tree_->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(tree_, &QTreeWidget::customContextMenuRequested, this, [this](const QPoint& pos) {
        if (auto* item = tree_->itemAt(pos); item && !item->isSelected()) {
            tree_->clearSelection();
            tree_->setCurrentItem(item);
        }
        QMenu context(tree_);
        if (sd_row(tree_->itemAt(pos))) {
            if (import_->isEnabled())
                context.addAction(import_->text(), import_, &QPushButton::click);
            if (export_->isEnabled())
                context.addAction(export_->text(), export_, &QPushButton::click);
            context.addAction(copy_);
            context.addAction(paste_);
            context.addSeparator();
            context.addAction(mkdir_);
            context.addAction(rename_);
            context.addAction(delete_);
            context.addSeparator();
            for (auto* action : sd_actions_)
                context.addAction(action);
            context.exec(tree_->viewport()->mapToGlobal(pos));
            return;
        }
        if (import_->isEnabled())
            context.addAction(import_->text(), import_, &QPushButton::click);
        if (export_->isEnabled())
            context.addAction(export_->text(), export_, &QPushButton::click);
        context.addSeparator();
        context.addAction(copy_);
        context.addAction(paste_);
        context.addSeparator();
        context.addAction(mkdir_);
        context.addAction(rename_);
        context.addAction(delete_);
        context.addSeparator();
        context.addAction(optimize_);
        if (mount_)
            context.addAction(mount_);
        context.exec(tree_->viewport()->mapToGlobal(pos));
    });
    tree_->setAlternatingRowColors(true);
    layout->addWidget(tree_, 1);
    stale_banner_ = new QWidget(this);
    stale_banner_->setObjectName(QStringLiteral("storage-stale-banner"));
    auto* warning_row = new QHBoxLayout(stale_banner_);
    warning_row->setContentsMargins(4, 2, 4, 2);
    auto* warning_icon = new QLabel(stale_banner_);
    warning_icon->setPixmap(style()->standardIcon(QStyle::SP_MessageBoxWarning).pixmap(18, 18));
    warning_row->addWidget(warning_icon);
    auto* warning =
        caption(new QLabel(stale_banner_), "Storage has changed. Refresh to see the latest files.");
    warning->setWordWrap(true);
    warning_row->addWidget(warning, 1);
    stale_banner_->hide();
    layout->addWidget(stale_banner_);
    capacity_panel_ = new QWidget(this);
    auto* capacity_layout = new QVBoxLayout(capacity_panel_);
    capacity_layout->setContentsMargins(0, 4, 0, 4);
    capacity_panel_->setObjectName(QStringLiteral("storage-capacity-panel"));
    capacity_title_ = new QLabel(capacity_panel_);
    capacity_title_->setObjectName(QStringLiteral("storage-capacity-title"));
    auto font = capacity_title_->font();
    font.setBold(true);
    capacity_title_->setFont(font);
    capacity_layout->addWidget(capacity_title_);
    layout->addWidget(auto_refresh_);
    auto* capacity_form = new QGridLayout;
    capacity_form->setContentsMargins(0, 0, 0, 0);
    capacity_form->setColumnStretch(1, 1);
    const auto row = [&](int line, const char* title, const QString& name, const QColor& color,
                         QLabel*& exact, QLabel*& formatted) {
        auto* heading = caption(new QLabel(capacity_panel_), title);
        if (color.isValid()) {
            auto* swatch = new QLabel(capacity_panel_);
            if (line == 2)
                reclaim_swatch_ = swatch;
            swatch->setFixedSize(12, 12);
            swatch->setStyleSheet(QStringLiteral("background-color: %1").arg(color.name()));
            capacity_form->addWidget(swatch, line, 0, Qt::AlignVCenter);
        }
        exact = new QLabel(capacity_panel_);
        exact->setObjectName(name);
        exact->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        exact->setTextInteractionFlags(Qt::TextSelectableByMouse);
        formatted = new QLabel(capacity_panel_);
        formatted->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        capacity_form->addWidget(heading, line, 1);
        capacity_form->addWidget(exact, line, 2);
        capacity_form->addWidget(formatted, line, 3);
        return heading;
    };
    row(0, "Used space", QStringLiteral("storage-used"), CapacityChart::used_color(), used_label_,
        used_size_);
    row(1, "Free space", QStringLiteral("storage-capacity"), CapacityChart::free_color(),
        capacity_label_, free_size_);
    reclaim_caption_ = row(2, "Reclaimable space", QStringLiteral("storage-reclaimable"),
                           CapacityChart::reclaim_color(), reclaim_label_, reclaim_size_);
    reclaim_caption_->setToolTip(
        ui("Deleted allocation bytes; actual space recovered by optimization may differ."));
    auto* separator = new QFrame(capacity_panel_);
    separator->setFrameShape(QFrame::HLine);
    separator->setFrameShadow(QFrame::Sunken);
    capacity_form->addWidget(separator, 3, 0, 1, 4);
    total_caption_ =
        row(4, "Capacity", QStringLiteral("storage-total"), QColor{}, nominal_label_, total_size_);
    capacity_layout->addLayout(capacity_form);
    capacity_chart_ = new CapacityChart(capacity_panel_);
    capacity_layout->addWidget(capacity_chart_);
    capacity_note_ = new QLabel(capacity_panel_);
    capacity_note_->setWordWrap(true);
    capacity_layout->addWidget(capacity_note_);
    layout->addWidget(capacity_panel_);
    capacity_panel_->hide();
    status_ = new QLabel(this);
    status_->setObjectName(QStringLiteral("storage-status"));
    status_->setWordWrap(true);
    status_->setTextFormat(Qt::PlainText);
    layout->addWidget(status_);
    status_->hide();
    connect(refresh_, &QPushButton::clicked, this, [this] { reload(); });
    connect(export_, &QPushButton::clicked, this, [this] { export_selected(); });
    connect(mkdir_, &QAction::triggered, this, [this] { create_directory(); });
    connect(delete_, &QAction::triggered, this, [this] { delete_selected(); });
    connect(rename_, &QAction::triggered, this, [this] { rename_selected(); });
    connect(import_, &QPushButton::clicked, this, [this] {
        if (auto target = sd_destination())
            import_sd(*target);
        else if (const auto items = all_selected_items(*tree_);
                 main_programs_ && items.size() == 1 && main_archive_target(items.front()))
            on_import_({}, {}, true);
        else if (auto directory = import_directory())
            on_import_({}, std::move(*directory), false);
    });
    connect(tree_, &QTreeWidget::itemDoubleClicked, this, [this](QTreeWidgetItem* item, int) {
        if (!item || busy() || !loaded_ || !available_ || !on_program_open ||
            runtime_.observation().examination_mode)
            return;
        if (item->data(0, main_index_role).isValid()) {
            const auto i = item->data(0, main_index_role).toULongLong();
            if (i < main_files_.size() && main_memory_path(main_files_[i]).category == "PROGRAM")
                on_program_open(QStringLiteral("@ram/") +
                                QString::fromStdString(main_files_[i].name));
            return;
        }
        auto path = item->data(0, path_role).toString();
        if (!path.endsWith(".py", Qt::CaseInsensitive) &&
            !path.endsWith(".g1m", Qt::CaseInsensitive) &&
            !path.endsWith(".g2m", Qt::CaseInsensitive))
            return;
        if (path.startsWith(QStringLiteral("/@MainMem/"), Qt::CaseInsensitive))
            return;
        if (path.startsWith('/') && item->data(0, Qt::UserRole).isValid())
            on_program_open(QStringLiteral("@flash") + path);
        else if (path.startsWith(QStringLiteral("@sd/")) && item->data(0, sd_size_role).isValid())
            on_program_open(path);
    });
    connect(tree_, &QTreeWidget::itemSelectionChanged, this, [this] { update_controls(); });
    connect(filter_, &QLineEdit::textChanged, this, [this] { apply_filter(); });
    connect(&timer_, &QTimer::timeout, this, [this] { poll(); });
    // Native drag managers can coalesce moves inside a single drop site.
    // Resolve the actual viewport row even on entry from another dock.
    drag_timer_.setInterval(50);
    connect(&drag_timer_, &QTimer::timeout, this, [this] {
        const auto global = QCursor::pos();
        const auto pos = tree_->viewport()->mapFromGlobal(global);
        if (!tree_->isVisible() || !tree_->viewport()->rect().contains(pos)) {
            drag_position_.reset();
            clear_file_drop_target();
            return;
        }
        if (drag_position_ == global)
            return;
        drag_position_ = global;
        QMimeData mime;
        QList<QUrl> urls;
        for (const auto& path : drag_paths_)
            urls.append(QUrl::fromLocalFile(path));
        mime.setUrls(urls);
        QDragMoveEvent move(pos, Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
        handle_file_drop(move, global, false);
    });
    timer_.start(20);
    retranslate();
    update_controls();
}

void StoragePanel::set_floating(bool floating) {
    status_->setVisible(floating);
    if (on_status && isVisible())
        on_status(floating ? QString{} : status_->text());
}

void StoragePanel::set_status(const QString& message) {
    if (status_->text() == message)
        return;
    status_->setText(message);
    if (on_status && status_->isHidden() && isVisible())
        on_status(message);
}

void StoragePanel::retranslate() {
    retranslate_children(this);
    update_refresh_indicator();
    tree_->setHeaderLabels({ui("Name"), ui("Size")});
    // Rebuild derived labels, tooltips and sizes from cached records. Paths
    // remain stable across languages, so selection and expansion survive.
    if (catalog_valid_ || !main_files_.empty() || !sd_entries_.empty())
        populate();
    else
        refresh_media();
    if (!busy()) {
        auto status = inspection_errors();
        if (status.isEmpty() && !catalog_valid_)
            status = runtime_.observation().examination_mode
                         ? ui("Storage is unavailable during examination mode.")
                     : loaded_ ? ui("Refresh to read storage")
                               : ui("No ROM");
        set_status(status);
    } else if (catalog_)
        set_status(ui("Reading…"));
    update_controls();
}

void StoragePanel::set_display_options(int size_style, int filename_encoding) {
    size_style_ = std::clamp(size_style, 0, 2);
    filename_encoding_ = std::clamp(filename_encoding, 0, int(std::size(filename_codecs)) - 1);
    if ((catalog_valid_ || !main_files_.empty() || !sd_entries_.empty()) && !busy()) {
        populate();
        update_capacity();
    }
}
void StoragePanel::update_capacity() {
    // Capacity is a property of the selected volume, not the selected file.
    // A mixed-volume selection cannot be described by one set of numbers.
    const auto selection = all_selected_items(*tree_);
    const bool sd = std::ranges::any_of(selection, sd_row);
    const bool mixed =
        std::ranges::any_of(selection, main_row) ||
        (sd && std::ranges::any_of(selection, [](const auto* item) { return !sd_row(item); }));
    const auto observed = runtime_.observation();
    if (!loaded_ || mixed || (!sd && !catalog_valid_) || (sd && !observed.sd_present)) {
        capacity_panel_->hide();
        return;
    }
    capacity_title_->setText(ui(sd ? "SD card" : "Storage memory"));
    // Protocol 7 reports free bytes, not total usable capacity. Keep the
    // nominal internal estimate clearly distinguished from actual FAT usage.
    constexpr u64 nominal = 1536u * 1024u;
    std::optional<u64> total, free;
    QString note;
    if (sd) {
        if (sd_usage_) {
            total = sd_usage_->capacity_bytes;
            free = sd_usage_->free_bytes;
        } else {
            total = observed.sd_capacity;
            note = ui("Filesystem usage unavailable. Capacity is the size of the SD image.");
        }
    } else {
        free = capacity_;
        if (internal_capacity_)
            total = *internal_capacity_;
        else if (!fat_storage() && *free <= nominal)
            total = nominal;
    }
    total_caption_->setText(ui("Capacity"));
    const auto set_value = [this](QLabel* exact, QLabel* formatted, std::optional<u64> value) {
        exact->setText(value ? QLocale().toString(qulonglong(*value)) + QStringLiteral(" B")
                             : ui("Unknown"));
        formatted->setText(value && size_style_ != 2 ? display_size(*value, size_style_)
                                                     : QString{});
    };
    std::optional<u64> used, reclaimable;
    if (sd && sd_usage_)
        reclaimable = 0;
    if (total && free && *free <= *total) {
        const auto occupied = *total - *free;
        if (!sd && obsolete_ && *obsolete_ <= occupied)
            reclaimable = *obsolete_;
        used = occupied - reclaimable.value_or(0);
    }
    for (auto* widget : {reclaim_caption_, reclaim_label_, reclaim_size_, reclaim_swatch_})
        widget->setVisible(true);
    const auto explanation =
        (sd || fat_storage())
            ? ui("FAT releases deleted clusters immediately. Fragmentation "
                 "does not consume reclaimable space.")
            : ui("Deleted allocation bytes; actual space recovered by optimization may differ.");
    reclaim_caption_->setText(ui(sd || fat_storage() ? "Reclaimable space" : "Pending cleanup"));
    reclaim_caption_->setToolTip(explanation);
    reclaim_label_->setToolTip(explanation);
    set_value(reclaim_label_, reclaim_size_, reclaimable);
    set_value(used_label_, used_size_, used);
    set_value(capacity_label_, free_size_, free);
    set_value(nominal_label_, total_size_, total);
    capacity_chart_->set_usage(total.value_or(0), used.value_or(0), reclaimable.value_or(0));
    capacity_chart_->setVisible(used.has_value() && total.value_or(0) > 0);
    capacity_note_->setText(note);
    capacity_note_->setVisible(!note.isEmpty());
    capacity_panel_->show();
}
void StoragePanel::set_mount_action(QAction* action) {
    mount_ = action;
    manage_->menu()->addSeparator();
    manage_->menu()->addAction(action);
    connect(action, &QAction::changed, this, [this] { update_controls(); });
}
void StoragePanel::set_sd_actions(QAction* create, QAction* attach, QAction* readonly,
                                  QAction* export_image, QAction* eject, QAction* mount) {
    sd_actions_ = {create, attach, readonly, mount, export_image, eject};
}

void StoragePanel::set_sd_filename(const QString& name) {
    sd_filename_ = name;
    refresh_media();
}

void StoragePanel::refresh_media() {
    const auto state = runtime_.observation();
    // The SD row represents the attached medium, not a fabricated FAT catalog.
    // Re-find the row after a tree rebuild instead of retaining a stale item pointer.
    sd_item_ = nullptr;
    for (int i = 0; i < tree_->topLevelItemCount(); ++i) {
        auto* item = tree_->topLevelItem(i);
        if (item->data(0, path_role).toString() == QStringLiteral("@sd"))
            sd_item_ = item;
    }
    if (!state.loaded || state.profile.id == giii_sh4a_research.id) {
        sd_entries_.clear();
        sd_error_.clear();
        delete sd_item_;
        sd_item_ = nullptr;
        return;
    }
    if (!sd_item_) {
        sd_item_ = new QTreeWidgetItem(tree_);
        sd_item_->setData(0, path_role, QStringLiteral("@sd"));
        sd_item_->setIcon(0, sd_card_icon());
    }
    if (!state.sd_present) {
        sd_usage_.reset();
        qDeleteAll(sd_item_->takeChildren());
        sd_entries_.clear();
        sd_error_.clear();
    }
    const auto access = !state.sd_writable     ? ui("Read-only")
                        : state.sd_file_backed ? QString{}
                                               : ui("Temporary");
    sd_item_->setText(0, state.sd_present && !access.isEmpty() ? ui("SD card (%1)").arg(access)
                                                               : ui("SD card"));
    sd_item_->setText(1, state.sd_present ? display_size(state.sd_capacity, size_style_)
                                          : ui("Not inserted"));
    auto tip = !state.sd_present      ? ui("Right-click to insert an SD card")
               : !state.sd_writable   ? ui("Read-only SD image")
               : state.sd_file_backed ? QString{}
                                      : ui("Export the SD image to keep your changes.");
    if (state.sd_present && state.sd_file_backed && !sd_filename_.isEmpty())
        tip += (tip.isEmpty() ? QString{} : QStringLiteral("\n")) + sd_filename_;
    if (!sd_error_.empty())
        tip += QLatin1Char('\n') + localized_error(sd_error_.c_str());
    sd_item_->setToolTip(0, Qt::convertFromPlainText(tip));
}

void StoragePanel::render_sd_entries() {
    if (!sd_item_ || !runtime_.observation().sd_present)
        return;
    const auto render = [&](auto&& self, QTreeWidgetItem* parent,
                            const std::vector<SdDirectoryEntry>& items) -> void {
        for (const auto& entry : items) {
            const auto name = QString::fromStdU16String(entry.name);
            auto* item = new QTreeWidgetItem(
                parent,
                {name, entry.directory ? QString{} : display_size(entry.size, size_style_)});
            item->setData(0, path_role,
                          parent->data(0, path_role).toString() + QLatin1Char('/') + name);
            if (!entry.directory)
                item->setData(0, sd_size_role, qulonglong(entry.size));
            item->setIcon(0, style()->standardIcon(entry.directory ? QStyle::SP_DirIcon
                                                                   : QStyle::SP_FileIcon));
            self(self, item, entry.children);
        }
    };
    render(render, sd_item_, sd_entries_);
}

void StoragePanel::set_loaded(bool loaded) {
    const bool changed = loaded_ != loaded;
    loaded_ = loaded;
    if (changed)
        invalidate();
    refresh_media();
    update_controls();
}

void StoragePanel::set_available(bool available) {
    available_ = available;
    update_controls();
}

void StoragePanel::set_import_allowed(bool allowed, bool main_programs) {
    main_programs_ = main_programs;
    import_allowed_ = allowed;
    update_controls();
}

void StoragePanel::set_optimization_allowed(bool allowed) {
    optimization_allowed_ = allowed;
    update_controls();
}

void StoragePanel::invalidate() {
    if (busy())
        return;
    // Clear hover and selection before destroying any indexed item. On
    // Windows the native view can synchronously notify us during clear().
    const QSignalBlocker block_tree(tree_);
    const QSignalBlocker block_filter(filter_);
    end_file_drag();
    main_probe_.reset();
    main_files_.clear();
    copied_.clear();
    copied_main_.clear();
    catalog_valid_ = false;
    obsolete_.reset();
    internal_capacity_.reset();
    refresh_pending_ = loaded_;
    catalog_stale_ = false;
    update_refresh_indicator();
    capacity_panel_->hide();
    sd_usage_.reset();
    entries_.clear();
    sd_entries_.clear();
    internal_error_.clear();
    sd_error_.clear();
    sd_item_ = nullptr;
    tree_->clear();
    refresh_media();
    filter_->clear();
    set_status(runtime_.observation().examination_mode
                   ? ui("Storage is unavailable during examination mode.")
               : loaded_ ? ui("Refresh to read storage")
                         : ui("No ROM"));
    update_controls();
}

bool StoragePanel::busy() const {
    return preparing_paste_ || catalog_.has_value() || export_task_.has_value() ||
           edit_task_.has_value() || sd_export_task_.has_value() || sd_edit_task_.has_value() ||
           copy_task_.has_value();
}

std::vector<std::size_t> StoragePanel::selected() const {
    return catalog_valid_ ? selected_storage_rows(*tree_, entries_.size())
                          : std::vector<std::size_t>{};
}

bool StoragePanel::fat_storage() const {
    return runtime_.observation().usb_mass_storage;
}
QString storage_export_limit_message(std::size_t count, u64 bytes, int size_style) {
    if (bytes <= Session::export_byte_limit)
        return {};
    // Rounded MiB values can hide a one-byte overrun.
    return ui("Selection: %1 files, %2. Export limit: %3.")
        .arg(qulonglong(count))
        .arg(display_size(bytes, 2))
        .arg(display_size(Session::export_byte_limit, size_style));
}

bool StoragePanel::can_export(std::span<const std::size_t> rows) const {
    if (rows.empty())
        return false;
    std::size_t total = 0;
    for (const auto index : rows) {
        const auto& entry = entries_[index];
        if (!exportable(entry, fat_storage()) || entry.size > Session::export_byte_limit - total)
            return false;
        total += entry.size;
    }
    return true;
}

std::optional<std::string> StoragePanel::import_directory() const {
    if (std::ranges::any_of(all_selected_items(*tree_),
                            [](const auto* item) { return sd_row(item) || main_row(item); }))
        return std::nullopt;
    if (!catalog_valid_)
        return std::string{};
    return storage_import_directory(*tree_, entries_, fat_storage());
}

void StoragePanel::update_controls() {
    static_cast<StorageDropTree*>(tree_)->show_exam_message(
        loaded_ && runtime_.observation().examination_mode);
    const auto rows = selected();
    const bool available =
        loaded_ && available_ && !busy() && !runtime_.observation().examination_mode;
    refresh_->setEnabled(available);
    const auto target = import_directory();
    const auto sd_target = sd_destination();
    const auto sd_item = sd_item_selection();
    const bool edit_sd = available && sd_editable() && sd_target.has_value();
    const auto selection = all_selected_items(*tree_);
    const bool main_target =
        main_programs_ && selection.size() == 1 && main_archive_target(selection.front());
    import_->setEnabled(edit_sd ||
                        (available && import_allowed_ && (main_target || target.has_value())));
    import_->setToolTip(
        main_target ? ui("Import into %1").arg(ui("Main memory"))
        : sd_target ? ui("Import into %1").arg(sd_path_label(*sd_target))
        : target
            ? ui("Import into %1")
                  .arg(target->empty() ? ui("Storage memory") : QString::fromStdString(*target))
            : ui("Select one file or folder to choose the import destination"));
    tree_->setEnabled(available);
    filter_->setEnabled(available &&
                        (catalog_valid_ || !main_files_.empty() || !sd_entries_.empty()));
    const bool main = std::ranges::any_of(selection, main_row);
    const bool one_file =
        selection.size() == 1 && selection.front()->data(0, main_index_role).isValid();
    export_->setEnabled(available &&
                        (main ? one_file
                              : !sd_selection().empty() ||
                                    (can_export(rows) &&
                                     std::ranges::none_of(all_selected_items(*tree_), sd_row))));
    auto export_tip = ui("Export selected files or folders");
    if (available && !export_->isEnabled() && !main && std::ranges::none_of(selection, sd_row) &&
        !rows.empty()) {
        u64 bytes = 0;
        for (const auto index : rows)
            bytes += entries_[index].size;
        const auto reason = storage_export_limit_message(rows.size(), bytes, size_style_);
        if (!reason.isEmpty())
            export_tip = reason;
    }
    export_->setToolTip(export_tip);
    const bool editable = available && catalog_valid_ && import_allowed_ &&
                          std::ranges::none_of(all_selected_items(*tree_), [](const auto* item) {
                              return sd_row(item) || main_row(item);
                          });
    copy_->setEnabled(available && !copy_selection().empty());
    const bool edit_main = available && main_programs_ && import_allowed_;
    paste_->setEnabled(!copied_.empty() && (edit_sd || (editable && target.has_value()) ||
                                            (edit_main && selection.size() == 1 &&
                                             main_paste_target(selection.front()))));
    manage_->setEnabled(editable || edit_sd || copy_->isEnabled() || paste_->isEnabled() ||
                        (available && mount_ && mount_->isEnabled()));
    mkdir_->setEnabled((editable && (!fat_storage() || target.has_value())) || edit_sd);
    optimize_->setEnabled(editable && optimization_allowed_);
    const bool sd_entry = edit_sd && sd_item && !sd_item->path.empty();
    delete_->setEnabled(
        sd_entry || (main && edit_main && !main_selection(true).empty()) ||
        (editable && storage_delete_selection(*tree_, entries_, fat_storage()).has_value()));
    rename_->setEnabled(
        sd_entry ||
        (editable && storage_rename_selection(*tree_, entries_, fat_storage()).has_value()));
    update_capacity();
}

void StoragePanel::request_refresh() {
    refresh_pending_ = true;
}

void StoragePanel::update_refresh_indicator() {
    const bool warn = catalog_stale_ && !auto_refresh_->isChecked();
    stale_banner_->setVisible(warn);
    refresh_->setToolTip(warn ? ui("Storage has changed. Refresh to see the latest files.")
                              : ui("Refresh"));
}

void StoragePanel::reload(bool automatic) {
    if (busy() || !loaded_ || !available_ || runtime_.observation().examination_mode)
        return;
    main_probe_.reset();
    // Keep the old tree while reading; preserve its selection and open folders on success.
    on_busy_(true, ui("Reading storage…"));
    // Pause is a barrier; consume the actual revision after pausing, not the
    // earlier one observed while a write might still have been in progress.
    refresh_pending_ = false;
    const auto observed = runtime_.observation();
    // Legacy storage is read by cold-booting the flash alone. Reuse that
    // exact catalog until the machine or any medium changes. RAM and SD
    // must still be reread. USB disks also project live RAM into @MainMem.
    std::optional<StorageCatalog> cached;
    if (catalog_valid_ && !observed.usb_mass_storage && observed.storage_io_idle &&
        catalog_revision_ == observed.storage_revision)
        cached = StorageCatalog{entries_, capacity_, {}, obsolete_, internal_capacity_};
    catalog_valid_ = false;
    obsolete_.reset();
    sd_usage_.reset();
    catalog_revision_ = observed.storage_revision;
    try {
        catalog_.emplace(
            runtime_.submit([automatic, cached = std::move(cached)](Session& session) mutable {
                return inspect_storage(session, std::move(cached), automatic);
            }));
        set_status(ui("Reading…"));
    } catch (const std::exception& e) {
        entries_.clear();
        tree_->clear();
        refresh_media();
        on_busy_(false, {});
        set_status(localized_error(e.what()));
    }
    update_controls();
}

std::optional<std::vector<UsbEntry>> StoragePanel::cached_storage_entries() const {
    const auto observed = runtime_.observation();
    if (catalog_valid_ && !catalog_stale_ && observed.storage_io_idle &&
        catalog_revision_ == observed.storage_revision)
        return entries_;
    return std::nullopt;
}

StoragePanel::Inspection StoragePanel::inspect_storage(Session& session,
                                                       std::optional<StorageCatalog> cached,
                                                       bool automatic) {
    Inspection result;
    if (session.machine().board != BoardVariant::fd10_pro && !session.machine().examination_mode())
        result.main_files = session.main_memory_files();
    try {
        if (cached && !session.machine().examination_mode())
            result.internal = std::move(cached);
        else
            result.internal = session.storage_catalog();
    } catch (const UsbStorageNotReady& error) {
        result.internal_error = automatic ? "Refresh to read storage" : error.what();
    } catch (const std::exception& error) {
        result.internal_error = error.what();
    }
    if (const auto* card = session.machine().sd(); card && card->present()) {
        try {
            result.sd = read_sd_catalog(*card);
            result.sd_usage = read_sd_volume_usage(*card);
        } catch (const std::exception& error) {
            result.sd_error = error.what();
        }
    }
    return result;
}

bool StoragePanel::sd_editable() const {
    const auto state = runtime_.observation();
    return import_allowed_ && state.sd_present && state.sd_writable && !state.sd_busy &&
           sd_error_.empty();
}
std::optional<StoragePanel::SdItemSelection> StoragePanel::sd_item_selection() const {
    const auto items = all_selected_items(*tree_);
    if (items.size() != 1)
        return std::nullopt;
    return sd_item_at(items.front());
}
std::optional<StoragePanel::SdItemSelection> StoragePanel::sd_item_at(const QTreeWidgetItem* row,
                                                                      bool include_hidden) const {
    if (!sd_row(row) || (!include_hidden && row->isHidden()) || !runtime_.observation().sd_present)
        return std::nullopt;
    SdItemSelection result;
    bool valid = false;
    const auto size = row->data(0, sd_size_role).toUInt(&valid);
    if (valid)
        result.size = size;
    for (auto* item = row; item && item->parent(); item = item->parent())
        result.path.push_back(item->text(0).toStdU16String());
    std::ranges::reverse(result.path);
    return result;
}
std::optional<std::vector<std::u16string>> StoragePanel::sd_destination() const {
    auto item = sd_item_selection();
    if (!item)
        return std::nullopt;
    if (item->size)
        item->path.pop_back();
    return std::move(item->path);
}
void StoragePanel::import_sd_root() {
    import_sd({});
}
void StoragePanel::import_sd(const std::vector<std::u16string>& directory) {
    if (!loaded_ || !available_ || !sd_editable() || busy())
        return;
    const auto sources = QFileDialog::getOpenFileNames(
        this, ui("Import into %1").arg(sd_path_label(directory)), file_dialog_directory());
    import_sd_paths(directory, sources);
}
void StoragePanel::import_sd_paths(const std::vector<std::u16string>& directory,
                                   const QStringList& sources) {
    if (sources.empty() || !loaded_ || !available_ || !sd_editable() || busy())
        return;
    QStringList parent;
    for (const auto& component_name : directory)
        parent << QString::fromStdU16String(component_name);
    const auto existing = directory_names(*tree_, entries_, true, parent);
    std::vector<CopyName> incoming;
    for (const auto& source : sources) {
        const QFileInfo host(source);
        incoming.push_back({host.fileName(), QDir::toNativeSeparators(source), u64(host.size())});
    }
    try {
        const auto chosen = resolve_copy_names(*this, NameRules::fat, incoming, existing);
        if (!chosen)
            return;
        std::vector<SdEditRequest> requests;
        QStringList chosen_paths;
        for (const auto& pick : *chosen) {
            auto path = directory;
            path.push_back(
                (pick.replace ? existing.at(*pick.replace).name : pick.name).toStdU16String());
            std::optional<u32> expected;
            if (pick.replace)
                expected = u32(existing.at(*pick.replace).bytes);
            requests.push_back({pick.replace ? SdEdit::replace_file : SdEdit::import_file,
                                std::move(path),
                                {},
                                {},
                                expected});
            chosen_paths.append(sources.at(qsizetype(pick.index)));
        }
        start_sd_edit(std::move(requests), chosen_paths);
    } catch (const std::exception& error) {
        set_status(localized_error(error.what()));
    }
}
bool StoragePanel::eventFilter(QObject* watched, QEvent* event) {
    if (watched == this || watched == tree_->viewport()) {
        switch (event->type()) {
        case QEvent::DragEnter:
        case QEvent::DragMove:
        case QEvent::Drop: {
            auto* drop = static_cast<QDropEvent*>(event);
            if (event->type() == QEvent::Drop)
                end_file_drag();
            else
                track_file_drag(*drop);
            handle_file_drop(
                *drop, static_cast<QWidget*>(watched)->mapToGlobal(drop->position().toPoint()),
                event->type() == QEvent::Drop);
            return true;
        }
        case QEvent::DragLeave:
            end_file_drag();
            event->accept();
            return true;
        default:
            break;
        }
    }
    return QWidget::eventFilter(watched, event);
}

void StoragePanel::track_file_drag(const QDropEvent& event) {
    if (drag_timer_.isActive() || !event.spontaneous() ||
        !(event.possibleActions() & Qt::CopyAction))
        return;
    QStringList paths;
    for (const auto& url : event.mimeData()->urls()) {
        if (!url.isLocalFile() || !QFileInfo(url.toLocalFile()).isFile())
            return;
        paths.append(url.toLocalFile());
    }
    if (!paths.isEmpty()) {
        drag_paths_ = paths;
        drag_timer_.start();
    }
}

void StoragePanel::end_file_drag() {
    drag_timer_.stop();
    drag_paths_.clear();
    drag_position_.reset();
    clear_file_drop_target();
}

void StoragePanel::clear_file_drop_target() {
    static_cast<StorageDropTree*>(tree_)->highlight(nullptr);
    if (drop_status_) {
        if (status_->text() == drop_message_)
            set_status(*drop_status_);
        drop_status_.reset();
        drop_message_.clear();
    }
}

void StoragePanel::handle_file_drop(QDropEvent& event, const QPoint& global, bool commit) {
    auto* drop_tree = static_cast<StorageDropTree*>(tree_);
    QTreeWidgetItem* hovered = nullptr;
    const auto reject = [&] {
        // GII and external SD trees can contain read-only branches and
        // folder names which cannot be used as an import destination.
        // Allow travel through those rows without accepting a drop there.
        if (hovered && !commit) {
            drop_tree->highlight(hovered);
            if (drop_status_ && status_->text() == drop_message_)
                set_status(*drop_status_);
            if (event.type() == QEvent::DragEnter) {
                event.setDropAction(Qt::CopyAction);
                static_cast<QDragMoveEvent&>(event).accept(
                    QRect(event.position().toPoint(), QSize(1, 1)));
                return;
            }
        } else {
            clear_file_drop_target();
        }
        if (commit)
            event.ignore();
        else
            static_cast<QDragMoveEvent&>(event).ignore(
                QRect(event.position().toPoint(), QSize(1, 1)));
    };
    if (!loaded_ || !available_ || !import_allowed_ || busy() ||
        !(event.possibleActions() & Qt::CopyAction) || !event.mimeData()->hasUrls()) {
        reject();
        return;
    }
    const auto urls = event.mimeData()->urls();
    if (urls.empty()) {
        reject();
        return;
    }
    QStringList paths;
    for (const auto& url : urls) {
        const QFileInfo file(url.toLocalFile());
        if (!url.isLocalFile() || !file.isFile()) {
            reject();
            return;
        }
        // The chosen volume, not the suffix, determines the import path.
        // Reuse the same native filename/size checks as the file picker.
        paths.append(file.absoluteFilePath());
    }
    const auto pos = tree_->viewport()->mapFromGlobal(global);
    hovered = tree_->viewport()->rect().contains(pos) ? tree_->itemAt(pos) : nullptr;
    auto* item = hovered;
    if (!item) {
        const auto items = all_selected_items(*tree_);
        if (items.size() > 1) {
            reject();
            return;
        }
        if (!items.empty())
            item = items.front();
        else if (tree_->topLevelItemCount() && !sd_row(tree_->topLevelItem(0)))
            item = tree_->topLevelItem(0);
    }
    const bool main_target = main_programs_ && main_archive_target(item);
    if (item && (item->isHidden() || (main_row(item) && !main_target))) {
        reject();
        return;
    }
    const bool sd = sd_row(item);
    std::optional<std::vector<std::u16string>> sd_target;
    std::optional<std::string> internal;
    if (main_target) {
        internal = std::string{};
        if (item->parent() &&
            (item->data(0, Qt::UserRole).isValid() || item->data(0, main_index_role).isValid()))
            item = item->parent();
    } else if (sd) {
        if (!sd_editable()) {
            reject();
            return;
        }
        if (auto selected = sd_item_at(item)) {
            if (selected->size) {
                selected->path.pop_back();
                item = item->parent();
            }
            sd_target = std::move(selected->path);
        }
    } else if (catalog_valid_ || !item || !item->parent()) {
        internal = item ? storage_item_directory(item, entries_, fat_storage())
                        : std::optional<std::string>{std::string{}};
        if (item && item->parent() && item->data(0, Qt::UserRole).isValid())
            item = item->parent();
    }
    if (!sd_target && !internal) {
        reject();
        return;
    }
    event.setDropAction(Qt::CopyAction);
    if (!commit) {
        // An answer rectangle must not cover another row. Re-evaluate and
        // show native hover feedback whenever the OS reports motion.
        static_cast<QDragMoveEvent&>(event).accept(QRect(event.position().toPoint(), QSize(1, 1)));
        // Keep the visible row under the cursor highlighted even when
        // the actual destination is its parent, which can be off screen.
        drop_tree->highlight(hovered ? hovered : item);
        if (!drop_status_)
            drop_status_ = status_->text();
        QString destination = main_target ? ui("Main memory")
                              : sd_target ? sd_path_label(*sd_target)
                                          : ui("Storage memory");
        if (!sd_target && internal && !internal->empty()) {
            destination += QLatin1Char('/') + QString::fromStdString(*internal);
        }
        drop_message_ = ui("Import into %1").arg(destination);
        set_status(drop_message_);
        return;
    }
    event.accept();
    clear_file_drop_target();
    if (sd_target)
        import_sd_paths(*sd_target, paths);
    else
        on_import_(paths, std::move(*internal), main_target);
}

void StoragePanel::show_sd_progress(const QString& title) {
    // Use the main window even when the storage dock is floating.
    QWidget* owner = this;
    for (auto* ancestor = parentWidget(); ancestor; ancestor = ancestor->parentWidget()) {
        if (qobject_cast<QMainWindow*>(ancestor)) {
            owner = ancestor;
            break;
        }
    }
    sd_progress_dialog_ = new QDialog(owner);
    sd_progress_dialog_->setObjectName(QStringLiteral("sd-operation-progress"));
    sd_progress_dialog_->setWindowTitle(title);
    sd_progress_dialog_->setWindowModality(Qt::WindowModal);
    sd_progress_dialog_->setWindowFlag(Qt::WindowCloseButtonHint, true);
    auto* layout = new QVBoxLayout(sd_progress_dialog_);
    sd_progress_label_ = new QLabel(title, sd_progress_dialog_);
    sd_progress_label_->setWordWrap(true);
    layout->addWidget(sd_progress_label_);
    sd_progress_bar_ = new QProgressBar(sd_progress_dialog_);
    sd_progress_bar_->setRange(0, 0);
    layout->addWidget(sd_progress_bar_);
    // Closing the modal (including Escape) requests transactional cancellation.
    // The main window stays busy until the worker has finished or rolled back.
    connect(sd_progress_dialog_, &QDialog::rejected, this, [this] {
        if (cancel_flag_)
            cancel_flag_->store(true);
        set_status(ui("Cancelling storage operation…"));
    });
    sd_progress_dialog_->setMinimumWidth(380);
    sd_progress_dialog_->show();
}

void StoragePanel::update_sd_progress(const QString& message, int value, int maximum) {
    if (!sd_progress_dialog_)
        return;
    sd_progress_label_->setText(message);
    sd_progress_bar_->setRange(0, maximum);
    sd_progress_bar_->setValue(value);
}

void StoragePanel::close_sd_progress() {
    if (sd_progress_dialog_) {
        sd_progress_dialog_->hide();
        sd_progress_dialog_->setObjectName(QString{});
        sd_progress_dialog_->deleteLater();
    }
    sd_progress_dialog_ = nullptr;
    sd_progress_label_ = nullptr;
    sd_progress_bar_ = nullptr;
    sd_edit_progress_.reset();
}

void StoragePanel::start_sd_edit(std::vector<SdEditRequest> requests, const QStringList& sources) {
    if (!loaded_ || !available_ || !sd_editable() || busy() || requests.empty())
        return;
    QStringList removed;
    for (const auto& request : requests)
        if (request.edit == SdEdit::remove)
            removed.append(sd_path_label(request.path));
    if (!removed.isEmpty() && QMessageBox::question(this, ui("Delete"),
                                                    ui("Delete these items?") + QLatin1Char('\n') +
                                                        removed.join(QLatin1Char('\n')),
                                                    QMessageBox::Yes | QMessageBox::No,
                                                    QMessageBox::No) != QMessageBox::Yes)
        return;
    const auto title = sources.empty() ? ui("Updating storage…") : ui("Import");
    const auto initial_text =
        sources.empty() ? title : ui("Importing %1 / %2").arg(0).arg(qulonglong(requests.size()));
    on_busy_(true, initial_text);
    try {
        cancel_flag_ = std::make_shared<std::atomic_bool>(false);
        sd_edit_sources_ = std::size_t(sources.size());
        sd_edit_count_ = requests.size();
        sd_edit_progress_ = std::make_shared<std::atomic<std::size_t>>(0);
        sd_edit_task_.emplace(runtime_.submit([requests = std::move(requests), sources,
                                               flag = cancel_flag_, progress = sd_edit_progress_](
                                                  Session& session) mutable {
            for (qsizetype i = 0; i < sources.size(); ++i) {
                QFile file(sources[i]);
                if (!file.open(QIODevice::ReadOnly) || file.size() < 0 ||
                    quint64(file.size()) > std::numeric_limits<u32>::max())
                    throw Fault("Cannot read SD import file or file exceeds FAT maximum size");
                auto& bytes = requests.at(std::size_t(i)).bytes;
                bytes.resize(std::size_t(file.size()));
                std::size_t offset = 0;
                while (offset < bytes.size()) {
                    if (flag->load())
                        throw Fault("SD edit cancelled");
                    const auto amount = std::min<std::size_t>(bytes.size() - offset, 1024 * 1024);
                    if (file.read(reinterpret_cast<char*>(bytes.data() + offset), qint64(amount)) !=
                        qint64(amount))
                        throw Fault("SD import file read failed");
                    offset += amount;
                }
                if (file.size() != qint64(bytes.size()))
                    throw Fault("SD import file changed during read");
                progress->store(std::size_t(i) + 1);
            }
            session.edit_sd(
                requests, [flag] { return flag->load(); },
                [progress, initial = std::size_t(sources.size())](std::size_t n) {
                    progress->store(initial + n);
                });
            Inspection result;
            try {
                result.sd = read_sd_catalog(*session.machine().sd());
                result.sd_usage = read_sd_volume_usage(*session.machine().sd());
            } catch (const std::exception& error) {
                result.sd_error = error.what();
            }
            return result;
        }));
        show_sd_progress(ui("Updating storage…"));
        set_status(ui("Updating storage…"));
    } catch (const std::exception& error) {
        close_sd_progress();
        cancel_flag_.reset();

        on_busy_(false, {});
        set_status(localized_error(error.what()));
    }
    update_controls();
}
StoragePanel::SdSelection StoragePanel::sd_selection() const {
    const auto state = runtime_.observation();
    if (!state.sd_present || state.sd_busy || !sd_error_.empty())
        return {};
    const auto selection = all_selected_items(*tree_);
    if (selection.empty() || !std::ranges::all_of(selection, sd_row))
        return {};
    SdSelection result;
    // A selected directory owns its whole subtree. A hidden selection
    // with no selected visible parent does not add an unrelated file.
    for (QTreeWidgetItemIterator it(tree_); *it; ++it) {
        const auto* row = *it;
        if (!row->parent() || !sd_row(row))
            continue;
        for (const auto* ancestor = row; ancestor; ancestor = ancestor->parent()) {
            if (!ancestor->isSelected() || ancestor->isHidden())
                continue;
            auto item = sd_item_at(row, true);
            if (!item)
                return {};
            result.push_back(std::move(*item));
            break;
        }
    }
    return result;
}

void StoragePanel::export_sd(SdSelection selection) {
    if (busy() || !loaded_ || !available_ || selection.empty() || runtime_.observation().sd_busy)
        return;
    const auto chosen = all_selected_items(*tree_);
    const bool single = selection.size() == 1 && selection.front().size && chosen.size() == 1 &&
                        chosen.front()->data(0, sd_size_role).isValid();
    QString path;
    if (single) {
        auto suggested = QString::fromStdU16String(selection.front().path.back());
        suggested.replace(QLatin1Char('/'), QLatin1Char('_'));
        suggested.replace(QLatin1Char('\\'), QLatin1Char('_'));
        path = QFileDialog::getSaveFileName(this, ui("Export file"),
                                            QDir(file_dialog_directory()).filePath(suggested), {});
    } else {
        path = QFileDialog::getExistingDirectory(this, ui("Choose parent folder for export"),
                                                 file_dialog_directory());
    }
    if (path.isEmpty())
        return;
    on_busy_(true, ui("Exporting…"));
    try {
        cancel_flag_ = std::make_shared<std::atomic_bool>(false);
        sd_export_progress_ = std::make_shared<std::atomic<u64>>(0);
        sd_export_size_ = 0;
        for (const auto& entry : selection)
            sd_export_size_ += entry.size.value_or(0);
        sd_export_task_.emplace(runtime_.submit(
            [selection = std::move(selection), path, single, flag = cancel_flag_,
             progress = sd_export_progress_](Session& session) -> std::pair<u64, QString> {
                const auto* card = session.machine().sd();
                if (!card || !card->present() || card->busy())
                    throw Fault("SD inspection requires an inserted, idle card");
                const auto write = [&](QFileDevice& file, const SdItemSelection& item) {
                    stream_sd_file(
                        *card, item.path, *item.size,
                        [&](std::span<const u8> bytes) {
                            if (file.write(reinterpret_cast<const char*>(bytes.data()),
                                           qint64(bytes.size())) != qint64(bytes.size()))
                                throw Fault("Export write failed");
                            *progress += bytes.size();
                        },
                        [flag] { return flag->load(); });
                    if (!file.flush())
                        throw Fault("Export write failed");
                    if (flag->load())
                        throw Fault("SD export cancelled");
                };
                if (single) {
                    QSaveFile file(path);
                    if (!file.open(QIODevice::WriteOnly))
                        throw Fault("Output exists or is not writable");
                    write(file, selection.front());
                    FileSdImage::check_export_target(std::filesystem::path(path.toStdU16String()));
                    if (!file.commit())
                        throw Fault("Export write failed");
                    return {*selection.front().size, {}};
                }
                // A failed or cancelled batch removes its own directory. Keep the
                // full SD paths so identical names under different parents coexist.
                QTemporaryDir folder(QDir(path).filePath(QStringLiteral("Emu98-export-XXXXXX")));
                if (!folder.isValid())
                    throw Fault("Could not create export folder");
                const QDir target(folder.path());
                u64 count = 0;
                for (const auto& item : selection) {
                    if (flag->load())
                        throw Fault("SD export cancelled");
                    QStringList parts;
                    for (const auto& part : item.path) {
                        const auto name = QString::fromStdU16String(part);
                        if (name.isEmpty() || !safe_export_component(name.toStdString()))
                            throw Fault("Output exists or is not writable");
                        parts << name;
                    }
                    const auto relative = parts.join('/');
                    if (item.size)
                        parts.removeLast();
                    if (!parts.empty() && !target.mkpath(parts.join('/')))
                        throw Fault("Could not create export folder");
                    if (item.size) {
                        QFile file(target.filePath(relative));
                        if (!file.open(QIODevice::WriteOnly | QIODevice::NewOnly))
                            throw Fault("Output exists or is not writable");
                        write(file, item);
                        ++count;
                    }
                }
                if (flag->load())
                    throw Fault("SD export cancelled");
                folder.setAutoRemove(false);
                return {count, folder.path()};
            }));
        show_sd_progress(ui("Exporting…"));
        set_status(ui("Exporting…"));
    } catch (const std::exception& error) {
        close_sd_progress();
        cancel_flag_.reset();
        sd_export_progress_.reset();

        on_busy_(false, {});
        set_status(localized_error(error.what()));
    }
    update_controls();
}

std::vector<std::size_t> StoragePanel::main_selection(bool editable_only) const {
    const auto selected = all_selected_items(*tree_);
    std::set<std::size_t> indices;
    for (const auto* item : selected) {
        if (item->isHidden() || !main_row(item))
            return {};
        const auto add = [&](const QTreeWidgetItem* row) {
            bool ok = false;
            const auto i = row->data(0, main_index_role).toULongLong(&ok);
            if (!ok || i >= main_files_.size() ||
                (editable_only && !editable_g1m_file(main_files_[std::size_t(i)]) &&
                 (fat_storage() || !editable_main_record(main_files_[std::size_t(i)]))))
                return false;
            indices.insert(std::size_t(i));
            return true;
        };
        if (item->childCount()) {
            // Copy the complete category, and refuse deletion of hidden files.
            for (int i = 0; i < item->childCount(); ++i) {
                const auto* child = item->child(i);
                if ((editable_only && child->isHidden()) || !add(child))
                    return {};
            }
        } else if (!add(item))
            return {};
    }
    return {indices.begin(), indices.end()};
}

bool StoragePanel::main_paste_target(const QTreeWidgetItem* target) const {
    if (!main_programs_ || !target || target->isHidden() || copied_.empty())
        return false;
    if (!copied_main_.empty()) {
        const auto target_path = target->data(0, path_role).toString();
        if (fat_storage() &&
            fixed_msc_record(copied_main_.front().name, copied_main_.front().data.size()))
            return target_path == QStringLiteral("/@MainMem") ||
                   (copied_main_.size() == 1 &&
                    target_path ==
                        QLatin1Char('/') + QString::fromStdString(copied_main_.front().name));
        return main_archive_target(target) &&
               std::ranges::all_of(copied_main_, [](const StorageFile& file) {
                   return is_main_archive(QString::fromStdString(file.name));
               });
    }
    return main_archive_target(target) && std::ranges::all_of(copied_, [&](const auto& file) {
               if (const auto* path = std::get_if<std::string>(&file.source);
                   path && fat_storage() && fat_mainmem_path(*path))
                   return false;
               return !file.directory && is_main_archive(file.name);
           });
}

std::vector<StoragePanel::CopiedFile> StoragePanel::copy_selection() const {
    const auto items = all_selected_items(*tree_);
    if (items.empty())
        return {};
    std::vector<CopiedFile> result;
    if (std::ranges::any_of(items, main_row)) {
        for (const auto index : main_selection(false)) {
            const auto& file = main_files_[index];
            result.push_back(
                {main_memory_path(file), u32(file.data.size()), QString::fromStdString(file.name)});
        }
        return result;
    }
    const auto append = [&](auto&& self, const QTreeWidgetItem* item,
                            std::optional<std::size_t> parent) -> bool {
        if ((!parent && item->isHidden()) || !item->parent())
            return false;
        const auto index = result.size();
        if (sd_row(item)) {
            const auto source = sd_item_at(item, parent.has_value());
            if (!source || source->path.empty() || !sd_error_.empty())
                return false;
            result.push_back(
                {source->path, source->size.value_or(0), item->text(0), !source->size, parent});
        } else {
            bool ok = false;
            const auto key = item->data(0, Qt::UserRole).toULongLong(&ok);
            if (!catalog_valid_ || (ok && key >= entries_.size()))
                return false;
            const bool fat = fat_storage();
            if (!ok) {
                const auto directory = item->data(0, path_role).toString().mid(1).toStdString();
                if (directory.empty() ||
                    (fat ? !fat_directory(directory) : !decode_storage_component(directory, 8)))
                    return false;
                result.push_back({directory, 0, item->text(0), true, parent});
            } else {
                const auto& entry = entries_[std::size_t(key)];
                const auto path =
                    entry.directory.empty() ? entry.name : entry.directory + "/" + entry.name;
                // Projected data may be copied out, never pasted into the reserved directory.
                const bool projected = fat && main_programs_ && !entry.name.empty() &&
                                       fat_mainmem_path(path) && fat_storage_path(path);
                if ((!projected && !editable_file(entry, fat)) ||
                    (!fat && (!entry.size || entry.size > native_storage_capacity)))
                    return false;
                result.push_back({path, entry.size,
                                  fat ? QString::fromStdString(entry.name)
                                      : display_name(entry.name, filename_encoding_),
                                  false, parent});
            }
        }
        if (result.back().directory)
            for (int j = 0; j < item->childCount(); ++j)
                if (!self(self, item->child(j), index))
                    return false;
        return true;
    };
    for (const auto* item : items) {
        bool covered = false;
        for (const auto* ancestor = item->parent(); ancestor; ancestor = ancestor->parent())
            if (ancestor->isSelected()) {
                covered = true;
                break;
            }
        if (!covered && !append(append, item, std::nullopt))
            return {};
    }
    return result;
}

void StoragePanel::copy_selected() {
    if (busy() || !available_)
        return;
    auto files = copy_selection();
    if (files.empty())
        return;
    std::vector<StorageFile> captured;
    if (std::holds_alternative<MainMemoryPath>(files.front().source)) {
        for (auto index : main_selection(false))
            captured.push_back(main_files_[index]);
    } else if (fat_storage() && std::ranges::all_of(files, [](const auto& entry) {
                   const auto* path = std::get_if<std::string>(&entry.source);
                   return path && fixed_msc_record(*path, entry.size);
               })) {
        preparing_paste_ = true;
        on_busy_(true, ui("Reading storage…"));
        const auto resume = qScopeGuard([this] {
            close_sd_progress();
            cancel_flag_.reset();
            preparing_paste_ = false;
            on_busy_(false, {});
            update_controls();
        });
        try {
            captured = read_clipboard(files);
        } catch (const std::exception& error) {
            set_status(localized_error(error.what()));
            return;
        }
    }
    copied_main_ = std::move(captured);
    copied_ = std::move(files);
    set_status(ui("Copied %1 files").arg(qulonglong(copied_.size())));
    update_controls();
}

std::vector<StorageFile> StoragePanel::read_clipboard(std::vector<CopiedFile> clipboard) {
    cancel_flag_ = std::make_shared<std::atomic_bool>(false);
    auto task = runtime_.submit([clipboard = std::move(clipboard),
                                 flag = cancel_flag_](Session& session) {
        const auto cancelled = [flag] { return flag->load(); };
        std::vector<std::string> paths;
        std::size_t sd_bytes = 0;
        for (const auto& entry : clipboard) {
            if (std::holds_alternative<std::vector<std::u16string>>(entry.source)) {
                if (entry.size > SparseSdImage::max_pages * SparseSdImage::page_size / 2 - sd_bytes)
                    throw Fault("Storage copy exceeds the transaction size limit");
                sd_bytes += entry.size;
            }
            if (const auto* path = std::get_if<std::string>(&entry.source))
                paths.push_back(*path);
        }
        auto flash = paths.empty() ? std::vector<StorageFile>{}
                                   : session.export_storage_batch(paths, cancelled);
        std::vector<StorageFile> staged;
        std::size_t index = 0;
        for (const auto& entry : clipboard) {
            StorageFile file{entry.name.toStdString(), {}};
            if (const auto* path = std::get_if<std::string>(&entry.source)) {
                const auto& original = flash.at(index);
                if (original.name != *path)
                    throw Fault("Storage copy source changed; refresh storage");
                if (fixed_msc_record(*path, entry.size))
                    file.name = *path;
                file.data = std::move(flash[index++].data);
            } else {
                const auto* card = session.machine().sd();
                if (!card || !card->present() || card->busy())
                    throw Fault("Storage copy source changed; refresh storage");
                stream_sd_file(
                    *card, std::get<std::vector<std::u16string>>(entry.source), entry.size,
                    [&](std::span<const u8> chunk) {
                        file.data.insert(file.data.end(), chunk.begin(), chunk.end());
                    },
                    cancelled);
            }
            if (file.data.size() != entry.size)
                throw Fault("Storage copy source changed; refresh storage");
            staged.push_back(std::move(file));
        }
        return staged;
    });
    show_sd_progress(ui("Reading storage…"));
    QEventLoop wait;
    QTimer poll;
    connect(&poll, &QTimer::timeout, &wait, [&] {
        if (task.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
            wait.quit();
    });
    poll.start(20);
    wait.exec();
    poll.stop();
    auto files = task.get();
    close_sd_progress();
    if (cancel_flag_->load())
        throw Fault("Storage operation cancelled");
    return files;
}

static QString fat_name_error(const QString& text) {
    if (text.size() > 255)
        return ui("Use a name of at most 255 characters.");
    if (text.endsWith(' ') || text.endsWith('.'))
        return ui("Remove the space or dot at the end of the name.");
    for (const auto c : text)
        if (QStringLiteral("<>:\"/\\|?*").contains(c))
            return ui("Remove the following character from the name: %1.").arg(c);
    const auto parsed = fat_storage_path(text.toStdString());
    return parsed && parsed->size() == 1 ? QString{}
                                         : ui("Choose a different name. This name is reserved or "
                                              "contains a control character.");
}

static QString folder_name_error() {
    return ui("Use 1-8 letters (A-Z), digits or underscores for the folder name.");
}
static QString filename_error() {
    return ui("Use 1-8 letters (A-Z), digits or underscores, then a dot "
              "and a 1-3 character extension. Example: DATA.G1M.");
}

void StoragePanel::paste_main() {
    const auto message = ui("Copying files…");
    preparing_paste_ = true;
    on_busy_(true, message);
    auto resume = qScopeGuard([this] {
        close_sd_progress();
        cancel_flag_.reset();
        preparing_paste_ = false;
        on_busy_(false, {});
        update_controls();
    });
    try {
        // Main-memory records are captured at Copy, so a subsequent Delete
        // does not discard the only copy of an application file or program.
        auto files = copied_main_;
        QStringList sources;
        for (const auto& file : copied_)
            sources.push_back(file.name);
        if (files.empty()) {
            // Read the actual archive contents once. Filename collisions tell
            // us nothing about the program names inside an SD or flash G1M.
            files = read_clipboard(copied_);
        }
        const auto current =
            runtime_.call([](Session& session) { return session.machine().main_memory_files(); });
        auto conflict = ProgramConflict::reject;
        if (!files.empty() && fixed_msc_record(files.front().name, files.front().data.size())) {
            // Applications and fixed records have OS-defined names. They
            // can be restored in place, but cannot have numbered siblings.
            std::vector<CopyName> incoming, existing;
            for (const auto& file : files) {
                const bool fixed = fixed_msc_record(file.name, file.data.size());
                const auto path = fixed ? MainMemoryPath{"", file.name} : main_memory_path(file);
                const auto name =
                    QString::fromStdString(fixed ? path.name : path.category + "/" + path.name);
                const auto target = std::ranges::find(current, path, main_memory_path);
                if (fixed || target != current.end())
                    existing.push_back(
                        {name, ui("Main memory"), fixed ? file.data.size() : target->data.size()});
                incoming.push_back({name, ui("Clipboard"), file.data.size()});
            }
            const auto picks = resolve_copy_names(*this, NameRules::fixed, incoming, existing);
            if (!picks)
                return;
            std::vector<StorageFile> chosen;
            for (const auto& pick : *picks) {
                if (pick.replace)
                    conflict = ProgramConflict::replace;
                chosen.push_back(std::move(files.at(pick.index)));
            }
            files = std::move(chosen);
        } else {
            auto plan = prepare_main_import(*this, std::move(files), sources, current);
            if (!plan)
                return;
            files = std::move(plan->files);
            if (!plan->replace.empty())
                conflict = ProgramConflict::replace;
        }
        if (files.empty())
            return;
        preparing_paste_ = false;
        resume.dismiss();
        start_transfer(
            message, true,
            [files = std::move(files), conflict](Session& session, const auto& cancelled) {
                session.restore_main_records(files, conflict, cancelled);
            },
            true);
    } catch (const std::exception& error) {
        set_status(localized_error(error.what()));
    }
}

void StoragePanel::paste_selected() {
    if (busy() || !available_ || !loaded_ || !import_allowed_ || copied_.empty() ||
        !paste_->isEnabled())
        return;
    const auto selection = all_selected_items(*tree_);
    if (selection.size() == 1 && main_paste_target(selection.front())) {
        paste_main();
        return;
    }
    auto sd = sd_destination();
    auto native = import_directory();
    if (sd ? !sd_editable() : (!catalog_valid_ || !native))
        return;
    const bool fat = sd.has_value() || fat_storage();
    QStringList parent;
    if (sd) {
        for (const auto& part : *sd)
            parent << QString::fromStdU16String(part);
    } else if (!native->empty())
        parent = QString::fromStdString(*native).split('/');
    // Ctrl+C, Ctrl+V with the source folder still selected means a copy
    // alongside the original, never a recursive copy into itself.
    const auto destination = [&](const QStringList& components) -> StoragePath {
        if (!sd)
            return components.join('/').toStdString();
        std::vector<std::u16string> parts;
        for (const auto& component_name : components)
            parts.push_back(component_name.toStdU16String());
        return parts;
    };
    if (!parent.empty() && copied_.front().directory &&
        copied_.front().source == destination(parent))
        parent.removeLast();
    for (const auto& file : copied_) {
        if (file.parent || !file.directory)
            continue;
        for (qsizetype i = 1; i <= parent.size(); ++i)
            if (destination(parent.mid(0, i)) == file.source) {
                set_status(ui("A folder cannot be copied into itself."));
                return;
            }
    }
    const auto message = ui("Copying files…");
    preparing_paste_ = true;
    on_busy_(true, message);
    auto resume = qScopeGuard([this] {
        preparing_paste_ = false;
        on_busy_(false, {});
        update_controls();
    });
    std::vector<StorageCopyRequest> requests;
    // Resolve folders before descendants. A merged directory contributes
    // no destructive edit; only explicitly approved colliding files do.
    using SourceFolders = std::set<std::optional<std::size_t>>;
    const auto plan = [&](auto&& self, const SourceFolders& source_parents,
                          const QStringList& target) -> bool {
        const auto existing = directory_names(*tree_, entries_, sd.has_value(), target);
        std::vector<CopyName> incoming;
        std::vector<std::size_t> indices;
        for (std::size_t i = 0; i < copied_.size(); ++i) {
            const auto& file = copied_[i];
            if (!source_parents.contains(file.parent))
                continue;
            if (file.directory && !fat && !target.empty())
                throw Fault(
                    ui("This calculator supports folders only at the storage root.").toStdString());
            auto name = fat ? file.name : file.name.toUpper();
            if (const auto* source = std::get_if<MainMemoryPath>(&file.source);
                !sd && fat && source && source->category == "PROGRAM")
                name = QString::fromStdString(
                    projected_program_filename(file.name.chopped(4).toStdString()));
            const auto valid = [&](const QString& candidate) {
                if (candidate.isEmpty() || candidate == QStringLiteral(".") ||
                    candidate == QStringLiteral("..") || candidate.contains(QLatin1Char('/')) ||
                    candidate.contains(QLatin1Char('\\')))
                    return false;
                if (!fat)
                    return file.directory ? component(candidate.toStdString(), 8)
                                          : filename_component(candidate.toStdString());
                const auto path = fat_storage_path(candidate.toStdString());
                return path && path->size() == 1;
            };
            if (!valid(name)) {
                bool accepted = false;
                name =
                    input_name(this, ui("Copy"), ui("Choose a new filename"), name, &accepted,
                               [&](const QString& candidate) {
                                   if (fat)
                                       return fat_name_error(candidate);
                                   if (valid(candidate.toUpper()))
                                       return QString{};
                                   return file.directory ? folder_name_error() : filename_error();
                               });
                if (!accepted)
                    return false;
                if (!fat)
                    name = name.toUpper();
                if (!valid(name))
                    throw Fault(ui("Invalid or existing filename").toStdString());
            }
            QString origin;
            if (const auto* path = std::get_if<std::string>(&file.source))
                origin = ui("Storage memory") + QLatin1Char('/') + QString::fromStdString(*path);
            else if (const auto* parts = std::get_if<std::vector<std::u16string>>(&file.source)) {
                origin = ui("SD card");
                for (const auto& part : *parts)
                    origin += QLatin1Char('/') + QString::fromStdU16String(part);
            } else
                origin = ui("Main memory") + QLatin1Char('/') + file.name;
            indices.push_back(i);
            incoming.push_back({name, origin, file.size, file.directory});
        }
        const auto selected =
            resolve_copy_names(*this, fat ? NameRules::fat : NameRules::native, incoming, existing);
        if (!selected)
            return false;
        std::map<QString, SourceFolders> folders;
        for (const auto& pick : *selected) {
            const auto index = indices.at(pick.index);
            const auto& file = copied_[index];
            auto child = target;
            child.push_back(pick.replace ? existing.at(*pick.replace).name : pick.name);
            const auto output = destination(child);
            if (output == file.source)
                continue;
            if (file.directory) {
                auto& sources = folders[child.back()];
                if (sources.empty() && !pick.replace)
                    requests.push_back({file.source, output, 0, true});
                sources.insert(index);
            } else {
                std::optional<u32> length;
                if (pick.replace)
                    length = u32(existing.at(*pick.replace).bytes);
                requests.push_back({file.source, output, file.size, false, length});
            }
        }
        for (const auto& [folder, sources] : folders) {
            auto child = target;
            child.push_back(folder);
            if (!self(self, sources, child))
                return false;
        }
        return true;
    };
    try {
        if (!plan(plan, {std::nullopt}, parent) || requests.empty())
            return;
    } catch (const std::exception& error) {
        set_status(localized_error(error.what()));
        return;
    }
    resume.dismiss();
    preparing_paste_ = false;
    start_transfer(
        message, false,
        [requests = std::move(requests)](Session& session, const auto& cancelled) {
            session.copy_storage_files(requests, cancelled);
        },
        true);
}

void StoragePanel::start_transfer(
    const QString& message, bool main_only,
    std::function<void(Session&, const std::function<bool()>&)> transfer, bool paused) {
    if (!paused)
        on_busy_(true, message);
    std::optional<StorageCatalog> cached;
    if (main_only && !fat_storage() && catalog_valid_ &&
        catalog_revision_ == runtime_.observation().storage_revision)
        cached = StorageCatalog{entries_, capacity_, {}, obsolete_, internal_capacity_};
    try {
        cancel_flag_ = std::make_shared<std::atomic_bool>(false);
        copy_task_.emplace(
            runtime_.submit([transfer = std::move(transfer), cached = std::move(cached),
                             flag = cancel_flag_](Session& session) mutable {
                transfer(session, [flag] { return flag->load(); });
                return inspect_storage(session, std::move(cached));
            }));
        show_sd_progress(message);
        set_status(message);
    } catch (const std::exception& error) {
        close_sd_progress();
        cancel_flag_.reset();
        on_busy_(false, {});
        set_status(localized_error(error.what()));
    }
    update_controls();
}

void StoragePanel::export_selected() {
    const auto selection = all_selected_items(*tree_);
    if (std::ranges::any_of(selection, main_row)) {
        if (selection.size() != 1 || busy() || !loaded_ || !available_)
            return;
        bool ok = false;
        const auto i = selection.front()->data(0, main_index_role).toULongLong(&ok);
        if (!ok || i >= main_files_.size())
            return;
        const auto file = main_files_[std::size_t(i)];
        auto name = QString::fromStdString(file.name);
        for (auto& c : name)
            if (QStringLiteral("/\\:*?\"<>|").contains(c))
                c = QLatin1Char('_');
        const auto path = QFileDialog::getSaveFileName(
            this, ui("Export file"), QDir(file_dialog_directory()).filePath(name), {});
        if (!path.isEmpty()) {
            try {
                write_export(path, file.data);
                set_status(ui("Exported %1 bytes").arg(qulonglong(file.data.size())));
            } catch (const std::exception& e) {
                QMessageBox::warning(this, ui("Export failed"), localized_error(e.what()));
            }
        }
        return;
    }
    if (auto sd = sd_selection(); !sd.empty()) {
        export_sd(std::move(sd));
        return;
    }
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
        path = QFileDialog::getSaveFileName(
            this, ui("Export file"),
            QDir(file_dialog_directory())
                .filePath(QString::fromStdString(entries_[rows.front()].name)),
            {});
    } else {
        path = QFileDialog::getExistingDirectory(this, ui("Choose parent folder for export"),
                                                 file_dialog_directory());
    }
    if (path.isEmpty())
        return;
    on_busy_(true, ui("Exporting…"));
    try {
        output_ = path;
        export_task_.emplace(runtime_.submit([guests = std::move(guests)](Session& session) {
            return session.export_storage_batch(guests);
        }));
        set_status(ui("Exporting…"));
    } catch (const std::exception& e) {
        on_busy_(false, {});
        set_status(localized_error(e.what()));
    }
    update_controls();
}

static std::optional<std::string> fat_name_dialog(QWidget* parent, const QString& title,
                                                  const QString& initial = {}) {
    const auto name = input_name(parent, title, ui("New name"), initial, nullptr, fat_name_error,
                                 QStringLiteral("storage-fat-name"));
    if (name.isEmpty() || name == initial)
        return std::nullopt;
    return name.toStdString();
}

void StoragePanel::create_directory() {
    if (!mkdir_->isEnabled())
        return;
    if (auto directory = sd_destination()) {
        bool ok = false;
        const auto name =
            input_name(this, ui("New folder…"), ui("New name"), {}, &ok, fat_name_error);
        if (ok && !name.isEmpty()) {
            directory->push_back(name.toStdU16String());
            start_sd_edit(
                {{SdEdit::create_directory, std::move(*directory), {}, {}, std::nullopt}});
        }
        return;
    }
    if (fat_storage()) {
        const auto directory = import_directory();
        if (!directory)
            return;
        if (const auto name = fat_name_dialog(this, ui("New folder…")))
            start_edit({StorageEdit::create_directory,
                        {directory->empty() ? *name : *directory + "/" + *name}});
        return;
    }
    bool ok = false;
    const auto name =
        input_name(this, ui("New folder…"),
                   ui("Folder name (1-8 ASCII letters, digits or underscores)"), {}, &ok,
                   [](const QString& value) {
                       return component(value.trimmed().toUpper().toStdString(), 8)
                                  ? QString{}
                                  : folder_name_error();
                   })
            .trimmed()
            .toUpper();
    if (!ok)
        return;
    const auto guest = name.toStdString();
    start_edit({StorageEdit::create_directory, {guest}});
}

void StoragePanel::delete_selected() {
    if (!delete_->isEnabled())
        return;
    if (std::ranges::any_of(all_selected_items(*tree_), main_row)) {
        std::vector<StorageFile> confirmed;
        QStringList names;
        for (auto i : main_selection(true)) {
            confirmed.push_back(main_files_[i]);
            names.append(QString::fromStdString(main_files_[i].name));
        }
        if (confirmed.empty() ||
            QMessageBox::question(
                this, ui("Delete"),
                ui("Delete these items?") + QStringLiteral("\n") + names.join(QLatin1Char('\n')),
                QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
            return;
        start_transfer(ui("Deleting files…"), true,
                       [confirmed = std::move(confirmed)](Session& session, const auto& cancelled) {
                           session.delete_main_programs(confirmed, cancelled);
                       });
        return;
    }
    if (auto item = sd_item_selection(); item && !item->path.empty()) {
        start_sd_edit({{SdEdit::remove, std::move(item->path), {}, {}, item->size}});
        return;
    }
    auto selection = storage_delete_selection(*tree_, entries_, fat_storage());
    if (selection)
        start_edit(std::move(*selection));
}

void StoragePanel::rename_selected() {
    if (!rename_->isEnabled())
        return;
    if (auto item = sd_item_selection(); item && !item->path.empty()) {
        bool ok = false;
        const auto next =
            input_name(this, ui("Rename…"), ui("New name"),
                       QString::fromStdU16String(item->path.back()), &ok, fat_name_error);
        if (ok && !next.isEmpty() && next.toStdU16String() != item->path.back())
            start_sd_edit(
                {{SdEdit::rename, std::move(item->path), next.toStdU16String(), {}, item->size}});
        return;
    }
    auto selection = storage_rename_selection(*tree_, entries_, fat_storage());
    if (!selection)
        return;
    const auto& source = selection->paths.front();
    const auto slash = source.rfind('/');
    const auto name = slash == std::string::npos ? source : source.substr(slash + 1);
    if (fat_storage()) {
        if (const auto next = fat_name_dialog(this, ui("Rename…"), QString::fromStdString(name))) {
            selection->paths.push_back(
                slash == std::string::npos ? *next : source.substr(0, slash + 1) + *next);
            start_edit(std::move(*selection));
        }
        return;
    }
    bool ok = false;
    const auto next =
        input_name(this, ui("Rename…"), ui("New name"), QString::fromStdString(name), &ok,
                   [&](const QString& value) {
                       const auto proposed = value.trimmed().toUpper().toStdString();
                       const bool valid = selection->edit == StorageEdit::rename_directory
                                              ? component(proposed, 8)
                                              : filename_component(proposed);
                       if (valid)
                           return QString{};
                       return selection->edit == StorageEdit::rename_directory ? folder_name_error()
                                                                               : filename_error();
                   })
            .trimmed()
            .toUpper()
            .toStdString();
    if (!ok || next == name)
        return;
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
    const bool optimizing = selection.edit == StorageEdit::optimize;
    const auto title = optimizing ? ui("Optimize storage…")
                       : creating ? ui("New folder…")
                       : renaming ? ui("Rename…")
                                  : ui("Delete…");
    const auto question = optimizing ? ui("Optimize storage using the original OS?")
                          : creating ? ui("Create this folder?")
                          : renaming ? ui("Rename this item (including folder contents)?")
                                     : ui("Delete these items?");
    QMessageBox confirm(QMessageBox::Question, title, question,
                        QMessageBox::Yes | QMessageBox::Cancel, this);
    const auto summary = paths.mid(0, 5).join(QLatin1Char('\n'));
    confirm.setInformativeText(
        (optimizing ? ui("The calculator may switch applications.")
                    : ui("The calculator may switch to LINK.")) +
        QStringLiteral("\n\n") + summary +
        (paths.size() > 5 ? QStringLiteral("\n… (%1)").arg(paths.size()) : QString{}));
    confirm.setTextFormat(Qt::PlainText);
    if (paths.size() > 5)
        confirm.setDetailedText(paths.join(QLatin1Char('\n')));
    confirm.setDefaultButton(QMessageBox::Cancel);
    if (confirm.exec() != QMessageBox::Yes)
        return;
    const auto message = optimizing ? ui("Optimizing storage…") : ui("Updating storage…");
    on_busy_(true, message);
    try {
        cancel_flag_ = std::make_shared<std::atomic_bool>(false);
        edit_stage_ = std::make_shared<std::atomic<StorageEditStage>>(StorageEditStage::preparing);
        edit_task_.emplace(runtime_.submit([request = std::move(selection), flag = cancel_flag_,
                                            stage = edit_stage_](Session& session) {
            return session.edit_storage(
                request.edit, request.paths, [flag] { return flag->load(); },
                [stage](StorageEditStage value) { stage->store(value); });
        }));
        set_status(message);
        show_sd_progress(message);
        // The native optimizer has no byte counter. Keep the same busy
        // progress style as other operations without a measurable total.
        update_sd_progress(ui("Preparing storage operation…"), 0, 0);
    } catch (const std::exception& e) {
        close_sd_progress();
        cancel_flag_.reset();
        edit_stage_.reset();

        on_busy_(false, {});
        set_status(localized_error(e.what()));
    }
    update_controls();
}

void StoragePanel::populate() {
    clear_file_drop_target();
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
    sd_item_ = nullptr;
    tree_->clear();
    if (catalog_valid_) {
        render_storage_tree(*tree_, entries_, size_style_, filename_encoding_, fat_storage());
        tree_->topLevelItem(0)->setText(
            1, internal_capacity_ ? display_size(*internal_capacity_, size_style_)
               : fat_storage()    ? QString{}
                                  : display_size(1536u * 1024u, size_style_));
    }
    if (fat_storage() && main_programs_ && catalog_valid_) {
        // Keep the OS projection intact. Fixed files use their exact USB
        // paths for restore. Only PROGRAM rows map to deletable RAM items.
        QTreeWidgetItem* root = nullptr;
        QTreeWidgetItem* group = nullptr;
        for (QTreeWidgetItemIterator it(tree_); *it; ++it) {
            const auto path = (*it)->data(0, path_role).toString();
            if (path == QStringLiteral("/@MainMem"))
                root = *it;
            if (path == QStringLiteral("/@MainMem/PROGRAM"))
                group = *it;
        }
        if (root && !group) {
            group = new QTreeWidgetItem(root, {QStringLiteral("PROGRAM")});
            group->setData(0, path_role, QStringLiteral("/@MainMem/PROGRAM"));
            group->setIcon(0, style()->standardIcon(QStyle::SP_DirIcon));
        }
        if (group) {
            group->setData(0, main_group_role, true);
            group->setToolTip(0, ui("Import G1M or G2M archives"));
            std::map<QString, std::size_t> projection;
            for (std::size_t i = 0; i < main_files_.size(); ++i) {
                const auto& file = main_files_[i];
                if (main_memory_path(file).category != "PROGRAM")
                    continue;
                const auto base = std::string_view(file.name).substr(0, file.name.size() - 4);
                const auto name = QString::fromStdString(projected_program_filename(base));
                // Never choose between ambiguous aliases on a destructive operation.
                auto [at, inserted] = projection.emplace(name, i);
                if (!inserted)
                    at->second = main_files_.size();
            }
            for (int k = 0; k < group->childCount(); ++k) {
                auto* item = group->child(k);
                const auto match = projection.find(item->text(0));
                if (match == projection.end() || match->second >= main_files_.size())
                    continue;
                item->setData(0, main_index_role, qulonglong(match->second));
                item->setText(0, QString::fromStdString(main_files_[match->second].name));
            }
        }
    }
    if (!fat_storage() && loaded_ && ((main_programs_ && catalog_valid_) || !main_files_.empty())) {
        auto* root = new QTreeWidgetItem(tree_);
        root->setText(0, ui("Main memory"));
        root->setData(0, path_role, QStringLiteral("@ram"));
        root->setIcon(0, main_memory_icon());
        root->setToolTip(0, main_programs_
                                ? ui("Import G1M or G2M archives")
                                : ui("Read-only snapshot of main memory. Refresh to update."));
        // Group names are the calculator's own data categories. A native
        // program can have the same name as a system record.
        QMap<QString, QTreeWidgetItem*> groups;
        const auto group = [&](const QString& name) {
            auto*& item = groups[name];
            if (!item) {
                item = new QTreeWidgetItem(root, {name});
                item->setData(0, path_role, QStringLiteral("@ram/") + name);
                item->setIcon(0, style()->standardIcon(QStyle::SP_DirIcon));
            }
            return item;
        };
        group(QStringLiteral("PROGRAM"));
        group(QStringLiteral("SYSTEM"));
        for (std::size_t i = 0; i < main_files_.size(); ++i) {
            const auto& file = main_files_[i];
            const auto name = QString::fromStdString(file.name);
            QString category;
            if ((file.name.ends_with(".g1m") || file.name.ends_with(".g2m")) &&
                file.data.size() >= 76) {
                const auto* header = reinterpret_cast<const char*>(file.data.data());
                category = QString::fromLatin1(header + 32, 16).section(QChar::Null, 0, 0);
            } else if (name.startsWith(QStringLiteral("MAT_")))
                category = QStringLiteral("MATRIX");
            else if (name.mid(1, 4) == QStringLiteral("LIST"))
                category = QStringLiteral("LIST FILE");
            else if (name.startsWith(QStringLiteral("STR")))
                category = QStringLiteral("STRING");
            else
                category = QStringLiteral("MAIN");
            auto* parent = group(category);
            auto* item = new QTreeWidgetItem(parent);
            item->setText(0, name);
            item->setToolTip(0, editable_g1m_file(file) || editable_main_record(file)
                                    ? name
                                    : ui("This record is managed by the calculator. You can export "
                                         "it or copy it to storage."));
            item->setIcon(0, style()->standardIcon(QStyle::SP_FileIcon));
            item->setText(1, display_size(file.data.size(), size_style_));
            item->setData(0, path_role,
                          parent->data(0, path_role).toString() + QLatin1Char('/') + name);
            item->setData(0, main_index_role, qulonglong(i));
        }
        root->sortChildren(0, Qt::AscendingOrder);
    }
    refresh_media();
    render_sd_entries();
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

QString StoragePanel::inspection_errors() const {
    QStringList errors;
    if (!internal_error_.empty())
        errors.append(ui("Storage memory") + QStringLiteral(": ") +
                      localized_error(internal_error_.c_str()));
    if (!sd_error_.empty())
        errors.append(ui("SD card") + QStringLiteral(": ") + localized_error(sd_error_.c_str()));
    return errors.join(QLatin1Char('\n'));
}

void StoragePanel::check_main_memory(const RuntimeObservation& state) {
    // The flash/SD revision does not cover in-place changes to RAM objects.
    // Probe only an idle, visible calculator. Never initiate a USB transfer
    // or invoke guest setup routines just to detect a change.
    if (!isVisible() || !available_ || !loaded_ || busy() ||
        ((!main_programs_ || !catalog_valid_) && main_files_.empty()) || catalog_stale_ ||
        drop_status_ || state.examination_mode || property("script-active").toBool()) {
        main_probe_.reset();
        return;
    }
    if (main_probe_) {
        if (main_probe_->wait_for(std::chrono::seconds(0)) != std::future_status::ready)
            return;
        auto task = std::move(*main_probe_);
        main_probe_.reset();
        try {
            auto files = task.get();
            if (!std::ranges::equal(main_files_, files, [](const auto& a, const auto& b) {
                    return a.name == b.name && a.data == b.data;
                })) {
                // The probe already captured the new RAM bytes on the emulation thread.
                // Never mount the USB disk or pause the session for an in-place PRGM edit.
                const bool same_rows =
                    std::ranges::equal(main_files_, files, [](const auto& a, const auto& b) {
                        return a.name == b.name;
                    });
                if (auto_refresh_->isChecked() && !refresh_pending_ && catalog_valid_ &&
                    catalog_revision_ == state.storage_revision && (!fat_storage() || same_rows)) {
                    main_files_ = std::move(files);
                    if (!same_rows)
                        populate();
                    else {
                        for (QTreeWidgetItemIterator it(tree_); *it; ++it) {
                            bool ok = false;
                            const auto index = (*it)->data(0, main_index_role).toULongLong(&ok);
                            if (ok && index < main_files_.size())
                                (*it)->setText(
                                    1, display_size(main_files_[index].data.size(), size_style_));
                        }
                    }
                    return;
                }
                catalog_stale_ = true;
                refresh_pending_ = true;
                update_refresh_indicator();
            }
        } catch (const Fault&) {
            // A media transition during the probe is handled by its revision.
        }
        return;
    }
    if (!state.storage_io_idle || state.deep_standby || !state.lcd_enabled ||
        (main_checked_.isValid() && main_checked_.elapsed() < 650))
        return;
    main_checked_.start();
    main_probe_.emplace(
        runtime_.submit([](Session& session) { return session.current_main_records(); }));
}

void StoragePanel::poll() {
    using namespace std::chrono_literals;
    const bool was_busy = busy();
    if (edit_task_ && edit_stage_ && cancel_flag_ && !cancel_flag_->load()) {
        switch (edit_stage_->load()) {
        case StorageEditStage::preparing:
            set_status(ui("Preparing storage operation…"));
            break;
        case StorageEditStage::editing:
            set_status(ui("Updating storage…"));
            break;
        case StorageEditStage::verifying:
            set_status(ui("Verifying storage…"));
            break;
        }
        update_sd_progress(status_->text(), 0, 0);
    }
    if (sd_edit_task_ && sd_edit_progress_ && cancel_flag_ && !cancel_flag_->load()) {
        const auto n = sd_edit_progress_->load();
        const auto maximum = sd_edit_sources_ + sd_edit_count_ + 1;
        // Reading host files and staging their writes are two parts of one
        // import. Count a file once, when the write has been staged.
        const auto complete = n > sd_edit_sources_ ? n - sd_edit_sources_ : 0;
        const auto message =
            complete >= sd_edit_count_
                ? (sd_edit_sources_ ? ui("Verifying imported files…") : ui("Verifying storage…"))
            : sd_edit_sources_
                ? ui("Importing %1 / %2").arg(qulonglong(complete)).arg(qulonglong(sd_edit_count_))
                : ui("Staging operation %1 of %2…")
                      .arg(qulonglong(complete + 1))
                      .arg(qulonglong(sd_edit_count_));
        set_status(message);
        update_sd_progress(message, int(n), int(maximum));
    }
    if (sd_export_task_ && sd_export_progress_ && cancel_flag_ && !cancel_flag_->load()) {
        const auto bytes = sd_export_progress_->load();
        const auto message =
            ui("Exporting %1 / %2")
                .arg(display_size(bytes, size_style_), display_size(sd_export_size_, size_style_));
        set_status(message);
        update_sd_progress(
            message,
            sd_export_size_ ? int(std::min(bytes, sd_export_size_) * 1000 / sd_export_size_) : 0,
            sd_export_size_ ? 1000 : 0);
    }
    try {
        bool copied = false;
        if (copy_task_ && copy_task_->wait_for(0ms) == std::future_status::ready) {
            catalog_.emplace(std::move(*copy_task_));
            copy_task_.reset();
            close_sd_progress();
            cancel_flag_.reset();
            copied = true;
        }
        if (sd_edit_task_ && sd_edit_task_->wait_for(0ms) == std::future_status::ready) {
            auto task = std::move(*sd_edit_task_);
            sd_edit_task_.reset();
            close_sd_progress();
            cancel_flag_.reset();

            auto result = task.get();
            sd_entries_ = std::move(result.sd);
            sd_usage_ = result.sd_usage;
            sd_error_ = std::move(result.sd_error);
            catalog_revision_ = runtime_.observation().storage_revision;
            refresh_pending_ = false;
            populate();
            on_mutated_();
            set_status(sd_error_.empty() ? ui("Storage updated.")
                                         : localized_error(sd_error_.c_str()));
        }
        if (sd_export_task_ && sd_export_task_->wait_for(0ms) == std::future_status::ready) {
            auto task = std::move(*sd_export_task_);
            sd_export_task_.reset();
            close_sd_progress();
            sd_export_progress_.reset();
            cancel_flag_.reset();

            const auto [amount, path] = task.get();
            set_status(path.isEmpty() ? ui("Exported %1 bytes").arg(qulonglong(amount))
                                      : ui("Exported %1 files to %2")
                                            .arg(qulonglong(amount))
                                            .arg(QDir::toNativeSeparators(path)));
        }
        if (catalog_ && catalog_->wait_for(0ms) == std::future_status::ready) {
            auto task = std::move(*catalog_);
            catalog_.reset();
            auto inspection = task.get();
            catalog_valid_ = inspection.internal.has_value();
            entries_.clear();
            if (inspection.internal) {
                entries_ = std::move(inspection.internal->entries);
                capacity_ = inspection.internal->free_bytes;
                internal_capacity_ = inspection.internal->capacity_bytes;
                obsolete_ = inspection.internal->obsolete_bytes;
            }
            if (inspection.internal || inspection.sd_usage || !inspection.main_files.empty()) {
                catalog_stale_ = false;
                update_refresh_indicator();
            }
            main_files_ = std::move(inspection.main_files);
            sd_entries_ = std::move(inspection.sd);
            sd_usage_ = inspection.sd_usage;
            sd_error_ = std::move(inspection.sd_error);
            populate();
            internal_error_ = std::move(inspection.internal_error);
            const auto errors = inspection_errors();
            if (copied) {
                catalog_revision_ = runtime_.observation().storage_revision;
                refresh_pending_ = false;
                on_mutated_();
            }
            set_status(errors.isEmpty() && copied ? ui("Storage updated.") : errors);
            update_capacity();
        }
        if (edit_task_ && edit_task_->wait_for(0ms) == std::future_status::ready) {
            auto task = std::move(*edit_task_);
            edit_task_.reset();
            close_sd_progress();
            cancel_flag_.reset();
            edit_stage_.reset();

            auto catalog = task.get();
            entries_ = std::move(catalog.entries);
            capacity_ = catalog.free_bytes;
            internal_capacity_ = catalog.capacity_bytes;
            obsolete_ = catalog.obsolete_bytes;
            catalog_revision_ = runtime_.observation().storage_revision;
            refresh_pending_ = false;
            catalog_valid_ = true;
            catalog_stale_ = false;
            update_refresh_indicator();
            populate();
            on_mutated_();
            set_status({});
            update_capacity();
        }
        if (export_task_ && export_task_->wait_for(0ms) == std::future_status::ready) {
            auto task = std::move(*export_task_);
            export_task_.reset();
            const auto files = task.get();
            if (files.size() == 1) {
                write_export(output_, files.front().data);
                set_status(ui("Exported %1 bytes").arg(qulonglong(files.front().data.size())));
            } else {
                // The new directory is exclusively ours and automatically removed on failure.
                QTemporaryDir folder(QDir(output_).filePath(QStringLiteral("Emu98-export-XXXXXX")));
                if (!folder.isValid())
                    throw Fault(ui("Could not create export folder").toStdString());
                const QDir destination(folder.path());
                for (const auto& file : files) {
                    const auto relative = QString::fromStdString(file.name);
                    const auto slash = relative.lastIndexOf(QLatin1Char('/'));
                    if (slash >= 0 && !destination.mkpath(relative.left(slash)))
                        throw Fault(ui("Could not create export folder").toStdString());
                    write_new_file(destination.filePath(relative), file.data);
                }
                folder.setAutoRemove(false);
                set_status(ui("Exported %1 files to %2")
                               .arg(qulonglong(files.size()))
                               .arg(QDir::toNativeSeparators(folder.path())));
            }
        }
    } catch (const std::exception& e) {
        if (!catalog_valid_) {
            capacity_panel_->hide();
            entries_.clear();
            populate();
        }
        set_status(localized_error(e.what()));
    }
    const bool is_busy = busy();
    if (was_busy && !is_busy) {
        on_busy_(false, {});
        // The busy barrier restores the normal run-state indicator. Publish
        // the final outcome afterwards, even if it arrived in the same tick.
        if (on_status && status_->isHidden() && isVisible())
            on_status(status_->text());
    }
    const auto observed = runtime_.observation();
    const std::array<u64, 4> media{observed.storage_revision, observed.sd_capacity,
                                   u64(observed.sd_present) | (u64(observed.sd_writable) << 1) |
                                       (u64(observed.sd_busy) << 2),
                                   u64(observed.loaded) | (u64(observed.examination_mode) << 1)};
    const bool media_changed = controls_media_ != media;
    if (media_changed && observed.storage_revision != catalog_revision_) {
        refresh_pending_ = true;
        if (catalog_valid_ || sd_usage_ || !main_files_.empty() || !sd_entries_.empty()) {
            catalog_stale_ = true;
            update_refresh_indicator();
        }
        obsolete_.reset();
    }
    check_main_memory(observed);
    // The timer polls futures and the media revision, not the entire tree.
    // Selection, catalog and availability changes already update the controls.
    if (was_busy != is_busy || media_changed) {
        controls_media_ = media;
        update_controls();
    }
    // Refresh once after a detected media or RAM change. Never rebuild a
    // catalog or run the emulated OS merely because a timer has fired.
    if (!observed.examination_mode && !was_busy && !busy() && available_ && loaded_ &&
        isVisible() && auto_refresh_->isChecked() && refresh_pending_ && observed.storage_io_idle &&
        !observed.deep_standby && observed.lcd_enabled && observed.fault.empty() &&
        !property("script-active").toBool() && !drop_status_)
        reload(true);
}
} // namespace emu98::desktop
