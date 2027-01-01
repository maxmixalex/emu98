#include "validated_input.hpp"
#include "desktop_shell.hpp"
#include "display.hpp"
#include "localization.hpp"
#include "resource_library.hpp"
#include "emu98/types.hpp"
#include <QFileInfo>
#include <QMap>

#include <QColorDialog>
#include <QListWidget>
#include <QFormLayout>
#include <QGroupBox>
#include <QDialogButtonBox>
#include <QPainter>
#include <QPixmap>
#include <QIcon>
#include <QFrame>
#include <QCheckBox>
#include <QFile>
#include <QFileDialog>
#include <QSaveFile>
#include <QDialog>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QUuid>
#include <QVBoxLayout>

#include <algorithm>
#include <utility>

namespace emu98::desktop {
namespace {
constexpr std::size_t custom_limit = 64;
const auto blue_id = QStringLiteral("blue");
const auto green_id = QStringLiteral("green");
const auto white_id = QStringLiteral("white");
const auto skin_id = QStringLiteral("skin");

bool valid_custom(const LcdPalette& palette, const std::vector<LcdPalette>& existing) {
    return (!QUuid(palette.id).isNull() || palette.id == green_id || palette.id == white_id ||
            palette.id == skin_id) &&
           !palette.name.trimmed().isEmpty() && palette.name.size() <= 64 &&
           palette.foreground.isValid() && palette.background.isValid() &&
           palette.backlight.isValid() && palette.backlight.alpha() == 255 &&
           palette.foreground != palette.backlight && palette.foreground.alpha() == 255 &&
           palette.background.alpha() == 255 && palette.foreground != palette.background &&
           std::none_of(existing.begin(), existing.end(), [&palette](const auto& other) {
               return palette.id == other.id ||
                      palette.name.compare(other.name, Qt::CaseInsensitive) == 0;
           });
}
QJsonArray encode_custom(const std::vector<LcdPalette>& custom) {
    QJsonArray entries;
    for (const auto& palette : custom)
        entries.append(QJsonObject{{QStringLiteral("id"), palette.id},
                                   {QStringLiteral("name"), palette.name},
                                   {QStringLiteral("fg"), palette.foreground.name()},
                                   {QStringLiteral("bg"), palette.background.name()},
                                   {QStringLiteral("light"), palette.backlight.name()},
                                   {QStringLiteral("follow_skin"), palette.follow_skin}});
    return entries;
}
LcdPalette decode_custom(const QJsonObject& object, bool legacy = false) {
    LcdPalette palette{object.value(QStringLiteral("id")).toString(),
                       object.value(QStringLiteral("name")).toString(),
                       QColor(object.value(QStringLiteral("fg")).toString()),
                       QColor(object.value(QStringLiteral("bg")).toString())};
    if (!legacy || object.contains(QStringLiteral("light")))
        palette.backlight = QColor(object.value(QStringLiteral("light")).toString());
    else if (palette.foreground == palette.backlight)
        palette.backlight = palette.background;
    palette.follow_skin = object.value(QStringLiteral("follow_skin")).toBool();
    return palette;
}
QByteArray palette_bytes(const std::vector<LcdPalette>& entries) {
    if (entries.size() == 1) {
        auto object = encode_custom(entries).first().toObject();
        object.insert(QStringLiteral("format"), QStringLiteral("e98lcd"));
        object.insert(QStringLiteral("version"), 2);
        return QJsonDocument(object).toJson(QJsonDocument::Indented);
    }
    // Legacy programmatic bundle support for migration, not exposed as a resource.
    return QJsonDocument(QJsonObject{{QStringLiteral("format"), QStringLiteral("e98lcd")},
                                     {QStringLiteral("version"), 1},
                                     {QStringLiteral("palettes"), encode_custom(entries)}})
        .toJson(QJsonDocument::Indented);
}
std::vector<LcdPalette> decode_bundle(const QByteArray& bytes) {
    if (bytes.size() > 64 * 1024)
        throw Fault("LCD scheme file exceeds limit");
    QJsonParseError error;
    const auto doc = QJsonDocument::fromJson(bytes, &error);
    const auto root = doc.object();
    const int version = root.value(QStringLiteral("version")).toInt();
    if (error.error != QJsonParseError::NoError ||
        root.value(QStringLiteral("format")).toString() != QStringLiteral("e98lcd") ||
        (version != 1 && version != 2))
        throw Fault("Invalid LCD scheme file");
    const auto value = root.value(QStringLiteral("palettes"));
    const auto entries = version == 2 ? QJsonArray{root} : value.toArray();
    if ((version == 1 && !value.isArray()) || entries.size() > qsizetype(custom_limit))
        throw Fault("Invalid LCD scheme file");
    std::vector<LcdPalette> result;
    for (const auto& item : entries) {
        auto palette = decode_custom(item.toObject());
        if (!valid_custom(palette, result))
            throw Fault("Invalid or duplicate LCD scheme");
        result.push_back(std::move(palette));
    }
    return result;
}
std::vector<LcdPalette> load_palettes(bool builtin) {
    std::vector<LcdPalette> result;
    for (const auto& path : resource_files(QStringLiteral("lcds"), builtin)) {
        try {
            auto entries = decode_bundle(read_resource(path, 64 * 1024));
            // Each independently managed resource contains one scheme.
            if (entries.size() != 1)
                continue;
            auto palette = std::move(entries.front());
            if ((!builtin && QUuid(palette.id).isNull()) || !valid_custom(palette, result))
                continue;
            palette.resource = path;
            result.push_back(std::move(palette));
            if (result.size() >= custom_limit)
                break;
        } catch (const std::exception&) {
            // A malformed hand-installed file cannot prevent valid schemes loading.
        }
    }
    return result;
}
std::vector<LcdPalette> presets() {
    static const auto installed = load_palettes(true);
    auto result = installed;
    for (auto& palette : result)
        palette.name = ui(palette.name.toUtf8().constData());
    if (result.empty() ||
        std::none_of(result.begin(), result.end(), [](const auto& p) { return p.id == green_id; }))
        throw Fault("Missing built-in LCD schemes; reinstall Emu98 data directory");
    return result;
}
QString palette_file(const LcdPalette& p) {
    return QStringLiteral("data:user/lcds/") + QUuid(p.id).toString(QUuid::WithoutBraces) +
           QStringLiteral(".e98lcd");
}
void save_library(const std::vector<LcdPalette>& requested) {
    const auto old = load_palettes(false);
    std::vector<LcdPalette> unique;
    for (auto p : requested) {
        if (QUuid(p.id).isNull() || !valid_custom(p, unique))
            continue;
        const auto found =
            std::find_if(old.begin(), old.end(), [&](const auto& e) { return e.id == p.id; });
        p.resource = found == old.end() ? palette_file(p) : found->resource;
        if (found == old.end() || palette_bytes({*found}) != palette_bytes({p}))
            write_resource(p.resource, palette_bytes({p}));
        unique.push_back(std::move(p));
    }
}
} // namespace

std::vector<LcdPalette> DisplayPreferences::palettes() const {
    auto list = presets();
    for (auto& palette : list)
        if (palette.follow_skin) {
            palette.foreground = skin_foreground;
            palette.background = skin_background;
        }
    list.insert(list.end(), custom.begin(), custom.end());
    return list;
}

LcdPalette DisplayPreferences::current() const {
    const auto list = palettes();
    const auto found = std::find_if(list.begin(), list.end(),
                                    [this](const auto& palette) { return palette.id == selected; });
    auto result = found == list.end()
                      ? *std::find_if(list.begin(), list.end(),
                                      [](const auto& p) { return p.id == green_id; })
                      : *found;
    result.backlit = backlight_enabled;
    return result;
}

bool DisplayPreferences::select(const QString& id) {
    const auto list = palettes();
    if (std::none_of(list.begin(), list.end(),
                     [&id](const auto& palette) { return palette.id == id; }))
        return false;
    selected = id;
    return true;
}

void DisplayPreferences::toggle_backlight() {
    backlight_enabled = !backlight_enabled;
}
QByteArray export_lcd_palettes(const DisplayPreferences& preferences) {
    return palette_bytes(preferences.custom);
}
bool import_lcd_palettes(DisplayPreferences& preferences, const QByteArray& bytes) {
    try {
        auto next = decode_bundle(bytes);
        if (std::any_of(next.begin(), next.end(),
                        [](const auto& p) { return QUuid(p.id).isNull(); }))
            return false;
        preferences.custom = std::move(next);
        if (!preferences.select(preferences.selected))
            (void)preferences.select(green_id);
        return true;
    } catch (const std::exception&) {
        return false;
    }
}
LcdPalette import_lcd_resource(DisplayPreferences& preferences, const QString& path) {
    auto entries = decode_bundle(read_resource(path, 64 * 1024));
    if (entries.size() != 1 || QUuid(entries.front().id).isNull() ||
        !valid_custom(entries.front(), preferences.palettes()) ||
        preferences.custom.size() >= custom_limit)
        throw Fault("Import one unique user LCD scheme per file");
    auto palette = std::move(entries.front());
    palette.resource = import_resource_file(path, QStringLiteral("lcds"));
    preferences.custom.push_back(palette);
    return palette;
}
DisplayPreferences load_display_preferences() {
    DisplayPreferences preferences;
    QSettings settings;
    preferences.custom = load_palettes(false);
    const auto legacy_key = QStringLiteral("display/custom");
    if (settings.contains(legacy_key)) {
        const auto bytes = settings.value(legacy_key).toByteArray();
        QJsonParseError error;
        const auto old = QJsonDocument::fromJson(bytes, &error);
        if (bytes.size() <= 64 * 1024 && error.error == QJsonParseError::NoError && old.isArray()) {
            bool complete = true;
            for (const auto& item : old.array()) {
                auto palette = decode_custom(item.toObject(), true);
                if (std::any_of(preferences.custom.begin(), preferences.custom.end(),
                                [&](const auto& p) { return p.id == palette.id; }))
                    continue;
                if (!QUuid(palette.id).isNull() && valid_custom(palette, preferences.custom) &&
                    preferences.custom.size() < custom_limit) {
                    palette.resource = palette_file(palette);
                    write_resource(palette.resource, palette_bytes({palette}));
                    preferences.custom.push_back(std::move(palette));
                } else
                    complete = false;
            }
            if (complete)
                settings.remove(legacy_key);
        }
    }
    const auto legacy =
        settings.value(QStringLiteral("window/mono"), false).toBool() ? white_id : green_id;
    const auto selected = settings.value(QStringLiteral("display/selected"), legacy).toString();
    if (selected == blue_id) {
        (void)preferences.select(
            settings.value(QStringLiteral("display/unlit"), green_id).toString());
        preferences.backlight_enabled = true;
    } else {
        (void)preferences.select(selected);
        preferences.backlight_enabled =
            settings.value(QStringLiteral("display/backlight"), false).toBool();
    }
    return preferences;
}
void save_display_preferences(const DisplayPreferences& preferences, bool save_custom) {
    QSettings settings;
    settings.setValue(QStringLiteral("display/selected"), preferences.selected);
    settings.setValue(QStringLiteral("display/backlight"), preferences.backlight_enabled);
    settings.remove(QStringLiteral("display/unlit"));
    if (save_custom) {
        save_library(preferences.custom);
        settings.remove(QStringLiteral("display/custom"));
    }
}

QIcon lcd_swatch(const QColor& ink_color, const QColor& paper_color) {
    QPixmap icon(24, 16);
    icon.fill(paper_color);
    QPainter painter(&icon);
    painter.fillRect(4, 4, 16, 8, ink_color);
    painter.setPen(QColor(0, 0, 0, 100));
    painter.drawRect(icon.rect().adjusted(0, 0, -1, -1));
    return QIcon(icon);
}

namespace {
class PalettePreview final : public QLabel {
  public:
    PalettePreview(QWidget* parent, pixels::Filter mode) : QLabel(parent), mode_(mode) {
        setObjectName("lcd-palette-preview");
        setAlignment(Qt::AlignCenter);
        setFrameShape(QFrame::StyledPanel);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    }
    QSize sizeHint() const override {
        return QSize(386, 194);
    }
    QSize minimumSizeHint() const override {
        return QSize(130, 66);
    }
    void set_lcd(const QImage& image) {
        lcd_ = image;
        refresh();
    }

  protected:
    void resizeEvent(QResizeEvent* event) override {
        QLabel::resizeEvent(event);
        refresh();
    }
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
    bool event(QEvent* event) override {
        const bool handled = QLabel::event(event);
        if (event->type() == QEvent::DevicePixelRatioChange)
            refresh();
        return handled;
    }
#endif
  private:
    void refresh() {
        if (lcd_.isNull())
            return;
        const auto size = lcd_.size().scaled(contentsRect().size(), Qt::KeepAspectRatio);
        if (!size.isEmpty())
            setPixmap(pixels::preview(lcd_, size, devicePixelRatioF(), mode_));
    }
    QImage lcd_;
    pixels::Filter mode_;
};
} // namespace

bool manage_display_palettes(QWidget* parent, DisplayPreferences& preferences,
                             const std::array<std::uint8_t, 1024>& frame, pixels::Filter mode) {
    auto staged = preferences;
    QDialog dialog(parent);
    dialog.setObjectName(QStringLiteral("lcd-palette-dialog"));
    dialog.setWindowTitle(ui("LCD color schemes"));
    auto* layout = new QVBoxLayout(&dialog);
    auto* content = new QHBoxLayout;
    layout->addLayout(content, 1);
    auto* library = new QVBoxLayout;
    content->addLayout(library);
    auto* choices = new QListWidget(&dialog);
    choices->setObjectName(QStringLiteral("lcd-palette-list"));
    choices->setMinimumWidth(190);
    choices->setAlternatingRowColors(true);
    library->addWidget(choices, 1);
    auto* operations = new QHBoxLayout;
    auto* create = new QPushButton(ui("New…"), &dialog);
    create->setObjectName(QStringLiteral("lcd-palette-create"));
    auto* rename = new QPushButton(ui("Rename…"), &dialog);
    auto* save_as = new QPushButton(ui("Save as…"), &dialog);
    save_as->setObjectName(QStringLiteral("lcd-palette-save-as"));
    auto* remove = new QPushButton(ui("Delete"), &dialog);
    operations->addWidget(create);
    operations->addWidget(rename);
    operations->addWidget(save_as);
    operations->addWidget(remove);
    library->addLayout(operations);
    auto* transfer = new QHBoxLayout;
    auto* import = new QPushButton(ui("Import…"), &dialog);
    auto* directory = new QPushButton(ui("Open color schemes directory"), &dialog);
    transfer->addWidget(import);
    transfer->addWidget(directory);
    library->addLayout(transfer);
    auto* details = new QVBoxLayout;
    content->addLayout(details, 1);
    auto* preview_group = new QGroupBox(ui("Preview"), &dialog);
    auto* preview_layout = new QVBoxLayout(preview_group);
    auto* preview = new PalettePreview(preview_group, mode);
    preview_layout->addWidget(preview);
    details->addWidget(preview_group, 1);
    auto* colors = new QFormLayout;
    auto* foreground = new QPushButton(&dialog);
    auto* background = new QPushButton(&dialog);
    auto* light = new QPushButton(&dialog);
    light->setObjectName(QStringLiteral("lcd-backlight-color"));
    auto* light_preview = new QCheckBox(ui("Backlight"), &dialog);
    light_preview->setChecked(staged.backlight_enabled);
    foreground->setObjectName(QStringLiteral("lcd-foreground-color"));
    background->setObjectName(QStringLiteral("lcd-background-color"));
    colors->addRow(ui("Foreground…"), foreground);
    colors->addRow(ui("Background…"), background);
    colors->addRow(ui("Backlight color"), light);
    colors->addRow(light_preview);
    details->addLayout(colors);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    buttons->button(QDialogButtonBox::Ok)->setText(ui("Apply"));
    buttons->button(QDialogButtonBox::Cancel)->setText(ui("Close"));
    layout->addWidget(buttons);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    const auto custom = [&staged] {
        return std::find_if(staged.custom.begin(), staged.custom.end(),
                            [&staged](const auto& p) { return p.id == staged.selected; });
    };
    const auto update_preview = [&] {
        const auto palette = staged.current();
        QImage lcd(128, 64, QImage::Format_RGB32);
        for (int y = 0; y < 64; ++y)
            for (int x = 0; x < 128; ++x) {
                const bool on = (frame[std::size_t(y * 16 + x / 8)] & (128u >> (x % 8))) != 0;
                lcd.setPixel(x, y,
                             on ? palette.foreground.rgb()
                                : (palette.backlit ? palette.backlight : palette.background).rgb());
            }
        preview->set_lcd(lcd);
        foreground->setText(palette.foreground.name().toUpper());
        foreground->setIcon(lcd_swatch(palette.foreground, palette.foreground));
        background->setText(palette.background.name().toUpper());
        background->setIcon(lcd_swatch(palette.background, palette.background));
        light->setText(palette.backlight.name().toUpper());
        light->setIcon(lcd_swatch(palette.backlight, palette.backlight));
        if (auto* item = choices->currentItem())
            item->setIcon(lcd_swatch(palette.foreground, palette.background));
        const bool editable = custom() != staged.custom.end();
        foreground->setEnabled(editable);
        background->setEnabled(editable);
        light->setEnabled(editable);
        import->setEnabled(staged.custom.size() < custom_limit);
        rename->setEnabled(editable);
        remove->setEnabled(editable);
        create->setEnabled(staged.custom.size() < custom_limit);
        save_as->setEnabled(create->isEnabled());
    };
    const auto rebuild = [&] {
        choices->blockSignals(true);
        choices->clear();
        const auto header = [&](const QString& title) {
            auto* group = new QListWidgetItem(title, choices);
            group->setFlags(Qt::NoItemFlags);
            auto font = group->font();
            font.setBold(true);
            group->setFont(font);
        };
        header(ui("Built-in"));
        bool users = false;
        for (const auto& palette : staged.palettes()) {
            if (!users && std::any_of(staged.custom.begin(), staged.custom.end(),
                                      [&](const auto& p) { return p.id == palette.id; })) {
                header(ui("User"));
                users = true;
            }
            auto* item = new QListWidgetItem(lcd_swatch(palette.foreground, palette.background),
                                             palette.name, choices);
            item->setData(Qt::UserRole, palette.id);
            if (palette.id == staged.selected)
                choices->setCurrentItem(item);
        }
        if (!users)
            header(ui("User"));
        choices->blockSignals(false);
        update_preview();
    };
    QObject::connect(choices, &QListWidget::currentItemChanged, &dialog,
                     [&](QListWidgetItem* item, QListWidgetItem*) {
                         if (item && staged.select(item->data(Qt::UserRole).toString())) {
                             update_preview();
                         }
                     });
    const auto change_color = [&](int channel) {
        const auto found = custom();
        if (found == staged.custom.end())
            return;
        auto& target = channel == 0   ? found->foreground
                       : channel == 1 ? found->background
                                      : found->backlight;
        const auto original = target;
        QColorDialog picker(original, &dialog);
        picker.setOption(QColorDialog::DontUseNativeDialog);
        picker.setWindowTitle(ui("Select LCD color"));
        picker.setObjectName(QStringLiteral("lcd-color-picker"));
        QObject::connect(&picker, &QColorDialog::currentColorChanged, &dialog,
                         [&](const QColor& color) {
                             target = color;
                             update_preview();
                         });
        if (picker.exec() != QDialog::Accepted) {
            target = original;
            update_preview();
            return;
        }
        const auto color = picker.selectedColor();
        target = original;
        update_preview();
        if ((channel == 0 && (color == found->background || color == found->backlight)) ||
            (channel != 0 && color == found->foreground)) {
            QMessageBox::warning(&dialog, ui("Invalid color scheme"),
                                 ui("Foreground must differ from both background and backlight."));
            return;
        }
        target = color;
        update_preview();
    };
    QObject::connect(foreground, &QPushButton::clicked, &dialog, [&] { change_color(0); });
    QObject::connect(background, &QPushButton::clicked, &dialog, [&] { change_color(1); });
    QObject::connect(light, &QPushButton::clicked, &dialog, [&] { change_color(2); });
    QObject::connect(light_preview, &QCheckBox::toggled, &dialog, [&](bool enabled) {
        staged.backlight_enabled = enabled;
        update_preview();
    });
    QObject::connect(directory, &QPushButton::clicked, &dialog, [&] {
        try {
            open_resource_directory(QStringLiteral("lcds"));
        } catch (const std::exception& e) {
            QMessageBox::warning(&dialog, ui("LCD color schemes"), localized_error(e.what()));
        }
    });
    QObject::connect(import, &QPushButton::clicked, &dialog, [&] {
        const auto paths = QFileDialog::getOpenFileNames(
            &dialog, ui("Import…"), file_dialog_directory(), ui("Emu98 LCD schemes (*.e98lcd)"));
        for (const auto& path : paths) {
            try {
                const auto palette = import_lcd_resource(staged, path);
                (void)staged.select(palette.id);
            } catch (const std::exception& e) {
                QMessageBox::warning(&dialog, ui("Invalid color scheme"),
                                     localized_error(e.what()));
            }
        }
        rebuild();
    });
    const auto name_for = [&](const QString& initial, const QString& except) {
        bool accepted = false;
        const auto all = staged.palettes();
        return input_name(&dialog, ui("Color scheme name"), ui("Name"), initial, &accepted,
                          [&](const QString& value) {
                              const auto name = value.trimmed();
                              const bool invalid =
                                  name.size() > 64 ||
                                  std::any_of(all.begin(), all.end(), [&](const auto& p) {
                                      return p.id != except &&
                                             p.name.compare(name, Qt::CaseInsensitive) == 0;
                                  });
                              return invalid ? ui("Use a unique name of 1-64 characters.")
                                             : QString{};
                          })
            .trimmed();
    };
    const auto add_scheme = [&](bool copy) {
        if (staged.custom.size() >= custom_limit)
            return;
        auto palette = copy ? staged.current() : DisplayPreferences{}.current();
        QString initial;
        if (copy) {
            QStringList names;
            for (const auto& entry : staged.palettes())
                names.append(entry.name);
            initial = copy_title(palette.name, names, 64);
        }
        const auto name = name_for(initial, {});
        if (name.isEmpty())
            return;
        palette.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        palette.name = name;
        palette.backlit = false;
        palette.follow_skin = false;
        palette.resource.clear();
        if (palette.foreground == palette.backlight)
            palette.backlight = palette.background;
        try {
            palette.resource = new_resource_path(QStringLiteral("lcds"), name);
            write_resource(palette.resource, palette_bytes({palette}));
            staged.custom.push_back(palette);
            (void)staged.select(palette.id);
            rebuild();
        } catch (const std::exception& e) {
            QMessageBox::warning(&dialog, ui("Invalid color scheme"), localized_error(e.what()));
        }
    };
    QObject::connect(create, &QPushButton::clicked, &dialog, [&] { add_scheme(false); });
    QObject::connect(save_as, &QPushButton::clicked, &dialog, [&] { add_scheme(true); });
    QObject::connect(rename, &QPushButton::clicked, &dialog, [&] {
        const auto found = custom();
        if (found == staged.custom.end())
            return;
        const auto name = name_for(found->name, found->id);
        if (!name.isEmpty()) {
            try {
                // Rename metadata only; other unapplied color edits stay staged.
                auto stored = decode_bundle(read_resource(found->resource, 64 * 1024)).front();
                stored.name = name;
                write_resource(found->resource, palette_bytes({stored}));
                found->name = name;
                rebuild();
            } catch (const std::exception& e) {
                QMessageBox::warning(&dialog, ui("Invalid color scheme"),
                                     localized_error(e.what()));
            }
        }
    });
    QObject::connect(remove, &QPushButton::clicked, &dialog, [&] {
        const auto found = custom();
        if (found == staged.custom.end())
            return;
        if (QMessageBox::question(&dialog, ui("Delete"), ui("Delete %1?").arg(found->name),
                                  QMessageBox::Yes | QMessageBox::No,
                                  QMessageBox::No) != QMessageBox::Yes)
            return;
        try {
            trash_resource(found->resource);
        } catch (const std::exception& e) {
            QMessageBox::warning(&dialog, ui("Invalid color scheme"), localized_error(e.what()));
            return;
        }
        staged.custom.erase(found);
        (void)staged.select(green_id);
        rebuild();
    });
    rebuild();
    size_desktop_window(dialog, {565, 355}, dialog.sizeHint());
    if (dialog.exec() != QDialog::Accepted)
        return false;
    preferences = std::move(staged);
    return true;
}
} // namespace emu98::desktop
