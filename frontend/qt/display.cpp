#include "display.hpp"
#include "localization.hpp"

#include <QColorDialog>
#include <QListWidget>
#include <QFormLayout>
#include <QGroupBox>
#include <QDialogButtonBox>
#include <QPainter>
#include <QPixmap>
#include <QIcon>
#include <QFrame>
#include <QLinearGradient>
#include <QRadialGradient>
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

std::vector<LcdPalette> presets() {
    return {{green_id, ui("Classic green"), QColor(22, 30, 22), QColor(211, 220, 196)},
            {white_id, ui("Paper white"), Qt::black, Qt::white},
            {blue_id, ui("Blue backlight"), Qt::black, QColor(165, 213, 250), true},
            {skin_id, ui("Skin colors"), Qt::black, Qt::white}};
}

bool valid_custom(const LcdPalette& palette, const std::vector<LcdPalette>& existing) {
    return !QUuid(palette.id).isNull() && !palette.name.trimmed().isEmpty() &&
           palette.name.size() <= 64 && palette.foreground.isValid() &&
           palette.background.isValid() && palette.foreground.alpha() == 255 &&
           palette.background.alpha() == 255 && palette.foreground != palette.background &&
           std::none_of(existing.begin(), existing.end(), [&palette](const auto& other) {
               return palette.id == other.id ||
                      palette.name.compare(other.name, Qt::CaseInsensitive) == 0;
           });
}
} // namespace

std::vector<LcdPalette> DisplayPreferences::palettes() const {
    auto list = presets();
    list.back().foreground = skin_foreground;
    list.back().background = skin_background;
    list.insert(list.end(), custom.begin(), custom.end());
    return list;
}

LcdPalette DisplayPreferences::current() const {
    const auto list = palettes();
    const auto found = std::find_if(list.begin(), list.end(),
                                    [this](const auto& palette) { return palette.id == selected; });
    return found == list.end() ? list.front() : *found;
}

bool DisplayPreferences::select(const QString& id) {
    const auto list = palettes();
    if (std::none_of(list.begin(), list.end(),
                     [&id](const auto& palette) { return palette.id == id; }))
        return false;
    selected = id;
    if (id != blue_id)
        unlit = id;
    return true;
}

void DisplayPreferences::toggle_backlight() {
    if (selected == blue_id) {
        if (unlit == blue_id || !select(unlit))
            (void)select(green_id);
    } else {
        (void)select(blue_id);
    }
}

DisplayPreferences load_display_preferences() {
    DisplayPreferences preferences;
    const QSettings settings;
    const auto json = settings.value(QStringLiteral("display/custom")).toByteArray();
    if (json.size() <= 64 * 1024) {
        const auto saved = QJsonDocument::fromJson(json).array();
        for (const auto& item : saved) {
            const auto object = item.toObject();
            LcdPalette palette{object.value(QStringLiteral("id")).toString(),
                               object.value(QStringLiteral("name")).toString(),
                               QColor(object.value(QStringLiteral("fg")).toString()),
                               QColor(object.value(QStringLiteral("bg")).toString())};
            if (valid_custom(palette, preferences.custom))
                preferences.custom.push_back(std::move(palette));
            if (preferences.custom.size() >= custom_limit)
                break;
        }
    }
    const auto unlit = settings.value(QStringLiteral("display/unlit"), green_id).toString();
    if (unlit != blue_id)
        (void)preferences.select(unlit);
    const auto legacy =
        settings.value(QStringLiteral("window/mono"), false).toBool() ? white_id : green_id;
    (void)preferences.select(settings.value(QStringLiteral("display/selected"), legacy).toString());
    return preferences;
}

void save_display_preferences(const DisplayPreferences& preferences, bool save_custom) {
    QSettings settings;
    settings.setValue(QStringLiteral("display/selected"), preferences.selected);
    settings.setValue(QStringLiteral("display/unlit"), preferences.unlit);
    if (!save_custom)
        return;
    QJsonArray entries;
    for (const auto& palette : preferences.custom) {
        entries.append(QJsonObject{{QStringLiteral("id"), palette.id},
                                   {QStringLiteral("name"), palette.name},
                                   {QStringLiteral("fg"), palette.foreground.name()},
                                   {QStringLiteral("bg"), palette.background.name()}});
    }
    settings.setValue(QStringLiteral("display/custom"),
                      QJsonDocument(entries).toJson(QJsonDocument::Compact));
}

bool manage_display_palettes(QWidget* parent, DisplayPreferences& preferences,
                             const std::array<std::uint8_t, 1024>& frame) {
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
    auto* rename = new QPushButton(ui("Rename…"), &dialog);
    auto* remove = new QPushButton(ui("Delete"), &dialog);
    operations->addWidget(create);
    operations->addWidget(rename);
    operations->addWidget(remove);
    library->addLayout(operations);
    auto* details = new QVBoxLayout;
    content->addLayout(details, 1);
    auto* preview_group = new QGroupBox(ui("Preview"), &dialog);
    auto* preview_layout = new QVBoxLayout(preview_group);
    auto* preview = new QLabel(preview_group);
    preview->setObjectName(QStringLiteral("lcd-palette-preview"));
    preview->setAlignment(Qt::AlignCenter);
    preview->setFrameShape(QFrame::StyledPanel);
    preview_layout->addWidget(preview);
    details->addWidget(preview_group);
    auto* colors = new QFormLayout;
    auto* foreground = new QPushButton(&dialog);
    auto* background = new QPushButton(&dialog);
    foreground->setObjectName(QStringLiteral("lcd-foreground-color"));
    background->setObjectName(QStringLiteral("lcd-background-color"));
    colors->addRow(ui("Foreground…"), foreground);
    colors->addRow(ui("Background…"), background);
    details->addLayout(colors);
    details->addStretch();
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    buttons->button(QDialogButtonBox::Ok)->setText(ui("OK"));
    buttons->button(QDialogButtonBox::Cancel)->setText(ui("Cancel"));
    layout->addWidget(buttons);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    const auto swatch = [](const QColor& ink_color, const QColor& paper_color) {
        QPixmap icon(24, 16);
        icon.fill(paper_color);
        QPainter painter(&icon);
        painter.fillRect(4, 4, 16, 8, ink_color);
        painter.setPen(QColor(0, 0, 0, 100));
        painter.drawRect(icon.rect().adjusted(0, 0, -1, -1));
        return QIcon(icon);
    };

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
                lcd.setPixel(x, y, on ? palette.foreground.rgb() : palette.background.rgb());
            }
        // Fixed integral magnification retains the LCD's native pixel edges.
        preview->setPixmap(QPixmap::fromImage(
            lcd.scaled(384, 192, Qt::IgnoreAspectRatio, Qt::FastTransformation)));
        foreground->setText(palette.foreground.name().toUpper());
        foreground->setIcon(swatch(palette.foreground, palette.foreground));
        background->setText(palette.background.name().toUpper());
        background->setIcon(swatch(palette.background, palette.background));
        if (auto* item = choices->currentItem())
            item->setIcon(swatch(palette.foreground, palette.background));
        const bool editable = custom() != staged.custom.end();
        foreground->setEnabled(editable);
        background->setEnabled(editable);
        rename->setEnabled(editable);
        remove->setEnabled(editable);
        create->setEnabled(staged.custom.size() < custom_limit);
    };
    const auto rebuild = [&] {
        choices->blockSignals(true);
        choices->clear();
        for (const auto& palette : staged.palettes()) {
            auto* item = new QListWidgetItem(swatch(palette.foreground, palette.background),
                                             palette.name, choices);
            item->setData(Qt::UserRole, palette.id);
            if (palette.id == staged.selected)
                choices->setCurrentItem(item);
        }
        choices->blockSignals(false);
        update_preview();
    };
    QObject::connect(choices, &QListWidget::currentItemChanged, &dialog,
                     [&](QListWidgetItem* item, QListWidgetItem*) {
                         if (item) {
                             (void)staged.select(item->data(Qt::UserRole).toString());
                             update_preview();
                         }
                     });
    const auto change_color = [&](bool fg) {
        const auto found = custom();
        if (found == staged.custom.end())
            return;
        const auto color = QColorDialog::getColor(fg ? found->foreground : found->background,
                                                  &dialog, ui("Select LCD color"));
        if (!color.isValid())
            return;
        if (color == (fg ? found->background : found->foreground)) {
            QMessageBox::warning(&dialog, ui("Invalid color scheme"),
                                 ui("Foreground and background must differ."));
            return;
        }
        if (fg)
            found->foreground.setRgba(color.rgba());
        else
            found->background.setRgba(color.rgba());
        update_preview();
    };
    QObject::connect(foreground, &QPushButton::clicked, &dialog, [&] { change_color(true); });
    QObject::connect(background, &QPushButton::clicked, &dialog, [&] { change_color(false); });
    const auto name_for = [&](const QString& initial, const QString& except) {
        bool accepted = false;
        auto name = QInputDialog::getText(&dialog, ui("Color scheme name"), ui("Name"),
                                          QLineEdit::Normal, initial, &accepted)
                        .trimmed();
        if (!accepted)
            return QString{};
        const auto all = staged.palettes();
        if (name.isEmpty() || name.size() > 64 ||
            std::any_of(all.begin(), all.end(), [&](const auto& p) {
                return p.id != except && p.name.compare(name, Qt::CaseInsensitive) == 0;
            })) {
            QMessageBox::warning(&dialog, ui("Invalid color scheme"),
                                 ui("Use a unique name of 1–64 characters."));
            return QString{};
        }
        return name;
    };
    QObject::connect(create, &QPushButton::clicked, &dialog, [&] {
        if (staged.custom.size() >= custom_limit)
            return;
        const auto name = name_for({}, {});
        if (name.isEmpty())
            return;
        auto palette = staged.current();
        palette.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        palette.name = name;
        palette.backlit = false;
        staged.custom.push_back(palette);
        (void)staged.select(palette.id);
        rebuild();
    });
    QObject::connect(rename, &QPushButton::clicked, &dialog, [&] {
        const auto found = custom();
        if (found == staged.custom.end())
            return;
        const auto name = name_for(found->name, found->id);
        if (!name.isEmpty()) {
            found->name = name;
            rebuild();
        }
    });
    QObject::connect(remove, &QPushButton::clicked, &dialog, [&] {
        const auto found = custom();
        if (found == staged.custom.end())
            return;
        staged.custom.erase(found);
        (void)staged.select(green_id);
        rebuild();
    });
    rebuild();
    if (dialog.exec() != QDialog::Accepted)
        return false;
    preferences = std::move(staged);
    return true;
}
} // namespace emu98::desktop
