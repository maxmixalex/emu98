#include "validated_input.hpp"
#include "desktop_shell.hpp"
#include <QTreeWidget>
#include "workbench.hpp"
#include "debug_workspace.hpp"
#include "faceplate.hpp"
#include "localization.hpp"
#include "skin.hpp"
#include "resource_library.hpp"
#include "resource_profiles.hpp"
#include "layout_recipe.hpp"
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QImageReader>
#include <QUuid>

#include <QBuffer>
#include <QCryptographicHash>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QDockWidget>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QGridLayout>
#include <QScreen>
#include <QScopeGuard>
#include <QWindow>
#include <QSignalBlocker>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QMap>
#include <QStatusBar>
#include <QStyle>
#include <QStylePainter>
#include <QStyledItemDelegate>
#include <QIconEngine>
#include <QToolBar>
#include <QApplication>
#include <QLayout>
#include <QFrame>
#include <QTreeWidget>
#include <QPlainTextEdit>
#include <QComboBox>
#include <QSpinBox>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>
#include <QVBoxLayout>
#include <QHeaderView>
#include <QTabBar>
#include <QResizeEvent>
#include <QMouseEvent>
#include <QSizePolicy>

#include <algorithm>
#include <array>

namespace emu98::desktop {
const char* dock_description(const QString& name) {
    if (name == QStringLiteral("lcd-dock"))
        return "Display the calculator LCD separately.";
    if (name == QStringLiteral("keypad-dock"))
        return "Operate the calculator keyboard separately.";
    if (name == QStringLiteral("storage-dock"))
        return "Browse and manage internal storage and SD files.";
    if (name == QStringLiteral("registers-dock"))
        return "Inspect and edit CPU registers.";
    if (name == QStringLiteral("memory-dock"))
        return "Inspect RAM and ROM at a selected address.";
    if (name == QStringLiteral("log-dock"))
        return "Review session messages and errors.";
    if (name == QStringLiteral("disassembly-dock"))
        return "Inspect instructions and the current program counter.";
    if (name == QStringLiteral("breakpoints-dock"))
        return "Manage instruction and conditional breakpoints.";
    if (name == QStringLiteral("watchpoints-dock"))
        return "Stop when monitored memory is accessed.";
    if (name == QStringLiteral("debug-control-dock"))
        return "Control execution and inspect current CPU state.";
    if (name == QStringLiteral("debug-timers-dock"))
        return "Inspect hardware timers and RTC.";
    if (name == QStringLiteral("debug-ports-dock"))
        return "Monitor peripheral ports and register accesses.";
    if (name == QStringLiteral("debug-freezes-dock"))
        return "Maintain selected memory values while running.";
    if (name == QStringLiteral("debug-variables-dock"))
        return "Inspect BASIC variables, lists and matrices.";
    if (name == QStringLiteral("debug-python-dock"))
        return "Inspect and step through Python scripts.";
    if (name == QStringLiteral("debug-python-values-dock"))
        return "Inspect Python variables and call frames.";
    if (name == QStringLiteral("debug-basic-dock"))
        return "Inspect and step through BASIC programs.";
    if (name == QStringLiteral("debug-symbols-dock"))
        return "Monitor named symbols and expressions.";
    if (name == QStringLiteral("debug-stack-dock"))
        return "Inspect the stack and return addresses.";
    if (name == QStringLiteral("debug-trace-dock"))
        return "Review recorded instructions and execution events.";
    if (name == QStringLiteral("debug-hardware-dock"))
        return "Inspect hardware and interrupt state.";
    if (name == QStringLiteral("script-dock"))
        return "Run, pause or stop a Lua script.";
    if (name == QStringLiteral("gif-dock"))
        return "Record the LCD as a GIF.";
    if (name.startsWith(QStringLiteral("debug-extra-memory-")))
        return "Inspect or visualize an additional memory range.";
    return "Calculator screen and keypad.";
}
namespace {
// Rebuild the dock tree as one layout transaction. Hidden/floating docks and
// groups that will become tabs can briefly have a combined minimum size larger
// than the screen. Activating that intermediate layout may resize QWidget past
// its maximized QWindow (and even obscure the taskbar on a native desktop).
class DockLayoutTransaction {
  public:
    explicit DockLayoutTransaction(QLayout& layout)
        : layout_(layout), was_enabled_(layout.isEnabled()) {
        layout_.setEnabled(false);
    }
    DockLayoutTransaction(const DockLayoutTransaction&) = delete;
    DockLayoutTransaction& operator=(const DockLayoutTransaction&) = delete;
    ~DockLayoutTransaction() {
        finish();
    }
    void finish() {
        if (finished_)
            return;
        finished_ = true;
        layout_.setEnabled(was_enabled_);
        if (was_enabled_) {
            layout_.invalidate();
            layout_.activate();
        }
    }

  private:
    QLayout& layout_;
    bool was_enabled_;
    bool finished_ = false;
};

constexpr qint64 skin_limit = 8 * 1024 * 1024;
void heading(QListWidget& list, const QString& text) {
    auto* item = new QListWidgetItem(text, &list);
    item->setFlags(Qt::NoItemFlags);
    auto font = item->font();
    font.setBold(true);
    item->setFont(font);
}
QListWidgetItem* entry(QListWidget& list, const QString& text, const QString& id) {
    auto* item = new QListWidgetItem(text, &list);
    item->setData(Qt::UserRole, id);
    return item;
}
QString selected_id(const QListWidget& list) {
    return list.currentItem() ? list.currentItem()->data(Qt::UserRole).toString() : QString{};
}
QString action_label(QString value) {
    return value.replace(QStringLiteral("&"), QStringLiteral("&&"));
}
// Render the same housing and keys that the desktop uses, without a live
// Machine, timers or input bindings. The source bitmap is the current LCD.
QPixmap skin_preview(const SkinDefinition& skin, const std::array<u8, 1024>& frame,
                     LcdPalette colors, bool keypad_only = false, QSize maximum = QSize(320, 490),
                     int contrast = 0) {
    if (colors.id == QStringLiteral("skin")) {
        colors.foreground = QColor(skin.lcd_on);
        colors.background = QColor(skin.lcd_off);
    }
    QImage lcd(128, 64, QImage::Format_RGB32);
    for (int y = 0; y < 64; ++y)
        for (int x = 0; x < 128; ++x)
            lcd.setPixel(x, y,
                         (frame[std::size_t(y * 16 + x / 8)] & (128u >> (x % 8)))
                             ? colors.foreground.rgb()
                             : (colors.backlit ? colors.backlight : colors.background).rgb());
    if (skin.physical) {
        Faceplate face(skin);
        auto* display = preview_lcd(skin, frame, colors, contrast, &face);
        face.attach_lcd(display);
        face.set_keypad_only(keypad_only);
        display->setVisible(!keypad_only);
        face.resize(face.sizeHint());
        return face.grab().scaled(maximum, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }
    QWidget face;
    face.setObjectName(QStringLiteral("calculator-body"));
    face.setStyleSheet(skin.stylesheet);
    auto* body = new QVBoxLayout(&face);
    auto* display = new QLabel(&face);
    display->setPixmap(pixels::preview(lcd, QSize(256, 128), display->devicePixelRatioF()));
    body->addWidget(display, 0, Qt::AlignHCenter);
    for (const auto& group : skin.groups) {
        auto* grid = new QGridLayout;
        body->addLayout(grid);
        for (const auto& key : group.keys) {
            auto* key_button = new QPushButton(action_label(key.label), &face);
            key_button->setProperty("keyRole", key.role);
            grid->addWidget(key_button, key.row, key.column);
        }
    }
    face.resize(360, 540);
    return face.grab().scaled(maximum, Qt::KeepAspectRatio, Qt::SmoothTransformation);
}
// A skin can contain a full SVG faceplate. Render only the entries that are
// actually painted, keeping one small raster per visible skin for this dialog.
class SkinIcon final : public QIconEngine {
    QString path_;
    QPixmap image_;

  public:
    explicit SkinIcon(QString path) : path_(std::move(path)) {}
    QIconEngine* clone() const override {
        return new SkinIcon(path_);
    }
    void paint(QPainter* painter, const QRect& rect, QIcon::Mode, QIcon::State) override {
        if (image_.isNull()) {
            try {
                LcdPalette palette;
                palette.id = QStringLiteral("skin");
                image_ = skin_preview(load_skin(path_), {}, palette, false, QSize(112, 160));
            } catch (const std::exception&) {
                image_ = QApplication::style()->standardPixmap(QStyle::SP_MessageBoxWarning);
            }
        }
        const auto size = image_.size().scaled(rect.size(), Qt::KeepAspectRatio);
        painter->save();
        painter->setRenderHint(QPainter::SmoothPixmapTransform);
        painter->drawPixmap(QStyle::alignedRect(Qt::LeftToRight, Qt::AlignCenter, size, rect),
                            image_);
        painter->restore();
    }
};

class SkinRow final : public QStyledItemDelegate {
  public:
    using QStyledItemDelegate::QStyledItemDelegate;
    QSize sizeHint(const QStyleOptionViewItem& opt, const QModelIndex& index) const override {
        auto size = QStyledItemDelegate::sizeHint(opt, index);
        size.setHeight(2 * opt.fontMetrics.height() + 10);
        return size;
    }
    void paint(QPainter* painter, const QStyleOptionViewItem& opt,
               const QModelIndex& index) const override {
        const bool selected = opt.state.testFlag(QStyle::State_Selected);
        if (selected)
            painter->fillRect(opt.rect, opt.palette.highlight());
        const auto area = opt.rect.adjusted(4, 1, -4, -1);
        const int line = opt.fontMetrics.height();
        const auto icon = qvariant_cast<QIcon>(index.data(Qt::DecorationRole));
        icon.paint(painter, QRect(area.x(), area.y(), 2 * line, area.height()));
        auto label = area.adjusted(2 * line + 6, 0, 0, 0);
        label.setTop(area.center().y() - line + 1);
        label.setHeight(line);
        painter->save();
        auto font = opt.font;
        painter->setFont(font);
        // Automatic selection disables the arrow, but the matched model
        // and its series are still information the user needs to read.
        const auto text = selected ? opt.palette.highlightedText().color()
                                   : opt.palette.color(QPalette::Active, QPalette::Text);
        painter->setPen(text);
        painter->drawText(
            label, Qt::AlignVCenter,
            opt.fontMetrics.elidedText(index.data().toString(), Qt::ElideRight, label.width()));
        font.setItalic(true);
        painter->setFont(font);
        if (!selected)
            painter->setPen(opt.palette.base().color().lightness() > 128 ? QColor(85, 85, 85)
                                                                         : QColor(195, 195, 195));
        painter->drawText(label.translated(0, line), Qt::AlignVCenter,
                          painter->fontMetrics().elidedText(index.data(Qt::UserRole + 1).toString(),
                                                            Qt::ElideRight, label.width()));
        painter->restore();
    }
};

// Qt versions before 6.9 draw only the popup via the delegate. Reuse that
// delegate for the closed button while preserving the platform frame and arrow.
class SkinPicker final : public QComboBox {
  public:
    explicit SkinPicker(QWidget* parent) : QComboBox(parent) {
        setItemDelegate(new SkinRow(this));
        setIconSize(QSize(2 * fontMetrics().height(), 2 * fontMetrics().height()));
        setMaxVisibleItems(9);
    }
    QSize sizeHint() const override {
        return QComboBox::sizeHint().expandedTo(QSize(0, 2 * fontMetrics().height() + 12));
    }
    void paintEvent(QPaintEvent*) override {
        QStylePainter painter(this);
        QStyleOptionComboBox option;
        initStyleOption(&option);
        painter.drawComplexControl(QStyle::CC_ComboBox, option);
        QStyleOptionViewItem field;
        field.initFrom(this);
        field.font = font();
        field.rect = style()->subControlRect(QStyle::CC_ComboBox, &option,
                                             QStyle::SC_ComboBoxEditField, this);
        if (currentIndex() >= 0)
            itemDelegate()->paint(&painter, field, model()->index(currentIndex(), modelColumn()));
    }
};

QString save_skin_resource(const QByteArray& bytes) {
    (void)parse_skin(bytes);
    const auto id =
        QString::fromLatin1(QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex());
    const auto reference = QStringLiteral("data:user/skins/") + id + QStringLiteral(".e98skin");
    write_resource(reference, bytes);
    return reference;
}
QString user_skin_name(const QString& path) {
    auto filename = QFileInfo(resource_path(path)).completeBaseName();
    if (filename.size() == 64 && std::all_of(filename.begin(), filename.end(), [](QChar c) {
            return QStringLiteral("0123456789abcdef").contains(c);
        }))
        return load_skin(path).name;
    return filename;
}
QStringList skin_library() {
    QSettings settings;
    const auto key = QStringLiteral("skins/library");
    auto previous = settings.value(key).toStringList();
    for (const auto& setting : settings.allKeys()) {
        if (setting == QStringLiteral("window/skin") ||
            setting.startsWith(QStringLiteral("skins/rom/"))) {
            const auto path = settings.value(setting).toString();
            if (!path.isEmpty() && !path.startsWith(QStringLiteral(":")) &&
                !path.startsWith(QStringLiteral("builtin:")) &&
                !path.startsWith(QStringLiteral("data:")) && !previous.contains(path))
                previous.append(path);
        }
    }
    QStringList failed;
    for (const auto& path : previous) {
        try {
            const auto reference = save_skin_resource(read_resource(path, skin_limit));
            // All saved per-ROM selections migrate to a relocatable resource ID.
            for (const auto& setting : settings.allKeys()) {
                if ((setting == QStringLiteral("window/skin") ||
                     setting.startsWith(QStringLiteral("skins/rom/"))) &&
                    settings.value(setting).toString() == path)
                    settings.setValue(setting, reference);
            }
        } catch (const std::exception&) {
            failed.append(path);
        }
    }
    if (failed.isEmpty())
        settings.remove(key);
    else
        settings.setValue(key, failed);
    auto result = resource_files(QStringLiteral("skins"));
    // Keep unreadable legacy entries visible so their owners can recover them.
    result.append(failed);
    result.removeDuplicates();

    return result;
}
QString import_skin_resource(const QString& path) {
    (void)parse_skin(read_resource(path, skin_limit));
    return import_resource_file(path, QStringLiteral("skins"));
}
struct LayoutEntry {
    QString name;
    QByteArray state, geometry, preview;
    bool split = false;
    QVariantList extra_views;
    QString resource{};
    QJsonArray recipes{};
};
bool valid_layout(const LayoutEntry& item) {
    if (item.name.trimmed().isEmpty() || item.name.size() > 64)
        return false;
    if (!item.recipes.isEmpty()) {
        try {
            (void)parse_layout_recipe(item.recipes);
            return true;
        } catch (const Fault&) {
            return false;
        }
    }
    if (item.state.isEmpty() || item.state.size() > 256 * 1024 || item.geometry.isEmpty() ||
        item.geometry.size() > 4096 || item.preview.size() > 512 * 1024 ||
        item.extra_views.size() > 12)
        return false;
    if (!item.preview.isEmpty()) {
        QBuffer buffer;
        buffer.setData(item.preview);
        buffer.open(QIODevice::ReadOnly);
        QImageReader reader(&buffer, "png");
        const auto size = reader.size();
        if (!size.isValid() || size.width() > 480 || size.height() > 310)
            return false;
    }
    return true;
}
QByteArray layout_bytes(const LayoutEntry& item) {
    if (!item.recipes.isEmpty())
        return QJsonDocument(QJsonObject{{QStringLiteral("format"), QStringLiteral("e98layout")},
                                         {QStringLiteral("version"), 2},
                                         {QStringLiteral("name"), item.name},
                                         {QStringLiteral("variants"), item.recipes}})
            .toJson(QJsonDocument::Indented);
    return QJsonDocument(
               QJsonObject{
                   {QStringLiteral("format"), QStringLiteral("e98layout")},
                   {QStringLiteral("version"), 1},
                   {QStringLiteral("name"), item.name},
                   {QStringLiteral("state"), QString::fromLatin1(item.state.toBase64())},
                   {QStringLiteral("geometry"), QString::fromLatin1(item.geometry.toBase64())},
                   {QStringLiteral("preview"), QString::fromLatin1(item.preview.toBase64())},
                   {QStringLiteral("split"), item.split},
                   {QStringLiteral("extra_views"), QJsonArray::fromVariantList(item.extra_views)}})
        .toJson(QJsonDocument::Indented);
}
LayoutEntry read_layout(const QString& path) {
    const auto bytes = read_resource(path, 1024 * 1024);
    QJsonParseError error;
    const auto object = QJsonDocument::fromJson(bytes, &error).object();
    if (error.error != QJsonParseError::NoError ||
        object.value(QStringLiteral("format")).toString() != QStringLiteral("e98layout"))
        throw Fault("Invalid layout file");
    if (object.value(QStringLiteral("version")).toInt() == 2) {
        LayoutEntry item;
        item.name = object.value(QStringLiteral("name")).toString();
        item.resource = path;
        item.recipes = object.value(QStringLiteral("variants")).toArray();
        if (item.recipes.isEmpty() || !valid_layout(item))
            throw Fault("Invalid layout recipe");
        return item;
    }
    if (object.value(QStringLiteral("version")).toInt() != 1 ||
        !object.value(QStringLiteral("extra_views")).isArray())
        throw Fault("Unsupported layout file");
    const auto decode = [&](const char* field) {
        const auto value = object.value(QString::fromLatin1(field));
        if (!value.isString())
            throw Fault("Invalid layout encoding");
        const auto result = QByteArray::fromBase64Encoding(value.toString().toLatin1(),
                                                           QByteArray::AbortOnBase64DecodingErrors);
        if (!result)
            throw Fault("Invalid layout encoding");
        return result.decoded;
    };
    LayoutEntry item{object.value(QStringLiteral("name")).toString(),
                     decode("state"),
                     decode("geometry"),
                     decode("preview"),
                     object.value(QStringLiteral("split")).toBool(),
                     object.value(QStringLiteral("extra_views")).toArray().toVariantList(),
                     path};
    if (!valid_layout(item))
        throw Fault("Invalid layout file contents");
    return item;
}
LayoutEntry import_layout_resource(const QString& path, const std::vector<LayoutEntry>& library) {
    auto item = read_layout(path);
    if (std::any_of(library.begin(), library.end(), [&](const auto& other) {
            return other.name.compare(item.name, Qt::CaseInsensitive) == 0;
        }))
        throw Fault("Layout library is full or a layout with this name already exists");
    item.resource = import_resource_file(path, QStringLiteral("layouts"));
    return item;
}
QString new_layout_reference() {
    return QStringLiteral("data:user/layouts/") +
           QUuid::createUuid().toString(QUuid::WithoutBraces) + QStringLiteral(".e98layout");
}
std::vector<LayoutEntry> layouts() {
    QSettings settings;
    std::vector<LayoutEntry> result;
    const auto append = [&](LayoutEntry item) {
        if (!valid_layout(item) ||
            std::any_of(result.begin(), result.end(), [&](const auto& existing) {
                return existing.name.compare(item.name, Qt::CaseInsensitive) == 0;
            }))
            return false;
        result.push_back(std::move(item));
        return true;
    };
    for (const auto& path : resource_files(QStringLiteral("layouts"))) {
        try {
            (void)append(read_layout(path));
        } catch (const std::exception&) {
        }
    }
    const auto key = QStringLiteral("layouts/library");
    const int count = std::clamp(settings.beginReadArray(key), 0, 32);
    bool complete = true;
    for (int i = 0; i < count; ++i) {
        settings.setArrayIndex(i);
        LayoutEntry item{settings.value(QStringLiteral("name")).toString(),
                         settings.value(QStringLiteral("state")).toByteArray(),
                         settings.value(QStringLiteral("geometry")).toByteArray(),
                         settings.value(QStringLiteral("preview")).toByteArray(),
                         settings.value(QStringLiteral("split")).toBool(),
                         settings.value(QStringLiteral("extra-views")).toList(),
                         new_layout_reference()};
        if (std::any_of(result.begin(), result.end(), [&](const auto& existing) {
                return existing.name == item.name && existing.state == item.state &&
                       existing.geometry == item.geometry &&
                       existing.extra_views == item.extra_views;
            }))
            continue;
        if (append(item))
            write_resource(item.resource, layout_bytes(item));
        else
            complete = false;
    }
    settings.endArray();
    if (complete)
        settings.remove(key);
    return result;
}
std::vector<LayoutEntry> builtin_layouts() {
    std::vector<LayoutEntry> result;
    for (const auto& path : resource_files(QStringLiteral("layouts"), true)) {
        try {
            result.push_back(read_layout(path));
        } catch (const std::exception&) {
        }
    }
    const auto developer = std::find_if(result.begin(), result.end(), [](const auto& item) {
        return item.resource.endsWith(QStringLiteral("04-developer.e98layout"));
    });
    if (developer != result.end() && developer != result.begin())
        std::rotate(result.begin() + 1, developer, developer + 1);
    return result;
}
// A preview retains its native-resolution capture and scales from that source
// rather than repeatedly resampling a fixed thumbnail.
class ComponentHoverTree final : public QTreeWidget {
  public:
    explicit ComponentHoverTree(QWidget* parent) : QTreeWidget(parent) {
        setMouseTracking(true);
        viewport()->setMouseTracking(true);
    }
    std::function<void(QTreeWidgetItem*)> hovered;

  protected:
    bool viewportEvent(QEvent* event) override {
        if (hovered) {
            if (event->type() == QEvent::MouseMove) {
                auto* mouse = static_cast<QMouseEvent*>(event);
                hovered(itemAt(mouse->position().toPoint()));
            } else if (event->type() == QEvent::Leave) {
                hovered(nullptr);
            }
        }
        return QTreeWidget::viewportEvent(event);
    }
};

class PreviewImage final : public QLabel {
  public:
    explicit PreviewImage(QWidget* parent = nullptr) : QLabel(parent) {
        setAlignment(Qt::AlignCenter);
        setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
    }
    QSize sizeHint() const override {
        return QSize(360, 220);
    }
    QSize minimumSizeHint() const override {
        return QSize(0, 0);
    }
    void set_source(const QPixmap& source, bool native_scale = false) {
        native_scale_ = native_scale;
        setAlignment(native_scale ? Qt::AlignLeft | Qt::AlignTop : Qt::AlignCenter);
        source_ = source;
        highlight_ = {};
        setProperty("highlightRect", highlight_);
        rescale();
    }
    void set_highlight(const QRect& area) {
        highlight_ = area;
        setProperty("highlightRect", area);
        update();
    }

  protected:
    void paintEvent(QPaintEvent* event) override {
        QLabel::paintEvent(event);
        if (!highlight_.isValid() || source_.isNull() || pixmap().isNull())
            return;
        const QSizeF shown = pixmap().deviceIndependentSize();
        const QSizeF original = source_.deviceIndependentSize();
        const auto content = contentsRect();
        const QPointF origin(content.x() + (content.width() - shown.width()) / 2,
                             content.y() + (content.height() - shown.height()) / 2);
        const double sx = shown.width() / original.width();
        const double sy = shown.height() / original.height();
        QRectF outline(origin.x() + highlight_.x() * sx, origin.y() + highlight_.y() * sy,
                       highlight_.width() * sx, highlight_.height() * sy);
        QPainter painter(this);
        painter.setClipRect(content);
        painter.setPen(QPen(QColor(220, 32, 32), 2, Qt::SolidLine));
        painter.setBrush(QColor(220, 32, 32, 65));
        painter.drawRect(outline.adjusted(1, 1, -1, -1));
    }
    void resizeEvent(QResizeEvent* event) override {
        QLabel::resizeEvent(event);
        rescale();
    }

  private:
    QPixmap source_;
    QRect highlight_;
    bool native_scale_ = false;
    void rescale() {
        if (source_.isNull() || contentsRect().isEmpty()) {
            clear();
            return;
        }
        // Real widget captures already use the correct logical font and control sizes.
        // Clip them to the dock viewport rather than enlarging a small capture.
        if (native_scale_) {
            setPixmap(source_);
            return;
        }
        auto image = source_.scaled(contentsRect().size() * devicePixelRatioF(),
                                    Qt::KeepAspectRatio, Qt::SmoothTransformation);
        image.setDevicePixelRatio(devicePixelRatioF());
        setPixmap(image);
    }
};
QString dock_position(Qt::DockWidgetArea area) {
    switch (area) {
    case Qt::LeftDockWidgetArea:
        return ui("Left");
    case Qt::RightDockWidgetArea:
        return ui("Right");
    case Qt::TopDockWidgetArea:
        return ui("Top");
    case Qt::BottomDockWidgetArea:
        return ui("Bottom");
    default:
        return ui("Floating");
    }
}
struct PreviewComponent {
    QString title, position, description;
    QRect highlight;
};
struct LayoutPreview {
    QPixmap image;
    QList<PreviewComponent> components;
};
// Reconstruct the actual native Qt layout using independent docks containing
// captures of the current workbench widgets. No live widgets are reparented
// and saved layouts do not serialize guest/debug data as screenshots.
LayoutPreview render_layout_preview(const LayoutEntry& item, const QMainWindow& window,
                                    const QPixmap& calculator, const QPixmap& keypad,
                                    QSize available) {
    QWidget preview_host(nullptr,
                         Qt::Tool | Qt::FramelessWindowHint | Qt::WindowDoesNotAcceptFocus);
    preview_host.setAttribute(Qt::WA_DontShowOnScreen);
    preview_host.setAttribute(Qt::WA_ShowWithoutActivating);
    QMainWindow preview(&preview_host, Qt::Widget);
    preview.setWindowFlags(Qt::Widget);
    preview.setAttribute(Qt::WA_DontShowOnScreen);
    preview.setAttribute(Qt::WA_ShowWithoutActivating);
    preview.setDockNestingEnabled(true);
    preview.setAnimated(false);
    preview.setPalette(window.palette());
    preview.setFont(window.font());
    for (const auto* action : window.menuBar()->actions())
        preview.menuBar()->addMenu(action->text());
    for (const auto* original :
         window.findChildren<QToolBar*>(QString{}, Qt::FindDirectChildrenOnly)) {
        if (original->isHidden())
            continue;
        auto* tools = preview.addToolBar(original->windowTitle());
        tools->setObjectName(original->objectName());
        tools->setIconSize(original->iconSize());
        for (const auto* action : original->actions()) {
            if (!action->isVisible())
                continue;
            if (action->isSeparator())
                tools->addSeparator();
            else
                tools->addAction(action->icon(), action->text())->setEnabled(action->isEnabled());
        }
    }
    preview.statusBar()->setMinimumHeight(window.statusBar()->sizeHint().height());
    for (auto* original :
         window.statusBar()->findChildren<QLabel*>(QString{}, Qt::FindDirectChildrenOnly)) {
        if (!original->isHidden())
            preview.statusBar()->addPermanentWidget(new QLabel(original->text(), &preview));
    }
    auto* center = new PreviewImage(&preview);
    center->setMinimumSize(100, 140);
    center->set_source(calculator);
    preview.setCentralWidget(center);
    QMap<QString, QDockWidget*> docks;
    const auto make_dock = [&](const QString& name, const QString& title = {}) {
        if (docks.contains(name))
            return docks.value(name);
        auto* original = window.findChild<QDockWidget*>(name);
        auto* dock = new QDockWidget(original          ? original->windowTitle()
                                     : title.isEmpty() ? name
                                                       : title,
                                     &preview);
        dock->setObjectName(name);
        dock->setAttribute(Qt::WA_DontShowOnScreen);
        if (name == QStringLiteral("memory-dock")) {
            // Render the same native controls at the target dock geometry.
            // A hidden/tabified live inspector can have a tiny viewport, so
            // its screenshot is not a useful source for this preview.
            const auto inspector = build_memory_inspector(dock);
            if (original) {
                if (auto* address =
                        original->findChild<QLineEdit*>(QStringLiteral("memory-address")))
                    inspector.address->setText(address->text());
                if (auto* count = original->findChild<QSpinBox*>(QStringLiteral("memory-count")))
                    inspector.count->setValue(count->value());
                if (auto* mode = original->findChild<QComboBox*>(QStringLiteral("watch-mode")))
                    inspector.watch_mode->setCurrentIndex(mode->currentIndex());
                if (auto* memory =
                        original->findChild<QPlainTextEdit*>(QStringLiteral("memory-view")))
                    inspector.memory->setPlainText(memory->toPlainText());
            }
        } else {
            auto* body = new PreviewImage(dock);
            body->setMinimumSize(100, 55);
            if (name == QStringLiteral("keypad-dock"))
                body->set_source(keypad);
            else if (original && original->widget())
                body->set_source(original->widget()->grab(), true);
            dock->setWidget(body);
        }
        docks.insert(name, dock);
        return dock;
    };
    QList<QDockWidget*> sides, edges;
    QList<int> widths, heights;
    QSize target = window.size();
    if (!item.recipes.isEmpty()) {
        const auto recipes = parse_layout_recipe(item.recipes);
        const auto& recipe = layout_variant(recipes, available);
        target = recipe.window;
        for (const auto& area : recipe.areas) {
            const bool side =
                area.side == Qt::LeftDockWidgetArea || area.side == Qt::RightDockWidgetArea;
            QList<QDockWidget*> anchors;
            QList<int> extents;
            for (const auto& group : area.groups) {
                auto* anchor = make_dock(group.docks.front());
                if (anchors.isEmpty())
                    preview.addDockWidget(area.side, anchor);
                else
                    preview.splitDockWidget(anchors.back(), anchor,
                                            side ? Qt::Vertical : Qt::Horizontal);
                anchors.append(anchor);
                extents.append(group.extent ? group.extent : 300);
            }
            for (std::size_t index = 0; index < area.groups.size(); ++index) {
                const auto& group = area.groups.at(index);
                for (qsizetype i = 1; i < group.docks.size(); ++i) {
                    auto* dock = make_dock(group.docks.at(i));
                    preview.tabifyDockWidget(anchors.at(qsizetype(index)), dock);
                }
                anchors.at(qsizetype(index))->raise();
            }
            if (anchors.size() > 1)
                preview.resizeDocks(anchors, extents, side ? Qt::Vertical : Qt::Horizontal);
            const int extent =
                area.reserve
                    ? std::clamp((side ? available.width() : available.height()) - area.reserve,
                                 360, 600)
                    : area.extent;
            if (side) {
                sides.append(anchors.front());
                widths.append(extent);
            } else {
                edges.append(anchors.front());
                heights.append(extent);
            }
        }
    } else {
        for (const auto* original :
             window.findChildren<QDockWidget*>(QString{}, Qt::FindDirectChildrenOnly)) {
            if (original->property("extraViewId").isValid())
                continue;
            auto* dock = make_dock(original->objectName());
            preview.addDockWidget(Qt::RightDockWidgetArea, dock);
            dock->hide();
        }
        for (const auto& view : item.extra_views) {
            const auto map = view.toMap();
            const auto id = map.value(QStringLiteral("id")).toUInt();
            const auto name = QStringLiteral("debug-extra-memory-%1").arg(id);
            auto* dock = make_dock(name, ui(map.value(QStringLiteral("visual")).toBool()
                                                ? "Memory visualizer"
                                                : "Memory view") +
                                             QStringLiteral(" %1").arg(id));
            if (!window.findChild<QDockWidget*>(name)) {
                auto* content = new QWidget(dock);
                auto* form = new QVBoxLayout(content);
                auto* address =
                    new QLineEdit(map.value(QStringLiteral("address")).toString(), content);
                address->setReadOnly(true);
                form->addWidget(address);
                form->addWidget(new QPlainTextEdit(content), 1);
                dock->setWidget(content);
            }
            preview.addDockWidget(Qt::RightDockWidgetArea, dock);
            dock->hide();
        }
        if (!preview.restoreState(item.state, 1))
            return {};
        center->setVisible(!item.split);
        QWidget geometry_probe;
        if (geometry_probe.restoreGeometry(item.geometry))
            target = geometry_probe.normalGeometry().size();
    }
    const auto size = target.expandedTo(QSize(400, 300))
                          .boundedTo(available.expandedTo(QSize(400, 300)))
                          .boundedTo(QSize(2560, 1600));
    preview.layout()->setSizeConstraint(QLayout::SetNoConstraint);
    preview_host.resize(size);
    preview.resize(size);
    preview_host.show();
    preview.show();
    preview.layout()->activate();
    if (!sides.empty())
        preview.resizeDocks(sides, widths, Qt::Horizontal);
    if (!edges.empty())
        preview.resizeDocks(edges, heights, Qt::Vertical);
    preview.layout()->activate();
    LayoutPreview result{preview.grab(), {}};
    const QRect bounds(QPoint{}, preview.size());
    if (!center->isHidden())
        result.components.append({ui("Calculator"), ui("Center"), ui(dock_description({})),
                                  center->geometry().intersected(bounds)});
    for (auto* dock : docks) {
        if (dock->isHidden())
            continue;
        const auto position =
            dock->isFloating() ? ui("Floating") : dock_position(preview.dockWidgetArea(dock));
        QRect highlight;
        if (!dock->isFloating()) {
            // Inactive dock tabs have geometry outside the workbench. Match
            // their actual native tab heading instead of highlighting the
            // currently visible sibling's content.
            highlight = dock->geometry().intersected(bounds);
            if (highlight.isEmpty()) {
                const auto tabs = preview.tabifiedDockWidgets(dock);
                for (auto* bar : preview.findChildren<QTabBar*>()) {
                    if (!bar->isVisible())
                        continue;
                    const auto has_group = std::any_of(tabs.cbegin(), tabs.cend(), [&](auto* tab) {
                        for (int i = 0; i < bar->count(); ++i)
                            if (bar->tabText(i) == tab->windowTitle())
                                return true;
                        return false;
                    });
                    if (!has_group)
                        continue;
                    for (int i = 0; i < bar->count(); ++i)
                        if (bar->tabText(i) == dock->windowTitle()) {
                            highlight = bar->tabRect(i)
                                            .translated(bar->mapTo(&preview, QPoint{}))
                                            .intersected(bounds);
                            break;
                        }
                    if (highlight.isValid())
                        break;
                }
            }
        }
        result.components.append(
            {dock->windowTitle(), position, ui(dock_description(dock->objectName())), highlight});
    }
    return result;
}
} // namespace

void migrate_workspace_resources() {
    (void)skin_library();
    (void)layouts();
}

void CalculatorWindow::import_dropped_resources(const QStringList& paths) {
    QStringList errors;
    for (const auto& path : paths) {
        try {
            const auto apply_now = [this](const QString& filename) {
                return QMessageBox::question(
                           this, ui("Import files"), ui("Apply imported %1 now?").arg(filename),
                           QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes;
            };
            const auto extension = QFileInfo(path).suffix().toLower();
            if (extension == QStringLiteral("e98skin")) {
                const auto stored = import_skin_resource(path);
                if (apply_now(QFileInfo(path).fileName()))
                    select_manual_skin(stored);
            } else if (extension == QStringLiteral("e98layout")) {
                const auto item = import_layout_resource(path, layouts());
                if (apply_now(item.name) &&
                    !(item.recipes.isEmpty() ? apply_saved_layout(item.state, item.geometry,
                                                                  item.split, item.extra_views)
                                             : apply_layout_recipe(item.recipes)))
                    throw Fault(ui("Could not restore layout").toStdString());
            } else if (extension == QStringLiteral("e98hotkey")) {
                const auto ref = import_profile(path, false);
                if (hotkey_layout(ref) == keyboard_layout_ && apply_now(QFileInfo(path).fileName()))
                    select_hotkeys(ref, true);
            } else if (extension == QStringLiteral("e98editor")) {
                (void)import_profile(path, true);
            } else if (extension == QStringLiteral("lua")) {
                edit_script(path, {}, 1, false);
                continue;
            } else if (extension == QStringLiteral("e98lcd")) {
                display_.custom = load_display_preferences().custom;
                const auto palette = import_lcd_resource(display_, path);
                if (apply_now(palette.name))
                    select_lcd_palette(palette.id);
            }
            note(ui("Imported %1.").arg(QFileInfo(path).fileName()));
        } catch (const std::exception& error) {
            errors.push_back(QFileInfo(path).fileName() + QStringLiteral(": ") +
                             localized_error(error.what()));
        }
    }
    rebuild_display_menu();
    rebuild_layout_menu();
    if (!errors.empty()) {
        QMessageBox box(QMessageBox::Warning, ui("Import files"), errors.join(QLatin1Char('\n')),
                        QMessageBox::Ok, this);
        box.setTextFormat(Qt::PlainText);
        box.exec();
    }
}

QComboBox* CalculatorWindow::populate_skin_choices(QComboBox* choices) {
    if (!choices)
        choices = new SkinPicker(this);
    const QSignalBlocker block(choices);
    choices->clear();
    const auto add = [choices](const QString& name, const QString& path,
                               SkinGeneration generation) {
        choices->addItem(QIcon(new SkinIcon(path)), name, path);
        choices->setItemData(choices->count() - 1, skin_generation_label(generation),
                             Qt::UserRole + 1);
        choices->setItemData(choices->count() - 1, name, Qt::ToolTipRole);
    };
    for (const auto& skin : builtin_skins())
        add(skin_title(QString::fromUtf8(skin.name)), QString::fromLatin1(skin.path),
            skin.generation);
    auto paths = skin_library();
    if (choices->findData(skin_path_) < 0 && !paths.contains(skin_path_))
        paths << skin_path_;
    for (const auto& path : std::as_const(paths)) {
        try {
            add(user_skin_name(path), path, load_skin(path).generation);
        } catch (const std::exception&) {
            // The manager retains broken resources for repair.
        }
    }
    choices->setCurrentIndex(choices->findData(skin_path_));
    return choices;
}

bool CalculatorWindow::manage_skins(QString* pending) {
    if (storage_dialog_active_ || import_future_)
        return false;
    release_inputs();
    auto library = skin_library();
    // Include the legacy externally selected skin without silently moving it.
    if (!skin_path_.startsWith(QStringLiteral(":")) &&
        !skin_path_.startsWith(QStringLiteral("builtin:")) &&
        !skin_path_.startsWith(QStringLiteral("data:built-in/")) && !library.contains(skin_path_))
        library.push_back(skin_path_);
    QDialog dialog(pending ? QApplication::activeModalWidget() : this);
    dialog.setWindowTitle(ui("Skin") + QStringLiteral(" - Emu98"));
    dialog.setObjectName(QStringLiteral("skin-manager"));
    size_desktop_window(dialog, {610, 510}, {710, 742});
    auto* outer = new QVBoxLayout(&dialog);
    auto* content = new QHBoxLayout;
    outer->addLayout(content, 1);
    auto* left = new QVBoxLayout;
    content->addLayout(left, 1);
    auto* choices = new QTreeWidget(&dialog);
    choices->setHeaderHidden(true);
    choices->setIndentation(16);
    choices->setMinimumWidth(275);
    const auto selected_id = [](const QTreeWidget& tree) {
        return tree.currentItem() ? tree.currentItem()->data(0, Qt::UserRole).toString()
                                  : QString{};
    };
    choices->setObjectName(QStringLiteral("skin-manager-list"));

    left->addWidget(choices, 1);
    auto* operations = new QHBoxLayout;
    auto* rename_button = new QPushButton(ui("Rename…"), &dialog);
    auto* save_as = new QPushButton(ui("Save as…"), &dialog);
    save_as->setObjectName("skin-manager-save-as");
    auto* remove_button = new QPushButton(ui("Delete"), &dialog);
    operations->addWidget(rename_button);
    operations->addWidget(save_as);
    operations->addWidget(remove_button);
    left->addLayout(operations);
    auto* transfer = new QHBoxLayout;
    auto* import_button = new QPushButton(ui("Import…"), &dialog);
    auto* directory = new QPushButton(ui("Open skins directory"), &dialog);
    transfer->addWidget(import_button);
    transfer->addWidget(directory);
    left->addLayout(transfer);
    auto* detail = new QVBoxLayout;
    content->addLayout(detail, 1);
    auto* title = new QLabel(&dialog);
    title->setTextFormat(Qt::PlainText);
    title->setWordWrap(true);
    title->setAlignment(Qt::AlignCenter);
    auto heading_font = title->font();
    heading_font.setBold(true);
    title->setFont(heading_font);
    detail->addWidget(title);
    auto* preview = new QWidget(&dialog);
    preview->setObjectName(QStringLiteral("skin-manager-preview"));
    preview->setAttribute(Qt::WA_TransparentForMouseEvents);
    auto* preview_layout = new QVBoxLayout(preview);
    preview_layout->setContentsMargins(0, 0, 0, 0);
    preview_layout->setSizeConstraint(QLayout::SetNoConstraint);
    preview->setMinimumSize(140, 190);
    detail->addWidget(preview, 1);
    auto* metadata = new QTreeWidget(&dialog);
    metadata->setObjectName("skin-manager-metadata");
    metadata->setHeaderLabels({ui("Property"), ui("Value")});
    metadata->setRootIsDecorated(false);
    metadata->setAlternatingRowColors(true);
    metadata->header()->setSectionResizeMode(0, QHeaderView::Interactive);
    metadata->header()->setSectionResizeMode(1, QHeaderView::Stretch);
    metadata->setColumnWidth(0, 148);
    metadata->setFixedHeight(metadata->header()->sizeHint().height() +
                             4 * (metadata->fontMetrics().height() + 5) + 6);
    detail->addWidget(metadata);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    outer->addWidget(buttons);
    buttons->button(QDialogButtonBox::Ok)->setText(ui("Apply skin"));
    buttons->button(QDialogButtonBox::Cancel)->setText(ui("Close"));
    const auto refresh = [&] {
        const auto path = selected_id(*choices);
        const bool managed =
            library.contains(path) && path.startsWith(QStringLiteral("data:user/skins/"));
        remove_button->setEnabled(managed);
        rename_button->setEnabled(managed);
        save_as->setEnabled(false);
        buttons->button(QDialogButtonBox::Ok)->setEnabled(false);
        if (auto* old = preview_layout->takeAt(0)) {
            delete old->widget();
            delete old;
        }
        metadata->clear();
        metadata->setToolTip({});
        try {
            if (path.isEmpty()) {
                title->clear();
                return;
            }
            const auto skin = load_skin(path);
            title->setText(skin_title(skin.name));
            save_as->setEnabled(true);
            std::size_t key_count = 0;
            for (const auto& group : skin.groups)
                key_count += group.keys.size();
            new QTreeWidgetItem(
                metadata, {ui("Keyboard layout"), keyboard_layout_title(skin.keyboard_layout)});
            new QTreeWidgetItem(metadata,
                                {ui("Key count"), QString::number(qulonglong(key_count))});
            const auto active = skin.display_active_bounds.isValid() ? skin.display_active_bounds
                                                                     : skin.display_bounds;
            auto* area = new QTreeWidgetItem(
                metadata,
                {ui("Visible LCD area"),
                 skin.physical ? QStringLiteral("%1 × %2").arg(active.width()).arg(active.height())
                               : QStringLiteral("128 × 64")});
            new QTreeWidgetItem(metadata, {ui("Screen type"), ui("Monochrome")});
            area->setToolTip(1, ui("LCD area at the original skin scale. The calculator displays "
                                   "128 × 64 pixels."));
            metadata->setFixedHeight(metadata->header()->sizeHint().height() +
                                     metadata->topLevelItemCount() * metadata->sizeHintForRow(0) +
                                     2 * metadata->frameWidth() + 2);
            const auto state = observation();
            auto palette = display_.current();
            if (skin.physical) {
                if (palette.id == "skin") {
                    palette.foreground = QColor(skin.lcd_on);
                    palette.background = QColor(skin.lcd_off);
                }
                // Keep a live faceplate. The vector renderer receives the final
                // physical pixel dimensions, including monitor DPI changes.
                auto* face = new Faceplate(skin, preview);
                face->attach_lcd(
                    preview_lcd(skin, state.lcd, palette, state.lcd_contrast_offset, face));
                face->setMinimumSize(0, 0);
                face->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
                for (auto* element : face->findChildren<QWidget*>())
                    element->setFocusPolicy(Qt::NoFocus);
                preview_layout->addWidget(face);
            } else {
                auto* legacy = new PreviewImage(preview);
                legacy->set_source(skin_preview(skin, state.lcd, palette));
                preview_layout->addWidget(legacy);
            }
            const auto profile = observation().profile.id;
            const bool compatible =
                skin.shared_keymap ||
                skin.profile == QString::fromLatin1(profile.data(), qsizetype(profile.size()));
            buttons->button(QDialogButtonBox::Ok)->setEnabled(compatible);
            if (!compatible)
                title->setText(skin.name + QStringLiteral("\n") +
                               ui("Skin does not match the machine profile"));
        } catch (const std::exception& error) {
            title->setText(localized_error(error.what()));
        }
    };
    const auto rebuild = [&](const QString& selected) {
        const QSignalBlocker block(choices);
        QSet<QString> folded;
        for (int i = 0; i < choices->topLevelItemCount(); ++i) {
            auto* item = choices->topLevelItem(i);
            if (!item->isExpanded())
                folded.insert(item->text(0));
        }
        choices->clear();
        QTreeWidgetItem *section = nullptr, *first = nullptr;
        const auto heading = [&](const QString& text) {
            section = new QTreeWidgetItem(choices, QStringList{text});
            section->setFlags(Qt::ItemIsEnabled);
            auto font = section->font(0);
            font.setBold(true);
            section->setFont(0, font);
            section->setExpanded(!folded.contains(text));
        };
        const auto add = [&](const QString& text, const QString& path) {
            auto* item = new QTreeWidgetItem(section, QStringList{text});
            item->setData(0, Qt::UserRole, path);
            if (!first)
                first = item;
            if (selected == path) {
                section->setExpanded(true);
                choices->setCurrentItem(item);
            }
        };
        for (const auto generation : skin_generations) {
            heading(skin_generation_label(generation));
            for (const auto& skin : builtin_skins())
                if (skin.generation == generation)
                    add(skin_title(QString::fromUtf8(skin.name)), QString::fromLatin1(skin.path));
        }
        heading(ui("User"));
        for (const auto& path : library) {
            QString name = QFileInfo(path).fileName();
            try {
                name = user_skin_name(path);
            } catch (const std::exception&) {
            }
            add(name, path);
        }
        if (!choices->currentItem() && first)
            choices->setCurrentItem(first);
        if (choices->currentItem())
            choices->scrollToItem(choices->currentItem());
        refresh();
    };
    connect(choices, &QTreeWidget::currentItemChanged, &dialog, refresh);
    connect(directory, &QPushButton::clicked, &dialog, [&] {
        try {
            open_resource_directory(QStringLiteral("skins"));
        } catch (const std::exception& error) {
            QMessageBox::warning(&dialog, ui("Skin refused"), localized_error(error.what()));
        }
    });
    connect(import_button, &QPushButton::clicked, &dialog, [&] {
        const auto paths = QFileDialog::getOpenFileNames(
            &dialog, ui("Import…"), file_dialog_directory(), ui("Emu98 skin (*.e98skin)"));
        QString selected = selected_id(*choices);
        for (const auto& path : paths) {
            try {
                const auto stored = import_skin_resource(path);
                if (!library.contains(stored))
                    library.push_back(stored);
                selected = stored;
            } catch (const std::exception& error) {
                QMessageBox::warning(&dialog, ui("Skin refused"), localized_error(error.what()));
            }
        }
        rebuild(selected);
    });
    const auto replace_selection = [&](const QString& old_path, const QString& new_path) {
        QSettings settings;
        for (const auto& key : settings.allKeys()) {
            if ((key == QStringLiteral("window/skin") ||
                 key.startsWith(QStringLiteral("skins/rom/"))) &&
                settings.value(key).toString() == old_path)
                settings.setValue(key, new_path);
        }
        if (pending && *pending == old_path)
            *pending = new_path;
        if (skin_path_ == old_path) {
            select_skin(new_path);
            update_skin_checks();
        }
    };
    const auto name_skin = [&](bool copy) {
        const auto selected = selected_id(*choices);
        if (!choices->currentItem() || selected.isEmpty() ||
            (!copy && !selected.startsWith(QStringLiteral("data:user/skins/"))))
            return;
        auto initial = choices->currentItem()->text(0);
        if (copy) {
            QStringList names;
            for (const auto& path : library)
                names.append(QFileInfo(path).completeBaseName());
            initial = copy_title(initial, names, 112);
        }
        const auto name =
            input_name(
                &dialog, copy ? ui("Save as…") : ui("Rename…"), ui("Name"), initial, nullptr,
                [&](const QString& value) {
                    const auto stem = value.trimmed();
                    if (stem.size() > 112)
                        return ui("Use a skin name of at most 112 characters.");
                    if (stem.startsWith('.'))
                        return ui("Remove the dot at the start of the name.");
                    for (const auto c : stem)
                        if (QStringLiteral("<>:\"/\\|?*").contains(c))
                            return ui("Remove the following character from the name: %1.").arg(c);
                    if (!resource_filename_allowed(QStringLiteral("skins"), stem))
                        return ui("Choose a different name. This name is reserved or contains a "
                                  "control character.");
                    const auto ref =
                        QStringLiteral("data:user/skins/") + stem + QStringLiteral(".e98skin");
                    if ((copy || ref != selected) && library.contains(ref, Qt::CaseInsensitive))
                        return ui("A skin with this name already exists. Enter a different name.");
                    return QString{};
                })
                .trimmed();
        if (name.isEmpty())
            return;
        try {
            if (copy) {
                const auto target =
                    QStringLiteral("data:user/skins/") + name + QStringLiteral(".e98skin");
                if (QFileInfo::exists(resource_path(target)))
                    throw Fault("A resource with this filename already exists");
                const auto bytes = read_resource(selected, skin_limit);
                (void)parse_skin(bytes);
                write_resource(target, bytes);
                library.append(target);
                rebuild(target);
            } else {
                const auto target = rename_resource_file(selected, name);
                library[library.indexOf(selected)] = target;
                replace_selection(selected, target);
                rebuild(target);
            }
        } catch (const std::exception& error) {
            QMessageBox::warning(&dialog, ui("Skin refused"), localized_error(error.what()));
        }
    };
    connect(rename_button, &QPushButton::clicked, &dialog, [&] { name_skin(false); });
    connect(save_as, &QPushButton::clicked, &dialog, [&] { name_skin(true); });
    connect(remove_button, &QPushButton::clicked, &dialog, [&] {
        const auto selected = selected_id(*choices);
        if (!selected.startsWith(QStringLiteral("data:user/skins/")) || !choices->currentItem() ||
            QMessageBox::question(
                &dialog, ui("Delete"), ui("Delete %1?").arg(choices->currentItem()->text(0)),
                QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
            return;
        try {
            trash_resource(selected);
            library.removeAll(selected);
            const auto fallback = QString::fromLatin1(default_skin_path);
            replace_selection(selected, fallback);
            rebuild(fallback);
        } catch (const std::exception& error) {
            QMessageBox::warning(&dialog, ui("Skin refused"), localized_error(error.what()));
        }
    });
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    rebuild(pending ? *pending : skin_path_);
    if (dialog.exec() != QDialog::Accepted)
        return false;
    const auto chosen = selected_id(*choices);
    if (chosen.isEmpty())
        return false;
    if (pending) {
        *pending = chosen;
        return true;
    }
    if (chosen != skin_path_) {
        try {
            select_manual_skin(chosen);
            update_skin_checks();
        } catch (const std::exception& error) {
            QMessageBox::warning(this, ui("Skin refused"), localized_error(error.what()));
            return false;
        }
    }
    return true;
}

bool CalculatorWindow::apply_saved_layout(const QByteArray& state, const QByteArray& geometry,
                                          bool split, const QVariantList& extra_views) {
    if (storage_dialog_active_ || import_future_)
        return false;
    const bool updates = updatesEnabled();
    const auto resume_updates = qScopeGuard([this, updates] {
        setUpdatesEnabled(updates);
        if (isFullScreen())
            queue_fullscreen_sync();
    });
    setUpdatesEnabled(false);
    DockLayoutTransaction dock_transaction(*layout());
    const auto previous_state = saveState(1);
    const auto previous_geometry = saveGeometry();
    const auto previous_mode = windowState();
    const bool preserve_geometry = isFullScreen() || isMaximized();
    const auto restore_geometry = [&](const QByteArray& bytes) {
        if (preserve_geometry)
            return true;
        const bool restored = restoreGeometry(bytes);
        setWindowState(previous_mode);
        return restored;
    };
    const bool previous_split = split_display_;
    const auto previous_views = debug_workspace_->extra_layout_views();
    if (!debug_workspace_->restore_layout_views(extra_views))
        return false;
    release_inputs();
    set_split_display(split, true);
    if (restore_geometry(geometry) && restoreState(state, 1)) {
        split_layout_needs_sizing_ = false;
        sync_calculator_docks();
        return true;
    }
    (void)debug_workspace_->restore_layout_views(previous_views);
    set_split_display(previous_split, true);
    restore_geometry(previous_geometry);
    restoreState(previous_state, 1);
    sync_calculator_docks();
    return false;
}
bool CalculatorWindow::apply_layout_recipe(const QJsonArray& variants) {
    if (storage_dialog_active_ || import_future_)
        return false;
    const auto recipes = parse_layout_recipe(variants);
    const bool screen_filling = isFullScreen() || isMaximized();
    const auto target = isFullScreen() ? screen()->geometry() : screen()->availableGeometry();
    // In a maximized/fullscreen window the window manager already chose the
    // client size, including platform-specific frame and work-area offsets.
    // Normal windows still use the available screen minus their frame.
    const QSize available = screen_filling && windowHandle()
                                ? windowHandle()->size()
                                : target.size() - (frameGeometry().size() - size());
    const auto& recipe = layout_variant(recipes, available);
    // Resolve all referenced docks before altering the existing workspace.
    for (const auto& area : recipe.areas)
        for (const auto& group : area.groups)
            for (const auto& name : group.docks)
                if (!findChild<QDockWidget*>(name))
                    return false;
    const bool updates = updatesEnabled();
    const auto resume_updates = qScopeGuard([this, updates] {
        setUpdatesEnabled(updates);
        if (isFullScreen())
            queue_fullscreen_sync();
    });
    setUpdatesEnabled(false);
    DockLayoutTransaction dock_transaction(*layout());
    set_split_display(false, true);
    storage_dock_->hide();
    gif_dock_->hide();
    if (debug_workspace_)
        debug_workspace_->hide_all();
    for (const auto& area : recipe.areas)
        for (const auto& group : area.groups)
            for (const auto& name : group.docks) {
                auto* dock = findChild<QDockWidget*>(name);
                dock->hide();
                if (dock->isFloating())
                    dock->setFloating(false);
                removeDockWidget(dock);
            }
    QList<QDockWidget*> horizontal, vertical;
    QList<int> widths, heights;
    for (const auto& area : recipe.areas) {
        const bool side =
            area.side == Qt::LeftDockWidgetArea || area.side == Qt::RightDockWidgetArea;
        QDockWidget* previous = nullptr;
        for (const auto& group : area.groups) {
            auto* anchor = findChild<QDockWidget*>(group.docks.front());
            if (previous)
                splitDockWidget(previous, anchor, side ? Qt::Vertical : Qt::Horizontal);
            else
                addDockWidget(area.side, anchor);
            previous = anchor;
        }
        // Establish the split geometry before tabifying the groups. Qt treats
        // splitDockWidget on an existing tab group as another tab operation.
        for (const auto& group : area.groups) {
            auto* anchor = findChild<QDockWidget*>(group.docks.front());
            for (qsizetype i = 1; i < group.docks.size(); ++i) {
                auto* dock = findChild<QDockWidget*>(group.docks.at(i));
                tabifyDockWidget(anchor, dock);
            }
        }
    }
    // Only expose dock widgets after every split and tab is established.
    for (const auto& area : recipe.areas)
        for (const auto& group : area.groups)
            for (const auto& name : group.docks)
                findChild<QDockWidget*>(name)->show();
    dock_transaction.finish();
    if (!screen_filling)
        resize(recipe.window.boundedTo(available));
    for (const auto& area : recipe.areas) {
        const bool side =
            area.side == Qt::LeftDockWidgetArea || area.side == Qt::RightDockWidgetArea;
        auto* anchor = findChild<QDockWidget*>(area.groups.front().docks.front());
        const int extent =
            area.reserve
                ? std::clamp((side ? available.width() : available.height()) - area.reserve, 360,
                             600)
                : area.extent;
        if (side) {
            horizontal.append(anchor);
            widths.append(extent);
        } else {
            vertical.append(anchor);
            heights.append(extent);
        }
        if (area.groups.size() > 1) {
            QList<QDockWidget*> anchors;
            QList<int> extents;
            for (const auto& group : area.groups) {
                anchors.append(findChild<QDockWidget*>(group.docks.front()));
                extents.append(group.extent ? group.extent : 300);
            }
            resizeDocks(anchors, extents, side ? Qt::Vertical : Qt::Horizontal);
        }
    }
    if (!horizontal.empty())
        resizeDocks(horizontal, widths, Qt::Horizontal);
    if (!vertical.empty())
        resizeDocks(vertical, heights, Qt::Vertical);
    for (const auto& area : recipe.areas)
        for (const auto& group : area.groups)
            findChild<QDockWidget*>(group.docks.front())->raise();
    // Do not set top-level geometry while maximized/fullscreen. The native
    // window manager owns it, and QWidget and QWindow can otherwise disagree.
    layout()->activate();
    update_registers();
    return true;
}
void CalculatorWindow::apply_builtin_layout(const char* filename) {
    try {
        const auto item = read_layout(QStringLiteral("data:built-in/layouts/") +
                                      QString::fromLatin1(filename) + QStringLiteral(".e98layout"));
        (void)apply_layout_recipe(item.recipes);
    } catch (const std::exception&) {
        QMessageBox::warning(this, ui("Layouts"), ui("Could not restore layout"));
    }
}
void CalculatorWindow::calculator_layout() {
    apply_builtin_layout("01-calculator");
}
void CalculatorWindow::storage_layout() {
    apply_builtin_layout("02-storage");
}
void CalculatorWindow::basic_layout() {
    apply_builtin_layout("03-basic");
}
void CalculatorWindow::python_layout() {
    apply_builtin_layout("03-python");
}
void CalculatorWindow::developer_layout() {
    apply_builtin_layout("04-developer");
}
void CalculatorWindow::rebuild_layout_menu() {
    layout_menu_->clear();
    const auto add = [&](const LayoutEntry& item, bool builtin) {
        auto* action = layout_menu_->addAction(
            builtin ? ui(item.name.toUtf8().constData()) : action_label(item.name), this,
            [this, item] {
                if (!(item.recipes.isEmpty() ? apply_saved_layout(item.state, item.geometry,
                                                                  item.split, item.extra_views)
                                             : apply_layout_recipe(item.recipes)))
                    QMessageBox::warning(this, ui("Layouts"), ui("Could not restore layout"));
            });
        action->setData(item.resource);
        if (builtin)
            caption(action, item.name.toUtf8().constData());
    };
    for (const auto& item : builtin_layouts())
        add(item, true);
    const auto saved = layouts();
    if (!saved.empty()) {
        layout_menu_->addSeparator();
        for (const auto& item : saved)
            add(item, false);
    }
    layout_menu_->addSeparator();
    caption(layout_menu_->addAction(QString{}, this, [this] { manage_layouts(); }),
            "Manage layouts…")
        ->setObjectName(QStringLiteral("manage-layouts"));
}
void CalculatorWindow::manage_layouts(QString* pending) {
    if (storage_dialog_active_ || import_future_)
        return;
    const auto sync_fullscreen = qScopeGuard([this] {
        if (isFullScreen())
            queue_fullscreen_sync();
    });
    auto library = layouts();
    const auto presets = builtin_layouts();
    const int preset_count = int(presets.size());
    LayoutEntry current{{}, saveState(1),   saveGeometry(),
                        {}, split_display_, debug_workspace_->extra_layout_views(),
                        {}};
    const auto skin = load_skin(skin_path_);
    const auto lcd = observation().lcd;
    const auto calculator_preview = skin_preview(
        skin, lcd, display_.current(), false, QSize(640, 1000), observation().lcd_contrast_offset);
    const auto keypad_preview = skin_preview(skin, lcd, display_.current(), true, QSize(640, 1000));
    update_registers();
    QDialog dialog(pending ? QApplication::activeModalWidget() : this);
    dialog.setWindowTitle(ui("Layouts") + QStringLiteral(" - Emu98"));
    dialog.setObjectName(QStringLiteral("layout-manager"));
    size_desktop_window(dialog, {730, 530}, {1040, 780});
    auto* outer = new QVBoxLayout(&dialog);
    auto* content = new QHBoxLayout;
    outer->addLayout(content, 1);
    auto* left = new QVBoxLayout;
    content->addLayout(left);
    auto* choices = new QListWidget(&dialog);
    choices->setObjectName(QStringLiteral("layout-manager-list"));
    choices->setMinimumWidth(210);
    left->addWidget(choices, 1);
    auto* save = new QPushButton(ui("Save current layout…"), &dialog);
    save->setObjectName(QStringLiteral("layout-manager-save"));
    auto* rename = new QPushButton(ui("Rename…"), &dialog);
    auto* save_as = new QPushButton(ui("Save as…"), &dialog);
    save_as->setObjectName("layout-manager-save-as");
    auto* remove = new QPushButton(ui("Delete"), &dialog);
    auto* actions = new QHBoxLayout;
    actions->addWidget(save);
    actions->addWidget(rename);
    actions->addWidget(save_as);
    actions->addWidget(remove);
    left->addLayout(actions);
    auto* transfer = new QHBoxLayout;
    auto* import_button = new QPushButton(ui("Import…"), &dialog);
    auto* directory = new QPushButton(ui("Open layouts directory"), &dialog);
    transfer->addWidget(import_button);
    transfer->addWidget(directory);
    left->addLayout(transfer);
    auto* detail = new QVBoxLayout;
    content->addLayout(detail, 1);
    auto* preview_title = new QLabel(ui("Preview"), &dialog);
    detail->addWidget(preview_title);
    auto* preview = new PreviewImage(&dialog);
    preview->setObjectName(QStringLiteral("layout-manager-preview"));
    preview->setMinimumSize(360, 220);
    preview->setFrameShape(QFrame::StyledPanel);
    preview->setBackgroundRole(QPalette::Base);
    preview->setAutoFillBackground(true);
    detail->addWidget(preview, 1);
    auto* components = new ComponentHoverTree(&dialog);
    components->setObjectName(QStringLiteral("layout-manager-components"));
    components->setHeaderLabels({ui("Component"), ui("Description")});
    components->setRootIsDecorated(true);
    components->setAlternatingRowColors(true);
    components->setWordWrap(true);
    components->header()->setSectionResizeMode(0, QHeaderView::Interactive);
    components->header()->setSectionResizeMode(1, QHeaderView::Stretch);
    components->setColumnWidth(0, 210);
    components->setFixedHeight(160);
    components->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    components->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    detail->addWidget(components);
    components->hovered = [preview](QTreeWidgetItem* item) {
        preview->set_highlight(item ? item->data(0, Qt::UserRole).toRect() : QRect{});
    };
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    buttons->button(QDialogButtonBox::Ok)->setText(ui("Apply"));
    buttons->button(QDialogButtonBox::Cancel)->setText(ui("Close"));
    outer->addWidget(buttons);
    const auto index = [&] { return selected_id(*choices).toInt(); };
    const auto update_preview = [&] {
        const int selected = index();
        const bool user = selected >= preset_count && selected < preset_count + int(library.size());
        const bool builtin = selected >= 0 && selected < preset_count;
        rename->setEnabled(user);
        save_as->setEnabled(!selected_id(*choices).isEmpty() && (user || builtin));
        remove->setEnabled(user);
        buttons->button(QDialogButtonBox::Ok)
            ->setEnabled(!selected_id(*choices).isEmpty() && (user || builtin));
        components->clear();
        if (!user && !builtin) {
            preview->set_source({});
            return;
        }
        const auto& item =
            user ? library[std::size_t(selected - preset_count)] : presets[std::size_t(selected)];
        const auto available = screen()->availableGeometry().size();
        const auto rendered =
            render_layout_preview(item, *this, calculator_preview, keypad_preview, available);
        preview->set_source(rendered.image);
        for (const auto& position :
             {ui("Left"), ui("Center"), ui("Right"), ui("Top"), ui("Bottom"), ui("Floating")}) {
            QTreeWidgetItem* group = nullptr;
            for (const auto& row : rendered.components) {
                if (row.position != position)
                    continue;
                if (!group) {
                    group = new QTreeWidgetItem(components, QStringList{position});
                    auto font = group->font(0);
                    font.setBold(true);
                    group->setFont(0, font);
                    group->setFlags(group->flags() & ~Qt::ItemIsSelectable);
                }
                auto* child = new QTreeWidgetItem(group, QStringList{row.title, row.description});
                child->setToolTip(1, row.description);
                child->setData(0, Qt::UserRole, row.highlight);
            }
            if (group)
                group->setExpanded(true);
        }
    };
    const auto rebuild = [&](int selected) {
        const QSignalBlocker block(choices);
        choices->clear();
        heading(*choices, ui("Built-in"));
        for (int i = 0; i < preset_count; ++i) {
            auto* item = entry(*choices, ui(presets[std::size_t(i)].name.toUtf8().constData()),
                               QString::number(i));
            if (i == selected)
                choices->setCurrentItem(item);
        }
        heading(*choices, ui("User"));
        for (int i = 0; i < int(library.size()); ++i) {
            auto* item =
                entry(*choices, library[std::size_t(i)].name, QString::number(i + preset_count));
            if (i + preset_count == selected)
                choices->setCurrentItem(item);
        }
        update_preview();
    };
    const auto ask_name = [&](const QString& initial, int except) {
        bool accepted = false;
        return input_name(&dialog, ui("Layouts"), ui("Name"), initial, &accepted,
                          [&](const QString& value) {
                              const auto name = value.trimmed();
                              bool duplicate = name.size() > 64;
                              for (int i = 0; i < int(library.size()); ++i)
                                  duplicate = duplicate ||
                                              (i != except && library[std::size_t(i)].name.compare(
                                                                  name, Qt::CaseInsensitive) == 0);
                              return duplicate ? ui("Use a unique name of 1-64 characters.")
                                               : QString{};
                          })
            .trimmed();
    };
    connect(choices, &QListWidget::currentItemChanged, &dialog, update_preview);
    const auto save_layout = [&](LayoutEntry item, const QString& initial) {
        const auto name = ask_name(initial, -1);
        if (name.isEmpty())
            return;
        try {
            const auto reference = new_resource_path(QStringLiteral("layouts"), name);
            item.name = name;
            item.resource = reference;
            write_resource(item.resource, layout_bytes(item));
            library.push_back(std::move(item));
            rebuild(int(library.size()) + preset_count - 1);
        } catch (const std::exception& e) {
            QMessageBox::warning(&dialog, ui("Layouts"), localized_error(e.what()));
        }
    };
    connect(save, &QPushButton::clicked, &dialog, [&] { save_layout(current, {}); });
    connect(save_as, &QPushButton::clicked, &dialog, [&] {
        const auto i = index();
        if (i < 0 || i >= preset_count + int(library.size()))
            return;
        // Save the selected preset's complete responsive recipe, including
        // variants for other monitor sizes, not this window's rendered state.
        QStringList names;
        for (const auto& entry : library)
            names.append(entry.name);
        save_layout(i < preset_count ? presets[std::size_t(i)]
                                     : library[std::size_t(i - preset_count)],
                    copy_title(choices->currentItem()->text(), names, 64));
    });
    connect(rename, &QPushButton::clicked, &dialog, [&] {
        const int i = index() - preset_count;
        if (i < 0 || i >= int(library.size()))
            return;
        const auto name = ask_name(library[std::size_t(i)].name, i);
        if (!name.isEmpty()) {
            try {
                auto renamed = library[std::size_t(i)];
                renamed.name = name;
                write_resource(renamed.resource, layout_bytes(renamed));
                library[std::size_t(i)] = std::move(renamed);
                rebuild(i + preset_count);
            } catch (const std::exception& e) {
                QMessageBox::warning(&dialog, ui("Layouts"), localized_error(e.what()));
            }
        }
    });
    connect(remove, &QPushButton::clicked, &dialog, [&] {
        const int i = index() - preset_count;
        if (i >= 0 && i < int(library.size())) {
            if (QMessageBox::question(
                    &dialog, ui("Delete"), ui("Delete %1?").arg(library[std::size_t(i)].name),
                    QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
                return;
            try {
                trash_resource(library[std::size_t(i)].resource);
                library.erase(library.begin() + i);
                rebuild(0);
            } catch (const std::exception& e) {
                QMessageBox::warning(&dialog, ui("Layouts"), localized_error(e.what()));
            }
        }
    });
    connect(directory, &QPushButton::clicked, &dialog, [&] {
        try {
            open_resource_directory(QStringLiteral("layouts"));
        } catch (const std::exception& e) {
            QMessageBox::warning(&dialog, ui("Layouts"), localized_error(e.what()));
        }
    });
    connect(import_button, &QPushButton::clicked, &dialog, [&] {
        const auto paths = QFileDialog::getOpenFileNames(
            &dialog, ui("Import…"), file_dialog_directory(), ui("Emu98 layouts (*.e98layout)"));
        int selected = index();
        for (const auto& path : paths) {
            try {
                auto item = import_layout_resource(path, library);
                library.push_back(std::move(item));
                selected = preset_count + int(library.size()) - 1;
            } catch (const std::exception& e) {
                QMessageBox::warning(&dialog, ui("Layouts"), localized_error(e.what()));
            }
        }
        rebuild(selected);
    });
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    int initial = 0;
    if (pending && !pending->isEmpty()) {
        const auto preset = std::ranges::find(presets, *pending, &LayoutEntry::resource);
        const auto saved = std::ranges::find(library, *pending, &LayoutEntry::resource);
        if (preset != presets.end())
            initial = int(preset - presets.begin());
        else if (saved != library.end())
            initial = preset_count + int(saved - library.begin());
    }
    rebuild(initial);
    if (dialog.exec() != QDialog::Accepted)
        return;
    const int selected = index();
    if (selected >= 0 && selected < preset_count + int(library.size())) {
        const auto& item = selected < preset_count ? presets[std::size_t(selected)]
                                                   : library[std::size_t(selected - preset_count)];
        if (pending) {
            *pending = item.resource;
            return;
        }
        if (!(item.recipes.isEmpty()
                  ? apply_saved_layout(item.state, item.geometry, item.split, item.extra_views)
                  : apply_layout_recipe(item.recipes)))
            QMessageBox::warning(this, ui("Layouts"), ui("Could not restore layout"));
    }
}
} // namespace emu98::desktop
