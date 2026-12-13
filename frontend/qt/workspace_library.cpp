#include "workbench.hpp"
#include "debug_workspace.hpp"
#include "faceplate.hpp"
#include "localization.hpp"
#include "skin.hpp"
#include "resource_library.hpp"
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
#include <QSignalBlocker>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QStatusBar>
#include <QStyle>
#include <QToolBar>
#include <QApplication>
#include <QLayout>
#include <QFrame>
#include <QTreeWidget>
#include <QPlainTextEdit>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>
#include <QVBoxLayout>

#include <algorithm>
#include <array>

namespace emu98::desktop {
namespace {
constexpr int library_limit = 64;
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
                     LcdPalette colors) {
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
        auto* display = new QLabel(&face);
        display->setPixmap(QPixmap::fromImage(lcd));
        display->setScaledContents(true);
        face.attach_lcd(display);
        face.resize(face.sizeHint());
        return face.grab().scaled(320, 490, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }
    QWidget face;
    face.setObjectName(QStringLiteral("calculator-body"));
    face.setStyleSheet(skin.stylesheet);
    auto* body = new QVBoxLayout(&face);
    auto* display = new QLabel(&face);
    display->setPixmap(QPixmap::fromImage(lcd.scaled(256, 128)));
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
    return face.grab().scaled(320, 490, Qt::KeepAspectRatio, Qt::SmoothTransformation);
}
QString save_skin_resource(const QByteArray& bytes) {
    (void)parse_skin(bytes);
    const auto id =
        QString::fromLatin1(QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex());
    const auto reference = QStringLiteral("data:user/skins/") + id + QStringLiteral(".e98skin");
    write_resource(reference, bytes);
    return reference;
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
    while (result.size() > library_limit)
        result.removeLast();
    return result;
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
QString new_layout_reference() {
    return QStringLiteral("data:user/layouts/") +
           QUuid::createUuid().toString(QUuid::WithoutBraces) + QStringLiteral(".e98layout");
}
std::vector<LayoutEntry> layouts() {
    QSettings settings;
    std::vector<LayoutEntry> result;
    const auto append = [&](LayoutEntry item) {
        if (!valid_layout(item) || result.size() >= 32 ||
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
void save_layouts(std::vector<LayoutEntry>& library) {
    for (auto& item : library) {
        if (item.resource.isEmpty())
            item.resource = new_layout_reference();
        if (!valid_layout(item))
            throw Fault("Invalid saved layout");
    }
    const auto old = layouts();
    for (const auto& item : library)
        write_resource(item.resource, layout_bytes(item));
    for (const auto& item : old)
        if (std::none_of(library.begin(), library.end(),
                         [&](const auto& e) { return e.resource == item.resource; }))
            if (!QFile::remove(resource_path(item.resource)))
                throw Fault("Cannot remove saved layout file");
}
std::vector<LayoutEntry> builtin_layouts() {
    std::vector<LayoutEntry> result;
    for (const auto& path : resource_files(QStringLiteral("layouts"), true)) {
        try {
            result.push_back(read_layout(path));
        } catch (const std::exception&) {
        }
    }
    return result;
}
// Let Qt lay out a disposable workbench using the real platform's dock and
// tab styles. The preview never reparents or resizes the running calculator.
QPixmap recipe_preview(const LayoutRecipe& recipe, const QMainWindow& window,
                       const QPixmap& calculator) {
    QMainWindow preview;
    preview.setAttribute(Qt::WA_DontShowOnScreen);
    preview.setAttribute(Qt::WA_ShowWithoutActivating);
    preview.setDockNestingEnabled(true);
    preview.setPalette(window.palette());
    preview.setFont(window.font());
    for (const auto* action : window.menuBar()->actions())
        preview.menuBar()->addMenu(action->text());
    auto* tools = preview.addToolBar(QStringLiteral("Preview"));
    for (auto icon : {QStyle::SP_DialogOpenButton, QStyle::SP_MediaPlay, QStyle::SP_MediaStop,
                      QStyle::SP_FileDialogDetailedView})
        tools->addAction(preview.style()->standardIcon(icon), QString{});
    preview.statusBar()->showMessage(QStringLiteral("Emu98"));
    auto* center = new QLabel(&preview);
    center->setAlignment(Qt::AlignCenter);
    center->setMinimumSize(200, 260);
    center->setPixmap(calculator.scaled(260, 520, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    preview.setCentralWidget(center);
    const auto make_dock = [&](const QString& name) {
        const auto* original = window.findChild<QDockWidget*>(name);
        auto* dock = new QDockWidget(original ? original->windowTitle() : name, &preview);
        dock->setObjectName(name);
        // Neutral content with native input, list, frame and selection chrome.
        // Do not use a screenshot of potentially private guest/debug state.
        auto* body = new QWidget(dock);
        auto* column = new QVBoxLayout(body);
        column->setContentsMargins(6, 6, 6, 6);
        auto* line = new QLineEdit(body);
        line->setReadOnly(true);
        column->addWidget(line);
        auto* list = new QListWidget(body);
        list->setAlternatingRowColors(true);
        for (int i = 0; i < 9; ++i) {
            auto* item = new QListWidgetItem(list);
            item->setSizeHint(QSize(0, 20));
            auto* row = new QWidget(list);
            auto* layout = new QHBoxLayout(row);
            layout->setContentsMargins(6, 5, 6, 5);
            auto* rule = new QFrame(row);
            rule->setAutoFillBackground(true);
            auto palette = rule->palette();
            palette.setColor(QPalette::Window, palette.color(QPalette::Midlight));
            rule->setPalette(palette);
            rule->setFixedHeight(4);
            layout->addWidget(rule, i % 3 == 1 ? 2 : 3);
            layout->addStretch(1);
            list->setItemWidget(item, row);
        }
        column->addWidget(list, 1);
        dock->setWidget(body);
        return dock;
    };
    QList<QDockWidget*> sides, edges;
    QList<int> widths, heights;
    for (const auto& area : recipe.areas) {
        const bool side =
            area.side == Qt::LeftDockWidgetArea || area.side == Qt::RightDockWidgetArea;
        QList<QDockWidget*> anchors;
        QList<int> extents;
        for (const auto& group : area.groups) {
            auto* anchor = make_dock(group.docks.front());
            preview.addDockWidget(area.side, anchor);
            if (!anchors.isEmpty())
                preview.splitDockWidget(anchors.back(), anchor,
                                        side ? Qt::Vertical : Qt::Horizontal);
            anchors.append(anchor);
            extents.append(group.extent ? group.extent : 300);
        }
        for (std::size_t index = 0; index < area.groups.size(); ++index) {
            const auto& group = area.groups.at(index);
            for (qsizetype i = 1; i < group.docks.size(); ++i) {
                auto* dock = make_dock(group.docks.at(i));
                preview.addDockWidget(area.side, dock);
                preview.tabifyDockWidget(anchors.at(qsizetype(index)), dock);
            }
            anchors.at(qsizetype(index))->raise();
        }
        if (anchors.size() > 1)
            preview.resizeDocks(anchors, extents, side ? Qt::Vertical : Qt::Horizontal);
        const int extent =
            area.reserve
                ? std::clamp((side ? recipe.window.width() : recipe.window.height()) - area.reserve,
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
    preview.resize(recipe.window);
    preview.show();
    preview.layout()->activate();
    if (!sides.empty())
        preview.resizeDocks(sides, widths, Qt::Horizontal);
    if (!edges.empty())
        preview.resizeDocks(edges, heights, Qt::Vertical);
    preview.layout()->activate();
    return preview.grab().scaled(580, 360, Qt::KeepAspectRatio, Qt::SmoothTransformation);
}
} // namespace

void migrate_workspace_resources() {
    (void)skin_library();
    (void)layouts();
}

void CalculatorWindow::manage_skins() {
    if (storage_dialog_active_ || import_future_)
        return;
    release_inputs();
    auto library = skin_library();
    // Include the legacy externally selected skin without silently moving it.
    if (!skin_path_.startsWith(QStringLiteral(":")) &&
        !skin_path_.startsWith(QStringLiteral("builtin:")) &&
        !skin_path_.startsWith(QStringLiteral("data:built-in/")) && !library.contains(skin_path_) &&
        library.size() < library_limit)
        library.push_back(skin_path_);
    QDialog dialog(this);
    dialog.setWindowTitle(ui("Manage skins…"));
    dialog.setObjectName(QStringLiteral("skin-manager"));
    dialog.resize(680, 610);
    auto* outer = new QVBoxLayout(&dialog);
    auto* content = new QHBoxLayout;
    outer->addLayout(content, 1);
    auto* left = new QVBoxLayout;
    content->addLayout(left, 1);
    auto* choices = new QListWidget(&dialog);
    choices->setObjectName(QStringLiteral("skin-manager-list"));
    choices->setMinimumWidth(245);
    left->addWidget(choices, 1);
    auto* operations = new QHBoxLayout;
    auto* import_button = new QPushButton(ui("Import…"), &dialog);
    auto* remove_button = new QPushButton(ui("Remove from library"), &dialog);
    operations->addWidget(import_button);
    operations->addWidget(remove_button);
    left->addLayout(operations);
    auto* detail = new QVBoxLayout;
    content->addLayout(detail, 1);
    auto* title = new QLabel(&dialog);
    title->setTextFormat(Qt::PlainText);
    title->setWordWrap(true);
    detail->addWidget(title);
    auto* preview = new QLabel(&dialog);
    preview->setObjectName(QStringLiteral("skin-manager-preview"));
    preview->setAlignment(Qt::AlignCenter);
    preview->setMinimumSize(310, 460);
    detail->addWidget(preview, 1);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    outer->addWidget(buttons);
    buttons->button(QDialogButtonBox::Ok)->setText(ui("OK"));
    buttons->button(QDialogButtonBox::Cancel)->setText(ui("Cancel"));
    const auto refresh = [&] {
        const auto path = selected_id(*choices);
        remove_button->setEnabled(library.contains(path));
        import_button->setEnabled(library.size() < library_limit);
        buttons->button(QDialogButtonBox::Ok)->setEnabled(false);
        preview->clear();
        try {
            const auto skin = load_skin(path);
            title->setText(skin.name);
            preview->setPixmap(skin_preview(skin, observation().lcd, display_.current()));
            const auto profile = observation().profile.id;
            const bool compatible =
                skin.shared_keymap ||
                skin.profile == QString::fromLatin1(profile.data(), qsizetype(profile.size()));
            buttons->button(QDialogButtonBox::Ok)->setEnabled(compatible);
            if (!compatible)
                title->setText(skin.name + QStringLiteral("\n") +
                               ui("Skin does not match the machine profile"));
        } catch (const std::exception& error) {
            title->setText(QString::fromUtf8(error.what()));
        }
    };
    const auto rebuild = [&](const QString& selected) {
        const QSignalBlocker block(choices);
        choices->clear();
        for (const auto generation : {CpuArchitecture::sh3, CpuArchitecture::sh4a}) {
            heading(*choices, ui("Built-in") + QStringLiteral(" - ") +
                                  (generation == CpuArchitecture::sh3 ? QStringLiteral("SH3")
                                                                      : QStringLiteral("SH4A")));
            for (const auto& skin : builtin_skins()) {
                if (skin.generation != generation)
                    continue;
                const auto path = QString::fromLatin1(skin.path);
                auto* item = entry(*choices, QString::fromLatin1(skin.name), path);
                if (selected == path)
                    choices->setCurrentItem(item);
            }
        }
        heading(*choices, ui("User"));
        for (const auto& path : library) {
            QString name = QFileInfo(path).fileName();
            try {
                name = load_skin(path).name;
            } catch (const std::exception&) {
            }
            auto* item = entry(*choices, name, path);
            if (path == selected)
                choices->setCurrentItem(item);
        }
        if (!choices->currentItem() && choices->count() > 1)
            choices->setCurrentRow(1);
        refresh();
    };
    connect(choices, &QListWidget::currentItemChanged, &dialog, refresh);
    connect(import_button, &QPushButton::clicked, &dialog, [&] {
        const auto path =
            QFileDialog::getOpenFileName(&dialog, ui("Import…"), {}, ui("Emu98 skin (*.e98skin)"));
        if (path.isEmpty())
            return;
        try {
            QFile file(path);
            if (!file.open(QIODevice::ReadOnly) || file.size() <= 0 || file.size() > skin_limit)
                throw Fault("Cannot read skin file");
            const auto bytes = file.read(skin_limit + 1);
            (void)parse_skin(bytes);
            const auto stored = save_skin_resource(bytes);
            if (!library.contains(stored))
                library.push_back(stored);
            rebuild(stored);
        } catch (const std::exception& error) {
            QMessageBox::warning(&dialog, ui("Skin refused"), QString::fromUtf8(error.what()));
        }
    });
    connect(remove_button, &QPushButton::clicked, &dialog, [&] {
        const auto selected = selected_id(*choices);
        if (!choices->currentItem() || selected.isEmpty() ||
            QMessageBox::question(
                &dialog, ui("Delete"), ui("Delete %1?").arg(choices->currentItem()->text()),
                QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
            return;
        if (selected.startsWith(QStringLiteral("data:user/skins/"))) {
            // Delete only our managed copy, never an externally supplied original.
            if (!QFile::remove(resource_path(selected))) {
                QMessageBox::warning(&dialog, ui("Skin refused"),
                                     ui("Could not remove resource file"));
                return;
            }
            library.removeAll(selected);
        } else {
            auto legacy = QSettings().value(QStringLiteral("skins/library")).toStringList();
            legacy.removeAll(selected);
            QSettings().setValue(QStringLiteral("skins/library"), legacy);
            library.removeAll(selected);
        }
        rebuild(QString::fromLatin1(default_skin_path));
    });
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    rebuild(skin_path_);
    if (dialog.exec() == QDialog::Accepted) {
        try {
            select_manual_skin(selected_id(*choices));
            update_skin_checks();
        } catch (const std::exception& error) {
            QMessageBox::warning(this, ui("Skin refused"), QString::fromUtf8(error.what()));
        }
    }
}

bool CalculatorWindow::apply_saved_layout(const QByteArray& state, const QByteArray& geometry,
                                          bool split, const QVariantList& extra_views) {
    if (storage_dialog_active_ || import_future_)
        return false;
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
    const QSize available =
        screen()->availableGeometry().size() - (frameGeometry().size() - size());
    const auto& recipe = layout_variant(recipes, available);
    // Resolve all referenced docks before altering the existing workspace.
    for (const auto& area : recipe.areas)
        for (const auto& group : area.groups)
            for (const auto& name : group.docks)
                if (!findChild<QDockWidget*>(name))
                    return false;
    set_split_display(false);
    storage_dock_->hide();
    if (debug_workspace_)
        debug_workspace_->hide_all();
    for (const auto& area : recipe.areas)
        for (const auto& group : area.groups)
            for (const auto& name : group.docks) {
                auto* dock = findChild<QDockWidget*>(name);
                removeDockWidget(dock);
                dock->setFloating(false);
            }
    QList<QDockWidget*> horizontal, vertical;
    QList<int> widths, heights;
    for (const auto& area : recipe.areas) {
        const bool side =
            area.side == Qt::LeftDockWidgetArea || area.side == Qt::RightDockWidgetArea;
        QDockWidget* previous = nullptr;
        for (const auto& group : area.groups) {
            auto* anchor = findChild<QDockWidget*>(group.docks.front());
            addDockWidget(area.side, anchor);
            if (previous)
                splitDockWidget(previous, anchor, side ? Qt::Vertical : Qt::Horizontal);
            previous = anchor;
            anchor->show();
        }
        // Establish the split geometry before tabifying the groups. Qt treats
        // splitDockWidget on an existing tab group as another tab operation.
        for (const auto& group : area.groups) {
            auto* anchor = findChild<QDockWidget*>(group.docks.front());
            for (qsizetype i = 1; i < group.docks.size(); ++i) {
                auto* dock = findChild<QDockWidget*>(group.docks.at(i));
                addDockWidget(area.side, dock);
                tabifyDockWidget(anchor, dock);
                dock->show();
            }
            anchor->show();
            anchor->raise();
        }
    }
    if (!isFullScreen() && !isMaximized())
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
void CalculatorWindow::manage_layouts() {
    if (storage_dialog_active_ || import_future_)
        return;
    auto library = layouts();
    const auto presets = builtin_layouts();
    const int preset_count = int(presets.size());
    LayoutEntry current{{}, saveState(1),   saveGeometry(),
                        {}, split_display_, debug_workspace_->extra_layout_views(),
                        {}};
    const auto snapshot = grab().scaled(480, 310, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    const auto calculator_preview =
        skin_preview(load_skin(skin_path_), observation().lcd, display_.current());
    QBuffer output(&current.preview);
    output.open(QIODevice::WriteOnly);
    snapshot.save(&output, "PNG");
    QDialog dialog(this);
    dialog.setWindowTitle(ui("Manage layouts…"));
    dialog.setObjectName(QStringLiteral("layout-manager"));
    dialog.resize(850, 480);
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
    auto* remove = new QPushButton(ui("Delete"), &dialog);
    left->addWidget(save);
    auto* actions = new QHBoxLayout;
    actions->addWidget(rename);
    actions->addWidget(remove);
    left->addLayout(actions);
    auto* detail = new QVBoxLayout;
    content->addLayout(detail, 1);
    auto* preview_title = new QLabel(ui("Preview"), &dialog);
    detail->addWidget(preview_title);
    auto* preview = new QLabel(&dialog);
    preview->setObjectName(QStringLiteral("layout-manager-preview"));
    preview->setAlignment(Qt::AlignCenter);
    preview->setMinimumSize(580, 360);
    detail->addWidget(preview, 1);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    buttons->button(QDialogButtonBox::Ok)->setText(ui("Apply"));
    buttons->button(QDialogButtonBox::Cancel)->setText(ui("Cancel"));
    outer->addWidget(buttons);
    const auto index = [&] { return selected_id(*choices).toInt(); };
    const auto update_preview = [&] {
        const int selected = index();
        const bool user = selected >= preset_count && selected < preset_count + int(library.size());
        const bool builtin = selected >= 0 && selected < preset_count;
        rename->setEnabled(user);
        remove->setEnabled(user);
        save->setEnabled(library.size() < 32);
        buttons->button(QDialogButtonBox::Ok)
            ->setEnabled(!selected_id(*choices).isEmpty() && (user || builtin));
        if (!user && !builtin) {
            preview->clear();
            return;
        }
        const auto& item =
            user ? library[std::size_t(selected - preset_count)] : presets[std::size_t(selected)];
        if (!item.recipes.isEmpty()) {
            const auto recipes = parse_layout_recipe(item.recipes);
            const auto size =
                screen()->availableGeometry().size() - (frameGeometry().size() - this->size());
            preview->setPixmap(
                recipe_preview(layout_variant(recipes, size), *this, calculator_preview));
        } else {
            QPixmap image;
            if (!image.loadFromData(item.preview, "PNG"))
                image = snapshot;
            preview->setPixmap(
                image.scaled(480, 310, Qt::KeepAspectRatio, Qt::SmoothTransformation));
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
        auto name = QInputDialog::getText(&dialog, ui("Layouts"), ui("Name"), QLineEdit::Normal,
                                          initial, &accepted)
                        .trimmed();
        if (!accepted)
            return QString{};
        bool duplicate = name.isEmpty() || name.size() > 64;
        for (int i = 0; i < int(library.size()); ++i)
            duplicate = duplicate || (i != except && library[std::size_t(i)].name.compare(
                                                         name, Qt::CaseInsensitive) == 0);
        if (duplicate) {
            QMessageBox::warning(&dialog, ui("Layouts"),
                                 ui("Use a unique name of 1-64 characters."));
            return QString{};
        }
        return name;
    };
    connect(choices, &QListWidget::currentItemChanged, &dialog, update_preview);
    connect(save, &QPushButton::clicked, &dialog, [&] {
        const auto name = ask_name({}, -1);
        if (name.isEmpty() || library.size() >= 32)
            return;
        current.name = name;
        current.resource = new_layout_reference();
        library.push_back(current);
        save_layouts(library);
        rebuild(int(library.size()) + preset_count - 1);
    });
    connect(rename, &QPushButton::clicked, &dialog, [&] {
        const int i = index() - preset_count;
        if (i < 0 || i >= int(library.size()))
            return;
        const auto name = ask_name(library[std::size_t(i)].name, i);
        if (!name.isEmpty()) {
            library[std::size_t(i)].name = name;
            save_layouts(library);
            rebuild(i + preset_count);
        }
    });
    connect(remove, &QPushButton::clicked, &dialog, [&] {
        const int i = index() - preset_count;
        if (i >= 0 && i < int(library.size())) {
            if (QMessageBox::question(
                    &dialog, ui("Delete"), ui("Delete %1?").arg(library[std::size_t(i)].name),
                    QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
                return;
            library.erase(library.begin() + i);
            save_layouts(library);
            rebuild(0);
        }
    });
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    rebuild(0);
    if (dialog.exec() != QDialog::Accepted)
        return;
    const int selected = index();
    if (selected >= 0 && selected < preset_count + int(library.size())) {
        const auto& item = selected < preset_count ? presets[std::size_t(selected)]
                                                   : library[std::size_t(selected - preset_count)];
        if (!(item.recipes.isEmpty()
                  ? apply_saved_layout(item.state, item.geometry, item.split, item.extra_views)
                  : apply_layout_recipe(item.recipes)))
            QMessageBox::warning(this, ui("Layouts"), ui("Could not restore layout"));
    }
}
} // namespace emu98::desktop
