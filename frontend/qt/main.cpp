#include "app_settings.hpp"
#include "workbench.hpp"
#include "background_task.hpp"
#include "desktop_shell.hpp"
#include "host_usb_rom.hpp"
#include "skin.hpp"
#include "skin_svg.hpp"
#include "resource_library.hpp"
#include "rom_dialogs.hpp"
#include "layout_recipe.hpp"
#include "emu98/automation.hpp"
#include "signature_help.hpp"
#include "character_picker.hpp"
#include <QWheelEvent>
#include "faceplate.hpp"
#include "pixel_scaling.hpp"
#include <QClipboard>
#include "storage_dialog.hpp"
#include "import_conflicts.hpp"
#include "localization.hpp"
#include "emu98/keymap.hpp"
#include "emu98/program_source.hpp"
#include "emu98/program_archive.hpp"

#include <QAction>
#include <QApplication>
#include <QColorDialog>
#include <QIcon>
#include <QPixmap>
#include <QPainter>
#include <QComboBox>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDragLeaveEvent>
#include <QDropEvent>
#include <QDialog>
#include <QTextBrowser>
#include <QTextLayout>
#include <QDialogButtonBox>
#include <QListWidget>
#include <QStackedWidget>
#include <QSplitter>
#include <QDir>
#include <QTimer>
#include <QEventLoop>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFontDatabase>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QLabel>
#include <QKeySequenceEdit>
#include <QLayout>
#include <QMenuBar>
#include <QMenu>
#include <QSettings>
#include <QUuid>
#include <QLocale>
#include <QVariant>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>
#include <QCompleter>
#include <QToolBar>
#include <QToolButton>
#include <QHeaderView>
#include <QWindow>
#include <QStatusBar>
#include <QTableWidget>
#include <QTableView>
#include <QTabBar>
#include <QTabWidget>
#include <QCheckBox>
#include <QDockWidget>
#include <QKeyEvent>
#include <QLineEdit>
#include <QInputDialog>
#include <QElapsedTimer>
#include <QMessageBox>
#include <QMimeData>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QMouseEvent>
#include <QScrollArea>
#include <QScrollBar>
#include <QShortcut>
#include <QScreen>
#include <QSet>
#include <QSpinBox>
#include <QTemporaryDir>
#include <QProgressBar>
#include <QUrl>
#include <QTransform>

#include <algorithm>
#include <cmath>
#include <exception>
#include <iostream>
#include <numeric>
#include <source_location>
#include <utility>
#ifndef _WIN32
#include <cstdlib>
#include <fcntl.h>
#include <unistd.h>
#endif

using namespace emu98;
using namespace emu98::desktop;
namespace {
// GUI-subsystem executables may not have a usable console on Windows. Keep
// the diagnostic file opt-in and flush each checkpoint before continuing.
void self_test_report(const QByteArray& message) {
    const auto path = qEnvironmentVariable("EMU98_QT_TEST_LOG");
    if (path.isEmpty())
        return;
    QFile report(path);
    if (report.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
        report.write(message);
        report.write("\n");
    }
}
void require(bool value, const char* message,
             const std::source_location location = std::source_location::current()) {
    if (!value) {
        self_test_report(QByteArray("FAIL at main.cpp:") + QByteArray::number(location.line()) +
                         ": " + message);
        throw Fault(message);
    }
}
void skin_test(CalculatorWindow& window) {
    {
        QImage pair(2, 1, QImage::Format_RGB32);
        pair.setPixel(0, 0, qRgb(0, 0, 0));
        pair.setPixel(1, 0, qRgb(255, 255, 255));
        const auto scaled = pixels::coverage(pair, {3, 1});
        require(scaled.pixel(0, 0) == pair.pixel(0, 0) &&
                    scaled.pixel(1, 0) == qRgb(128, 128, 128) &&
                    scaled.pixel(2, 0) == pair.pixel(1, 0),
                "Fractional LCD coverage");
        const auto previous = pixels::filter();
        pixels::Cache cache;
        for (const auto mode :
             {pixels::Filter::area, pixels::Filter::sharp, pixels::Filter::nearest,
              pixels::Filter::smooth, pixels::Filter::scale2x, pixels::Filter::scale3x,
              pixels::Filter::sharp_bilinear}) {
            pixels::filter() = mode;
            QImage result(8, 6, QImage::Format_ARGB32_Premultiplied);
            result.fill(Qt::transparent);
            QPainter paint(&result);
            pixels::draw(paint, QRectF(0, 0, 7, 5), pair, &cache);
            paint.end();
            require(result.pixel(0, 0) == pair.pixel(0, 0) &&
                        result.pixel(6, 4) == pair.pixel(1, 0) && !result.pixel(7, 4) &&
                        !result.pixel(3, 5),
                    "Sampling never shrinks the LCD or spills outside its bounds");
        }
        const auto bars = pair.scaled(4, 1);
        const auto soft = pixels::coverage(bars, {7, 1});
        const auto sharp = pixels::coverage(bars, {7, 1}, true);
        require(soft.pixel(3, 0) == sharp.pixel(3, 0) && sharp.pixel(0, 0) == pair.pixel(0, 0),
                "Sharp sampling preserves symmetric coverage");
        QImage stripe(3, 1, QImage::Format_ARGB32_Premultiplied);
        stripe.fill(Qt::white);
        stripe.setPixel(1, 0, qRgb(0, 0, 0));
        pixels::filter() = pixels::Filter::area;
        QImage target(5, 1, QImage::Format_ARGB32_Premultiplied);
        QPainter paint(&target);
        pixels::draw(paint, target.rect(), stripe, &cache);
        const auto edge = cache.bitmap.pixel(1, 0);
        pixels::filter() = pixels::Filter::sharp;
        pixels::draw(paint, target.rect(), stripe, &cache);
        require(qRed(edge) < qRed(cache.bitmap.pixel(1, 0)) && !qRed(cache.bitmap.pixel(2, 0)),
                "Changing filters invalidates the cached sample at the same size");
        paint.end();
        pixels::filter() = previous;
    }
    const auto before = window.test_machine([](Machine& m) { return m.status_json(); });
    const auto before_lcd = window.observation().lcd;
    const auto verify_keys = [&](std::string_view id = gii_sh4a.id) {
        for (const auto& binding : key_bindings(id)) {
            const auto name =
                QStringLiteral("key-") +
                QString::fromLatin1(binding.name.data(), qsizetype(binding.name.size()));
            require(window.findChildren<QPushButton*>(name).size() == 1, "Unique rendered key");
        }
    };
    const auto verify_face = [&] {
        auto* face = window.findChild<QWidget*>(QStringLiteral("calculator-body"));
        require(face, "Physical faceplate");
        const auto position = [&](const char* name) {
            const auto* button =
                face->findChild<QPushButton*>(QStringLiteral("key-") + QString::fromLatin1(name));
            require(button && button->isVisible() && face->rect().contains(button->geometry()),
                    "Physical key must fit faceplate");
            return button->geometry().center();
        };
        require(position("F1").x() < position("F6").x() &&
                    position("SHIFT").y() < position("ALPHA").y() &&
                    position("SQUARE").y() == position("ALPHA").y() &&
                    position("^").x() > position("SQUARE").x() &&
                    position("MENU").x() < position("LEFT").x() &&
                    position("UP").y() < position("LEFT").y() &&
                    position("LEFT").x() < position("DOWN").x() &&
                    position("RIGHT").x() > position("UP").x() &&
                    position("DOWN").y() > position("RIGHT").y() &&
                    position("XTT").y() > position("DOWN").y() &&
                    position("7").y() < position("0").y(),
                "GII physical keypad layout");
        verify_keys();
    };
    verify_face();
    const auto standard = load_skin(QString::fromLatin1(default_skin_path));
    const auto sd = load_skin(QString::fromLatin1(sd_skin_path));
    require(standard.refined && sd.refined && standard.model == QStringLiteral("fx-9860GII") &&
                sd.model == QStringLiteral("fx-9860GII SD") && standard.panel != sd.panel &&
                standard.profile == sd.profile,
            "Independent physical skin variants");
    window.select_skin(QString::fromLatin1(sd_skin_path));
    verify_face();
    require(window.test_machine([](Machine& m) { return m.status_json(); }) == before &&
                window.observation().lcd == before_lcd,
            "SD faceplate selection preserves guest state");
    require(builtin_skins().size() == 44 &&
                resource_files(QStringLiteral("skin"), true).size() == 44,
            "Complete external built-in appearance catalog");
    require(load_skin(QStringLiteral("builtin:variant/giis-sh4")).name ==
                QStringLiteral("fx-9860GIIs"),
            "Single GIIs model name has no hardware suffix");
    for (const auto& reference : resource_files(QStringLiteral("skin"), true)) {
        const auto loaded = load_skin(reference);
        require(loaded.keyboard_layout == (loaded.profile == "fx-fd10-pro"        ? "fx-fd10"
                                           : loaded.housing == HousingStyle::slim ? "fx-9860-slim"
                                                                                  : "fx-9860"),
                "Each installed skin declares the matching physical layout");
        require(loaded.shared_keymap && !loaded.svg.isEmpty() &&
                    loaded.display_active_bounds.isValid() &&
                    loaded.display_bounds.contains(loaded.display_active_bounds) &&
                    loaded.display_active_bounds.width() ==
                        2 * loaded.display_active_bounds.height(),
                "Every shipped skin uses SVG and a calibrated active LCD");
    }
    const auto key_for = [](const SkinDefinition& skin, const char* id) -> const SkinKey& {
        for (const auto& group : skin.groups)
            for (const auto& key : group.keys)
                if (key.key == QString::fromLatin1(id))
                    return key;
        throw Fault("Skin physical identity missing");
    };
    {
        auto custom = standard;
        custom.housing = HousingStyle::custom;
        custom.canvas.setWidth(360);
        custom.svg =
            R"svg(<svg xmlns="http://www.w3.org/2000/svg" width="360" height="656" viewBox="0 0 360 656">
          <rect width="360" height="656" fill="#426984"/>
          <rect y="230" width="360" height="426" fill="#6b7280"/>
        </svg>)svg";
        validate_skin_svg(custom.svg, custom.canvas);
        for (auto& group : custom.groups)
            for (auto& item : group.keys) {
                item.artwork_key = true;
                if (item.key == QStringLiteral("F1")) {
                    const QRectF r(item.bounds);
                    item.cap_path.moveTo(r.topLeft());
                    item.cap_path.lineTo(r.topRight());
                    item.cap_path.lineTo(r.center().x(), r.bottom());
                    item.cap_path.closeSubpath();
                }
            }
        Faceplate face(custom);
        face.resize(736, 1328);
        face.show();
        QApplication::processEvents();
        auto* custom_key = face.findChild<QPushButton*>(QStringLiteral("key-F1"));
        require(custom_key && custom_key->isVisible(), "Custom artwork key exists");
        const auto image = face.grab().toImage();
        const qreal scale = std::min(qreal(face.width() - 16) / custom.canvas.width(),
                                     qreal(face.height() - 16) / custom.canvas.height());
        const qreal ratio = image.devicePixelRatio();
        const auto sample_y = (face.height() - custom.canvas.height() * scale) / 2 + 100 * scale;
        require(image.pixelColor(image.width() / 2, qRound(sample_y * ratio)) ==
                    QColor(66, 105, 132),
                "Custom artwork is painted independently of the legacy housing");
        int presses = 0;
        QObject::connect(custom_key, &QPushButton::clicked, &face, [&] { ++presses; });
        const auto click_artwork = [&](QPoint position) {
            const auto global = QPointF(custom_key->mapToGlobal(position));
            QMouseEvent press(QEvent::MouseButtonPress, QPointF(position), global, Qt::LeftButton,
                              Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(custom_key, &press);
            QMouseEvent release(QEvent::MouseButtonRelease, QPointF(position), global,
                                Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
            QApplication::sendEvent(custom_key, &release);
        };
        click_artwork(QPoint(1, custom_key->height() - 2));
        require(presses == 0, "Artwork cap corner excludes pointer input");
        click_artwork(custom_key->rect().center());
        require(presses == 1, "Artwork cap accepts interior input");
        face.set_keypad_only(true);
        face.resize(736, 868);
        QApplication::processEvents();
        require(custom_key->isVisible() && face.rect().contains(custom_key->geometry()),
                "Custom artwork works with separated keypad");
    }
    {
        const auto exam_skin = load_skin(QStringLiteral("builtin:variant/graph35e"));
        require(exam_skin.exam && !exam_skin.exam_led_bounds.isEmpty(), "SVG exam lamp metadata");
        Faceplate exam_face(exam_skin);
        exam_face.resize(exam_skin.canvas + QSize(16, 16));
        exam_face.show();
        QApplication::processEvents();
        const auto sample_lens = [&] {
            const auto frame = exam_face.grab().toImage();
            const qreal scale =
                std::min(qreal(exam_face.width() - 16) / exam_skin.canvas.width(),
                         qreal(exam_face.height() - 16) / exam_skin.canvas.height());
            const auto point = (QPointF(exam_face.width(), exam_face.height()) / 2 +
                                (QPointF(exam_skin.exam_led_bounds.center()) -
                                 QPointF(exam_skin.canvas.width(), exam_skin.canvas.height()) / 2) *
                                    scale) *
                               frame.devicePixelRatio();
            return frame.pixelColor(point.toPoint());
        };
        const auto unlit = sample_lens();
        exam_face.set_exam_led(2);
        const auto illuminated = sample_lens();
        require(illuminated.red() > unlit.red() && illuminated.green() < unlit.green(),
                "Guest exam LED illuminates the SVG lens");
        exam_face.set_exam_led(0);
        require(sample_lens() == unlit, "Exam LED returns to the static SVG lens");
    }
    const auto entry = load_skin(QStringLiteral("builtin:variant/9750-sh4"));
    const auto classic = load_skin(QStringLiteral("builtin:variant/9860"));
    const auto slim = load_skin(QStringLiteral("builtin:variant/9860-slim"));
    require(entry.housing == HousingStyle::compact && classic.housing == HousingStyle::classic &&
                slim.housing == HousingStyle::slim &&
                entry.display_bounds != classic.display_bounds &&
                entry.display_bounds != standard.display_bounds &&
                key_for(entry, "F1").bounds != key_for(standard, "F1").bounds &&
                key_for(classic, "F1").bounds != key_for(entry, "F1").bounds &&
                classic.hood != classic.shell && slim.canvas.width() > classic.canvas.width() &&
                key_for(slim, "MENU").bounds.left() < key_for(slim, "F1").bounds.left() &&
                key_for(slim, "MENU").bounds.top() == key_for(slim, "EXIT").bounds.top() &&
                key_for(slim, "DOWN").bounds.top() > key_for(slim, "ALPHA").bounds.top(),
            "Independent reference-derived housing geometries");
    // The glass and the active raster have independent physical sizes.
    // Keep the three reference front views as separate layouts, and never
    // silently turn them into a transformed copy of the GII LCD rectangle.
    require(entry.canvas == QSize(320, 662) && classic.canvas == QSize(326, 656) &&
                slim.canvas == QSize(400, 504) && entry.display_bounds == QRect(44, 65, 232, 132) &&
                classic.display_bounds == QRect(32, 66, 262, 147) &&
                slim.display_bounds == QRect(68, 43, 264, 140) &&
                classic.display_active_bounds == QRect(44, 80, 238, 119) &&
                standard.display_active_bounds == QRect(42, 85, 236, 118) &&
                slim.display_active_bounds == QRect(82, 54, 236, 118) &&
                entry.display_active_bounds == QRect(51, 76, 218, 109) &&
                key_for(entry, "F1").bounds.height() > key_for(entry, "F1").bounds.width() &&
                key_for(classic, "F1").bounds.width() > key_for(classic, "F1").bounds.height() &&
                key_for(slim, "7").bounds.x() > key_for(slim, "VARS").bounds.right(),
            "Reference glass, mould and key proportions");
    // The Slim's four caps have separate hit paths, not a single oval split
    // into rectangular buttons. Test actual mouse events on an isolated face.
    {
        require(key_for(slim, "HELP").bounds == QRect(130, 407, 33, 23) &&
                    key_for(slim, "LIGHT").bounds == QRect(130, 453, 33, 23) &&
                    !key_for(slim, "HELP").artwork_key && !key_for(slim, "LIGHT").artwork_key,
                "Slim dedicated key geometry");
        Faceplate face(slim);
        face.resize(816, 1024);
        face.show();
        QApplication::processEvents();
        for (const auto* id : {"UP", "LEFT", "RIGHT", "DOWN"}) {
            auto* button =
                face.findChild<QPushButton*>(QStringLiteral("key-") + QString::fromLatin1(id));
            require(button && button->isVisible(), "Slim independent rocker cap");
            int clicks = 0;
            QObject::connect(button, &QPushButton::clicked, &face, [&] { ++clicks; });
            const auto click = [&](QPoint point) {
                const auto global = QPointF(button->mapToGlobal(point));
                QMouseEvent press(QEvent::MouseButtonPress, QPointF(point), global, Qt::LeftButton,
                                  Qt::LeftButton, Qt::NoModifier);
                QApplication::sendEvent(button, &press);
                QMouseEvent release(QEvent::MouseButtonRelease, QPointF(point), global,
                                    Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
                QApplication::sendEvent(button, &release);
            };
            click({0, 0});
            require(clicks == 0 && !button->isDown(), "Slim rocker gap is not a key");
            click(button->rect().center());
            require(clicks == 1 && !button->isDown(), "Slim curved cap accepts a pointer click");
            // The lambda captures a local counter; disconnect before it leaves scope.
            QObject::disconnect(button, nullptr, &face, nullptr);
        }
        const auto* up = face.findChild<QPushButton*>(QStringLiteral("key-UP"));
        const auto* down = face.findChild<QPushButton*>(QStringLiteral("key-DOWN"));
        const QPoint bridge(up->geometry().center().x(),
                            (up->geometry().bottom() + down->geometry().top()) / 2);
        require(face.childAt(bridge) == nullptr, "Slim fixed REPLAY bridge is not a button");
    }
    for (const auto* path :
         {default_skin_path, "builtin:variant/9860-giii", "builtin:variant/fd10-pro"}) {
        const auto skin = load_skin(QString::fromLatin1(path));
        Faceplate face(skin);
        face.resize(skin.canvas * 2);
        face.show();
        QApplication::processEvents();
        auto* up = face.findChild<QPushButton*>(QStringLiteral("key-UP"));
        auto* down = face.findChild<QPushButton*>(QStringLiteral("key-DOWN"));
        auto* left = face.findChild<QPushButton*>(QStringLiteral("key-LEFT"));
        auto* right = face.findChild<QPushButton*>(QStringLiteral("key-RIGHT"));
        const QPoint center((left->geometry().left() + right->geometry().right()) / 2,
                            (up->geometry().top() + down->geometry().bottom()) / 2);
        require(!face.childAt(center), "Fixed rocker centre is inert");
        const auto half = (right->geometry().right() - left->geometry().left()) / 2;
        if (skin.profile == QStringLiteral("fx-fd10-pro")) {
            for (const auto* id : {"SIDE_UP", "SIDE_DOWN", "SIDE_EXE"}) {
                auto* key =
                    face.findChild<QPushButton*>(QStringLiteral("key-") + QString::fromLatin1(id));
                require(key && face.childAt(key->geometry().center()) == key &&
                            !face.childAt(key->geometry().left() - 5, key->geometry().center().y()),
                        "FD10 side buttons are clickable beyond the inert case edge");
            }
            require(!face.childAt(center + QPoint(half * 2 / 5, half / 4)),
                    "FD10 fixed corner is inert");
            require(!face.childAt(center + QPoint(half * 4 / 5, -half * 3 / 5)),
                    "FD10 clipped corners are outside the hexagon");
            require(face.childAt(center + QPoint(half * 9 / 10, 0)) == right &&
                        face.childAt(center + QPoint(0, -half * 3 / 4)) == up &&
                        face.childAt(center + QPoint(-half * 9 / 10, 0)) == left &&
                        face.childAt(center + QPoint(0, half * 3 / 4)) == down,
                    "Four FD10 orange inserts activate their own directions");
        } else if (skin.generation != SkinGeneration::giii) {
            require(!face.childAt(center + QPoint(half * 4 / 5, -half * 4 / 5)),
                    "Outside circular REPLAY rim is inert");
        }
        for (auto* key : {up, down, left, right}) {
            const auto hit = key->geometry().center();
            require(face.childAt(hit) == key, "Rocker cap receives pointer input");
            const auto offset = hit - center;
            const QPoint side(-offset.y() / 2, offset.x() / 2);
            require(face.childAt(hit + side) == key && face.childAt(hit - side) == key,
                    "Rocker sector extends on both sides of each arrow");
        }
    }
    const auto basic = load_skin(QStringLiteral("builtin:variant/7400-sh4"));
    const auto school = load_skin(QStringLiteral("builtin:variant/9750-school-sh4"));
    const auto graph = load_skin(QStringLiteral("builtin:variant/graph35e"));
    const auto graph_exam = load_skin(QStringLiteral("builtin:variant/graph35e-exam"));
    const auto graph25 = load_skin(QStringLiteral("builtin:variant/graph25e"));
    require(basic.display_bounds == graph25.display_bounds &&
                basic.display_active_bounds == graph25.display_active_bounds &&
                basic.display_bounds != entry.display_bounds &&
                basic.display_active_bounds == QRect(60, 81, 200, 100) &&
                graph.display_active_bounds == QRect(53, 77, 214, 107) &&
                graph_exam.display_active_bounds == graph.display_active_bounds &&
                key_for(entry, "F1").bounds.top() < key_for(entry, "F3").bounds.top() &&
                key_for(basic, "OPTN").shift_legend.isEmpty() &&
                key_for(basic, "2").shift_legend.isEmpty() &&
                school.bottom_marking == QStringLiteral("SCHOOL PROPERTY") &&
                school.side_rail != entry.side_rail && graph.exam && !graph.exam_top &&
                graph_exam.exam && graph_exam.exam_top &&
                key_for(graph, "FRAC").label == QStringLiteral("□/□") &&
                key_for(graph, "SIN").shift_legend == QStringLiteral("Asn"),
            "Model-specific printed legends and finishes");
    // The feature legends are model-specific; changing the common housing
    // must not introduce template, clipboard or undo keys on lower models.
    for (const auto& preset : builtin_skins()) {
        const auto skin = load_skin(QString::fromLatin1(preset.path));
        const auto& model = skin.model;
        if (model == QStringLiteral("fx-FD10 Pro")) {
            for (const auto* id : {"SIDE_UP", "SIDE_DOWN", "SIDE_EXE"}) {
                const auto side = key_for(skin, id).bounds;
                require(side.left() >= 327 && side.right() < skin.canvas.width(),
                        "FD10 side keys lie outside the case");
            }
            require(key_for(skin, "PROG").label == QStringLiteral("PROG") &&
                        key_for(skin, "ANS").label == QStringLiteral("Ans") &&
                        key_for(skin, "DMS").shift_legend == QStringLiteral("←") &&
                        key_for(skin, "SIDE_UP").bounds.bottom() <
                            key_for(skin, "SIDE_DOWN").bounds.top() &&
                        key_for(skin, "SIDE_DOWN").bounds.bottom() <
                            key_for(skin, "SIDE_EXE").bounds.top(),
                    "FD10 surveying keyboard");
            continue;
        }
        const bool lower =
            model == QStringLiteral("fx-7400GII") || model == QStringLiteral("fx-7400GIII") ||
            model == QStringLiteral("fx-9750GII") || model.startsWith(QStringLiteral("GRAPH 25"));
        const bool french = model.startsWith(QStringLiteral("GRAPH"));
        require(key_for(skin, "FD").shift_legend ==
                        (french ? QStringLiteral("a+b/c↔d/c") : QStringLiteral("a b/c↔d/c")) &&
                    key_for(skin, "ALPHA").shift_legend == QStringLiteral("A-LOCK"),
                "Fraction conversion and boxed alpha lock use explicit legend identities");
        if (lower) {
            for (const auto* key : {"FRAC", ",", "STORE"})
                require(key_for(skin, key).shift_legend.isEmpty(),
                        "No unsupported lower-model printing");
            require(key_for(skin, "DEL").alpha_legend.isEmpty(), "No undo on lower models");
            require(key_for(skin, "FRAC").label ==
                        (french ? QStringLiteral("a+b/c") : QStringLiteral("ab/c")),
                    "Lower models retain the printed mixed-fraction key");
        } else {
            require(key_for(skin, "FRAC").shift_legend == QStringLiteral("■□/□"),
                    "Full-featured model fraction template printing");
            if (french)
                require(key_for(skin, "FRAC").label == QStringLiteral("□/□"),
                        "French full-featured fraction pictogram");
        }
    }
    const auto same_finish = [&](const SkinDefinition& a, const SkinDefinition& b) {
        require(a.shell == b.shell && a.side_rail == b.side_rail && a.panel == b.panel &&
                    a.hood == b.hood,
                "Regional label variants share nominal plastics");
        for (const auto& group : a.groups)
            for (const auto& key : group.keys) {
                const auto& other = key_for(b, key.key.toLatin1().constData());
                require(key.fill == other.fill && key.ink == other.ink,
                        "Regional label variants share nominal key finishes");
            }
    };
    same_finish(classic, load_skin(QStringLiteral("builtin:variant/9860-au")));
    same_finish(classic, load_skin(QStringLiteral("builtin:variant/graph85")));
    same_finish(graph, graph_exam);
    same_finish(graph, load_skin(QStringLiteral("builtin:variant/graph35usb-sh4")));
    for (const auto* suffix : {"sh3", "sh4"}) {
        const auto pink =
            load_skin(QStringLiteral("builtin:variant/9750-pink-") + QString::fromLatin1(suffix));
        const auto white =
            load_skin(QStringLiteral("builtin:variant/9750-white-") + QString::fromLatin1(suffix));
        const auto normal =
            load_skin(QStringLiteral("builtin:variant/9750-") + QString::fromLatin1(suffix));
        const auto yellow =
            load_skin(QStringLiteral("builtin:variant/9750-school-") + QString::fromLatin1(suffix));
        for (const auto* variant : {&pink, &white, &yellow}) {
            require(variant->canvas == normal.canvas &&
                        variant->display_bounds == normal.display_bounds &&
                        variant->display_active_bounds == normal.display_active_bounds &&
                        variant->replay_bounds == normal.replay_bounds &&
                        variant->keypad_top == normal.keypad_top &&
                        variant->side_rail != normal.side_rail && variant->shell != normal.shell,
                    "9750GII variants share the reference fascia and retain distinct finishes");
            for (const auto& group : normal.groups)
                for (const auto& key : group.keys)
                    require(key_for(*variant, key.key.toLatin1().constData()).bounds == key.bounds,
                            "9750GII variants share the physical keypad geometry");
        }
        const auto gii_pink =
            load_skin(QStringLiteral("builtin:variant/gii-pink-") + QString::fromLatin1(suffix));
        require(pink.case_ink.lightness() > 230 && gii_pink.case_ink.lightness() > 230 &&
                    key_for(pink, "LOG").ink.lightness() > 230 &&
                    key_for(gii_pink, "LOG").ink.lightness() > 230 &&
                    key_for(pink, "F1").ink.lightness() < 70 &&
                    key_for(gii_pink, "F1").ink.lightness() > 230 &&
                    key_for(pink, "7").ink.lightness() < 70,
                "Pink model and function ink; preserve dark legends on light keycaps");
        require(pink.shell != white.shell && yellow.side_rail != white.side_rail &&
                    yellow.bottom_marking == QStringLiteral("SCHOOL PROPERTY") &&
                    key_for(pink, "F1").fill != key_for(white, "F1").fill &&
                    key_for(pink, "ALPHA").fill != key_for(white, "ALPHA").fill,
                "Reference finishes remain distinct");
    }
    auto* skin_menu = window.findChild<QMenu*>(QStringLiteral("skin-menu"));
    require(skin_menu, "Skin menu");
    for (const auto generation : skin_generations) {
        auto* generation_menu = skin_menu->findChild<QMenu*>(QStringLiteral("skin-generation-") +
                                                             QString::number(int(generation)));
        require(generation_menu, "Generation submenu");
        if (generation == SkinGeneration::classic) {
            require(!generation_menu->isEmpty(), "Classic models");
            continue;
        }
        if (generation > SkinGeneration::giii) {
            require(generation_menu->isEmpty(), "Reserved series");
            continue;
        }
        QMenu* entry_menu = nullptr;
        const bool giii = generation == SkinGeneration::giii;
        for (const auto* item : generation_menu->actions())
            if (item->menu() && item->menu()->title() == (giii ? QStringLiteral("fx-9750GIII")
                                                               : QStringLiteral("fx-9750GII")))
                entry_menu = item->menu();
        require(entry_menu && entry_menu->actions().size() == (giii ? 3 : 4),
                "Nested 9750 finishes");
        const auto leaves = generation_menu->findChildren<QAction*>();
        for (const auto& preset : builtin_skins()) {
            const auto count = std::ranges::count_if(leaves, [&preset](const QAction* item) {
                return item->data().toString() == QString::fromLatin1(preset.path);
            });
            require(count == (preset.generation == generation ? 1 : 0),
                    "Each built-in appearance occurs once in its generation");
        }
        for (const auto* item : entry_menu->actions())
            require(item->isCheckable() && item->data().isValid(), "Selectable nested variant");
        const auto default_path = giii ? QStringLiteral("builtin:variant/9750-giii")
                                  : generation == SkinGeneration::sh3
                                      ? QStringLiteral("builtin:variant/9750-sh3")
                                      : QStringLiteral("builtin:variant/9750-sh4");
        require(std::ranges::any_of(entry_menu->actions(),
                                    [&](const QAction* item) {
                                        return item->data().toString() == default_path &&
                                               item->text() == ui("Default");
                                    }),
                "Default finish label");
    }
    const auto skin_captures = qEnvironmentVariable("EMU98_QT_TEST_SKIN_DIRECTORY");
    int skin_index = 0;
    for (const auto& preset : builtin_skins()) {
        window.select_skin(QString::fromLatin1(preset.path));
        QApplication::processEvents();
        const auto skin = load_skin(QString::fromLatin1(preset.path));
        verify_keys(skin.profile.toStdString());
        require(skin.name == QString::fromLatin1(preset.name), "Stable built-in skin name");
        auto* body = window.findChild<QWidget*>(QStringLiteral("calculator-body"));
        require(body && body->isVisible(), "Built-in housing visible");
        std::vector<QRect> bounds;
        for (const auto& group : skin.groups) {
            for (const auto& physical_key : group.keys) {
                require(QRect(QPoint(0, 0), skin.canvas).contains(physical_key.bounds) &&
                            !physical_key.bounds.intersects(skin.display_bounds),
                        "Skin logical key bounds");
                require(
                    std::ranges::none_of(
                        bounds, [&](const QRect& r) { return r.intersects(physical_key.bounds); }),
                    "Nonoverlapping skin hit regions");
                bounds.push_back(physical_key.bounds);
                auto* rendered_key =
                    body->findChild<QPushButton*>(QStringLiteral("key-") + physical_key.key);
                require(rendered_key && rendered_key->isVisible() &&
                            body->rect().contains(rendered_key->geometry()),
                        "Rendered skin key bounds");
            }
        }
        if (!skin_captures.isEmpty()) {
            const auto file =
                QDir(skin_captures)
                    .filePath(QStringLiteral("%1.png").arg(skin_index, 2, 10, QLatin1Char('0')));
            require(body->grab().save(file), "Capture actual built-in skin");
        }
        window.set_split_display(true);
        QApplication::processEvents();
        auto* split_lcd = window.findChild<QDockWidget*>(QStringLiteral("lcd-dock"));
        require(split_lcd && split_lcd->isVisible(), "LCD visible when housing is split");
        for (const auto& group : skin.groups) {
            for (const auto& entry_key : group.keys) {
                const auto* button =
                    body->findChild<QPushButton*>(QStringLiteral("key-") + entry_key.key);
                require(button && button->isVisible() && body->rect().contains(button->geometry()),
                        "All keys remain inside separated keypad");
            }
        }
        window.set_split_display(false);
        QApplication::processEvents();
        ++skin_index;
    }
    require(window.test_machine([](Machine& m) { return m.status_json(); }) == before &&
                window.observation().lcd == before_lcd,
            "All appearance choices preserve guest state");
    window.select_skin(QString::fromLatin1(sd_skin_path));
    window.select_lcd_palette(QStringLiteral("skin"));
    require(window.rendered().pixel(0, 0) == ((before_lcd[0] & 128) ? sd.lcd_on : sd.lcd_off),
            "LCD palette after skin switch");
    QFile file(QStringLiteral(":/emu98/skins/legacy-gii.json"));
    require(file.open(QIODevice::ReadOnly), "Embedded skin resource");
    auto json = QJsonDocument::fromJson(file.readAll()).object();
    auto groups = json.value(QStringLiteral("groups")).toArray();
    auto group = groups.at(0).toObject();
    auto keys = group.value(QStringLiteral("keys")).toArray();
    auto key = keys.at(0).toObject();
    key.insert(QStringLiteral("label"), QStringLiteral("Soft 1"));
    keys.replace(0, key);
    group.insert(QStringLiteral("keys"), keys);
    groups.replace(0, group);
    json.insert(QStringLiteral("groups"), groups);
    const QTemporaryDir directory;
    require(directory.isValid(), "Skin test directory");
    const auto path = directory.filePath(QStringLiteral("custom.e98skin"));
    QFile custom(path);
    require(custom.open(QIODevice::WriteOnly | QIODevice::NewOnly), "Write synthetic custom skin");
    const auto bytes = QJsonDocument(json).toJson();
    require(custom.write(bytes) == bytes.size() && custom.flush(), "Custom skin write");
    custom.close();
    window.select_skin(path);
    verify_keys();
    const auto* button = window.findChild<QPushButton*>(QStringLiteral("key-F1"));
    require(button && button->text() == QStringLiteral("Soft 1"), "External key label");
    // Duplicate key, missing key, overlap and invalid palette are rejected.
    const auto rejects = [](const QJsonObject& invalid) {
        try {
            (void)parse_skin(QJsonDocument(invalid).toJson());
        } catch (const Fault&) {
            return;
        }
        throw Fault("Malformed skin was accepted");
    };
    auto changed = keys.at(1).toObject();
    changed.insert(QStringLiteral("key"), QStringLiteral("F1"));
    keys.replace(1, changed);
    group.insert(QStringLiteral("keys"), keys);
    groups.replace(0, group);
    auto invalid = json;
    invalid.insert(QStringLiteral("groups"), groups);
    rejects(invalid);
    keys = json.value(QStringLiteral("groups"))
               .toArray()
               .at(0)
               .toObject()
               .value(QStringLiteral("keys"))
               .toArray();
    changed = keys.at(1).toObject();
    changed.insert(QStringLiteral("column"), 0);
    keys.replace(1, changed);
    group.insert(QStringLiteral("keys"), keys);
    groups.replace(0, group);
    invalid.insert(QStringLiteral("groups"), groups);
    rejects(invalid);
    keys = json.value(QStringLiteral("groups"))
               .toArray()
               .at(0)
               .toObject()
               .value(QStringLiteral("keys"))
               .toArray();
    keys.removeLast();
    group.insert(QStringLiteral("keys"), keys);
    groups.replace(0, group);
    invalid.insert(QStringLiteral("groups"), groups);
    rejects(invalid);
    // Physical bounds have their own overlap/containment checks independent of grid cells.
    const auto original_groups = json.value(QStringLiteral("groups")).toArray();
    auto bounds_groups = original_groups;
    auto bounds_group = bounds_groups.at(0).toObject();
    auto bounds_keys = bounds_group.value(QStringLiteral("keys")).toArray();
    changed = bounds_keys.at(1).toObject();
    changed.insert(QStringLiteral("rect"),
                   bounds_keys.at(0).toObject().value(QStringLiteral("rect")));
    bounds_keys.replace(1, changed);
    bounds_group.insert(QStringLiteral("keys"), bounds_keys);
    bounds_groups.replace(0, bounds_group);
    invalid = json;
    invalid.insert(QStringLiteral("groups"), bounds_groups);
    rejects(invalid);
    changed.insert(QStringLiteral("rect"), QJsonArray{10, 10, 40, 25});
    bounds_keys.replace(1, changed);
    bounds_group.insert(QStringLiteral("keys"), bounds_keys);
    bounds_groups.replace(0, bounds_group);
    invalid.insert(QStringLiteral("groups"), bounds_groups);
    rejects(invalid);
    invalid = json;
    invalid.insert(QStringLiteral("model"), QStringLiteral("unsupported"));
    rejects(invalid);
    invalid = json;
    auto palette = invalid.value(QStringLiteral("palette")).toObject();
    palette.insert(QStringLiteral("body"), QStringLiteral("not-a-color"));
    invalid.insert(QStringLiteral("palette"), palette);
    rejects(invalid);
    bool refused = false;
    try {
        window.select_skin(directory.filePath(QStringLiteral("missing.e98skin")));
    } catch (const Fault&) {
        refused = true;
    }
    const auto* preserved = window.findChild<QPushButton*>(QStringLiteral("key-F1"));
    require(refused && preserved && preserved->text() == QStringLiteral("Soft 1"),
            "Failed skin selection preserves existing keypad");
    window.select_skin(QString::fromLatin1(default_skin_path));
    window.select_lcd_palette(QStringLiteral("green"));
    window.repaint();
    QApplication::processEvents();
    verify_face();
    require(window.test_machine([](Machine& m) { return m.status_json(); }) == before &&
                window.observation().lcd == before_lcd,
            "Skin switch preserves guest execution state");
}
void auto_skin_test() {
    RomIdentity identity;
    const auto match = [&](const QString& filename) { return match_rom_skin(identity, filename); };
    require(match(QStringLiteral("unknown.bin")).evidence == SkinMatchEvidence::fallback,
            "Unknown ROM has explicit fallback");
    identity.os_hardware_id = "Gy362007";
    require(match(QStringLiteral("fx-9860GII.bin")).path ==
                    QStringLiteral("builtin:variant/9750-sh4") &&
                match({}).evidence == SkinMatchEvidence::device_family,
            "Structured device family overrides a contradictory filename");
    require(
        match_rom_skin(identity, {}, "Gy363007").path == QString::fromLatin1(default_skin_path) &&
            match_rom_skin(identity, {}, "Gy363007").evidence == SkinMatchEvidence::acquired_family,
        "Acquisition metadata takes precedence over shared or cross-flashed OS");
    identity.region = RomRegion::france;
    require(match({}).path == QStringLiteral("builtin:variant/graph35usb-sh4"),
            "Regional variant from BIOS descriptor");
    identity.os_hardware_id = "Gy36300F";
    require(match({}).path == QStringLiteral("builtin:variant/graph75pluse"), "Exam model family");
    identity = {};
    identity.boot_hardware_id = "Gy363000";
    identity.boot_date = "2011.0525.1010";
    require(match({}).path == QString::fromLatin1(default_skin_path) &&
                match({}).evidence == SkinMatchEvidence::firmware_family,
            "Shared bootcode remains approximate");
    require(match(QStringLiteral("fx-9750GII SH3 (School Property).bin")).path ==
                    QStringLiteral("builtin:variant/9750-school-sh3") &&
                match(QStringLiteral("fx-9860G SD.bin")).path ==
                    QStringLiteral("builtin:variant/9860-sd") &&
                match(QStringLiteral("Graph 35+E Mode Exam.bin")).path ==
                    QStringLiteral("builtin:variant/graph35e-exam"),
            "Explicit filename hints distinguish physical variants");
    identity.boot_date = "2005.0623.1652";
    require(match({}).path == QStringLiteral("builtin:variant/9860"), "First generation estimate");
    identity = {};
    identity.profile_id = giii_sh4a_research.id;
    require(match(QStringLiteral("fx-9750GIII-PK.bin")).path ==
                    QStringLiteral("builtin:variant/9750-giii-pink") &&
                match(QStringLiteral("Graph 35+E II.bin")).path ==
                    QStringLiteral("builtin:variant/graph35e-ii") &&
                match(QStringLiteral("Graph 25+E II.bin")).path ==
                    QStringLiteral("builtin:variant/graph25e-ii") &&
                match({}).evidence == SkinMatchEvidence::fallback,
            "GIII cosmetic hints are distinct from GII prefixes");
    identity.observed_board_code = "835A";
    require(match(QStringLiteral("fx-9860GIII.bin")).path ==
                QStringLiteral("builtin:variant/graph35e-ii"),
            "GIII board descriptor overrides contradictory filename");
    identity.observed_board_code = "837A";
    require(match(QStringLiteral("fx-9750GIII-PK.bin")).path ==
                QStringLiteral("builtin:variant/9860-giii"),
            "CY837A selects the fx-9860GIII even with a conflicting color hint");
    identity.observed_board_code = "838A";
    require(match({}).path == QStringLiteral("builtin:variant/9750-giii") &&
                match(QStringLiteral("fx-9750GIII-PK.bin")).path ==
                    QStringLiteral("builtin:variant/9750-giii-pink"),
            "GIII board descriptor and matching cosmetic hint");
    identity = {};
    identity.profile_id = gii_sh4a.id;
    require(match(QStringLiteral("fx-9750GIII.bin")).evidence != SkinMatchEvidence::filename,
            "A filename cannot change the legacy machine generation");
    identity.os_hardware_id = "Gy363007";
    require(match(QStringLiteral("fx-9860GII SD.bin")).path == QString::fromLatin1(sd_skin_path),
            "Shared ID permits explicit SD hint");
    identity.sd_known = true;
    require(match(QStringLiteral("fx-9860GII SD.bin")).path ==
                QString::fromLatin1(default_skin_path),
            "Disabled OS flag overrides SD hint");
    identity.boot_sd_slot = true;
    require(match({}).path == QString::fromLatin1(sd_skin_path),
            "SD board wins over a different installed OS");
    identity.boot_sd_slot.reset();
    identity.sd_enabled = true;
    require(match(QStringLiteral("fx9750gii.bin")).path == QString::fromLatin1(sd_skin_path),
            "OS SD capability precedes filename");
    identity.region = RomRegion::france;
    require(match({}).path == QStringLiteral("builtin:variant/graph95-sh4"), "French SD firmware");
    identity.board = BoardVariant::fd10_pro;
    require(match({}).path == QStringLiteral("builtin:variant/fd10-pro"),
            "FD10 board selects surveying keyboard");
    // Exercise real startup + menu action with a synthetic structured ROM.
    std::vector<u8> rom(gii_sh4a.flash_bytes, 0xff);
    std::copy_n("CASIOWIN", 8, rom.begin() + gii_sh4a.signature_offset);
    std::copy_n("Gy362007\0\0\0\0RENESAS SH735501", 28, rom.begin() + 0x18000);
    CalculatorWindow window(std::make_unique<Machine>(rom), QStringLiteral("candidate.bin"), true);
    require(window.current_skin_path() == QStringLiteral("builtin:variant/9750-sh4"),
            "Startup applies automatic appearance");
    window.select_skin(QString::fromLatin1(default_skin_path));
    auto* action = window.findChild<QAction*>(QStringLiteral("automatic-skin"));
    require(action && action->isEnabled() && !action->isChecked(),
            "Direct manual skin selection disables automatic mode");
    const auto before = window.observation().lcd;
    action->trigger();
    require(window.current_skin_path() == QStringLiteral("builtin:variant/9750-sh4") &&
                window.observation().lcd == before,
            "Return to automatic appearance without changing guest LCD");
    window.close();
    // Check the same settings and menu actions used by real windows. The
    // isolated store is deleted at exit and contains no private ROM data.
    const QTemporaryDir settings_dir;
    require(settings_dir.isValid(), "Isolated per-ROM preferences");
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settings_dir.path());
    QSettings::setPath(QSettings::IniFormat, QSettings::SystemScope, settings_dir.path());
    QSettings settings;
    settings.clear();
    {
        auto guest = std::make_unique<Machine>(rom);
        guest->cpu.pc = 0x88001000;
        guest->write(0x88001000, 2, 0xaffe);
        guest->write(0x88001002, 2, 0x0009);
        CalculatorWindow keys(std::move(guest), {}, true);
        keys.show();
        auto* menu = keys.findChild<QMenu*>(QStringLiteral("script-menu"));
        auto* record = keys.findChild<QAction*>(QStringLiteral("record-script"));
        auto* replay = keys.findChild<QAction*>(QStringLiteral("play-macro"));
        auto* button = keys.findChild<QPushButton*>(QStringLiteral("key-7"));
        require(menu && record && !replay && button && !menu->icon().isNull() &&
                    resource_files(QStringLiteral("script"), true).size() == 6,
                "Keyboard menu commands");
        record->trigger();
        QApplication::processEvents();
        auto* record_stop = keys.findChild<QToolButton*>(QStringLiteral("script-record"));
        require(record_stop && !record_stop->isHidden() &&
                    keys.windowTitle().contains(ui("Recording keys")),
                "Recording in the script dock and title");
        button->click();
        QTimer::singleShot(0, &keys, [] {
            if (auto* input = qobject_cast<QInputDialog*>(QApplication::activeModalWidget())) {
                input->setTextValue(QStringLiteral("Seven"));
                input->accept();
            }
        });
        record_stop->click();
        require(!keys.windowTitle().contains(ui("Recording keys")),
                "Stop from recording indicator");
        keys.set_running(false);
        const auto recordings = resource_files(QStringLiteral("script"));
        require(recordings.size() == 1 && recordings.front().endsWith(QStringLiteral("/seven.lua")),
                "Lua script saved in its own directory");
        const auto script = read_resource(recordings.front(), 1024);
        require(script == "tap \"7\"\n", "Short contacts generate a Lua tap");
        auto* manage = keys.findChild<QAction*>("manage-scripts");
        require(manage, "Script library");
        bool inspected = false;
        manage->trigger();
        if (auto* dialog = keys.findChild<QDialog*>("script-manager")) {
            auto* list = dialog->findChild<QListWidget*>("script-list");
            auto* preview = dialog->findChild<QPlainTextEdit*>("script-preview");
            auto* edit = dialog->findChild<QToolButton*>("script-edit");
            if (list && preview && edit && list->count() == 8) {
                list->setCurrentRow(1);
                const auto capture = qEnvironmentVariable("EMU98_QT_TEST_SCRIPTS_CAPTURE");
                if (!capture.isEmpty()) {
                    list->setCurrentRow(4);
                    QApplication::processEvents();
                    dialog->grab().save(capture);
                }
                const bool builtin =
                    preview->isReadOnly() && !preview->toPlainText().isEmpty() && edit->isHidden();
                list->setCurrentRow(7);
                auto* mode = dialog->findChild<QToolButton*>("script-execute");
                inspected = mode && mode->menu() && mode->menu()->actions().size() == 2 &&
                            builtin && !edit->isHidden() && edit->menu() &&
                            preview->toPlainText().contains("tap") &&
                            dialog->findChild<QPushButton*>("script-save-as");
            }
            if (inspected) {
                edit->click();
                inspected = dialog->isVisible() && !dialog->isModal() &&
                            keys.findChild<QMainWindow*>("program-editor-window");
            }
            dialog->reject();
        }
        require(inspected, "Read-only Lua editor and split edit action for user scripts");
        const bool native = QApplication::testAttribute(Qt::AA_DontUseNativeDialogs);
        QApplication::setAttribute(Qt::AA_DontUseNativeDialogs, true);
        auto* gif = keys.findChild<QAction*>(QStringLiteral("record-gif"));
        require(gif && gif->isEnabled(), "Record LCD GIF command");
        const auto choose = [&keys](const QString& path) {
            QTimer::singleShot(0, &keys, [path] {
                if (auto* picker = qobject_cast<QFileDialog*>(QApplication::activeModalWidget())) {
                    picker->setDirectory(QFileInfo(path).absolutePath());
                    if (auto* field = picker->findChild<QLineEdit*>(QStringLiteral("fileNameEdit")))
                        field->setText(QFileInfo(path).fileName());
                    if (picker->selectedFiles() != QStringList{path}) {
                        picker->reject();
                        return;
                    }
                    static_cast<QDialog*>(picker)->accept();
                }
            });
        };
        const auto first = settings_dir.filePath(QStringLiteral("occupied.gif"));
        const auto second = settings_dir.filePath(QStringLiteral("recovered.gif"));
        choose(first);
        gif->trigger();
        QApplication::processEvents();
        auto* gif_panel = keys.findChild<QDockWidget*>("gif-dock");
        require(gif_panel && gif_panel->isVisible() &&
                    gif_panel->findChild<QProgressBar*>("gif-progress"),
                "GIF panel visible during recording");
        require(!gif_panel->isFloating() &&
                    keys.dockWidgetArea(gif_panel) == Qt::RightDockWidgetArea &&
                    !keys.findChild<QToolButton*>("gif-record-stop") &&
                    !keys.findChild<QToolButton*>("script-record-stop") &&
                    gif_panel->findChild<QLabel*>("gif-frames")->text().contains("3000"),
                "Docked GIF controls");
        QFile conflict(first);
        require(conflict.open(QIODevice::NewOnly | QIODevice::WriteOnly) &&
                    conflict.write("intact") == 6,
                "Simulate an output file collision");
        conflict.close();
        QTimer::singleShot(0, &keys, [&] {
            if (auto* warning = qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) {
                choose(second);
                warning->button(QMessageBox::Save)->click();
            }
        });
        gif->trigger();
        QApplication::processEvents();
        QFile saved(second);
        require(!keys.windowTitle().contains(ui("Recording GIF")), "Recording stops after Save As");
        require(conflict.open(QIODevice::ReadOnly) && conflict.readAll() == "intact",
                "A file created during recording must survive");
        require(saved.open(QIODevice::ReadOnly) && saved.read(6) == "GIF89a",
                "Save As recovers the GIF at the selected destination");
        QApplication::setAttribute(Qt::AA_DontUseNativeDialogs, native);

        record->trigger();
        keys.set_running(false);
        auto* seven = keys.findChild<QPushButton*>(QStringLiteral("key-7"));
        require(seven, "Key for bounded recording");
        for (int i = 0; i <= 4096; ++i)
            seven->click();
        QTimer::singleShot(0, &keys, [] {
            if (auto* warning = qobject_cast<QMessageBox*>(QApplication::activeModalWidget()))
                warning->button(QMessageBox::Cancel)->click();
        });
        require(!keys.close(), "Cancel close keeps the unfinished script");
        QTimer::singleShot(0, &keys, [] {
            if (auto* input = qobject_cast<QInputDialog*>(QApplication::activeModalWidget())) {
                input->setTextValue(QStringLiteral("Bounded"));
                input->accept();
            }
        });
        record->trigger();
        const auto files =
            resource_files(QStringLiteral("script")).filter(QStringLiteral("bounded.lua"));
        require(files.size() == 1 &&
                    read_resource(files.front(), script_size_limit).count("tap \"7\"") == 4096,
                "Recording limit preserves every complete tap");
        // The isolated settings directory owns both recordings. No desktop trash is required.
        keys.close();
    }
    {
        std::unique_ptr<QWidget> page(
            host_bindings_editor(nullptr, default_host_bindings(), false));
        auto* table = page->findChild<QTableWidget*>(QStringLiteral("bindings-table"));
        auto* a = qobject_cast<QKeySequenceEdit*>(table->cellWidget(0, 1));
        auto* b = qobject_cast<QKeySequenceEdit*>(table->cellWidget(3, 1));
        const auto previous = b->keySequence();
        a->setKeySequence(QKeySequence(Qt::Key_F12));
        b->setKeySequence(a->keySequence());
        bool rejected = false;
        try {
            (void)read_host_bindings_editor(page.get());
        } catch (const Fault& error) {
            const auto details = QString::fromUtf8(error.what());
            rejected = details.contains(table->item(0, 0)->text()) &&
                       details.contains(table->item(3, 0)->text());
        }
        require(rejected && table->currentRow() == 0 && !a->toolTip().isEmpty() &&
                    a->toolTip() == b->toolTip(),
                "Show both sides of a shortcut conflict");
        b->setKeySequence(previous);
        require(a->toolTip().isEmpty() && b->toolTip().isEmpty(), "Clear repaired conflict");
    }
    const auto digest = sha256(rom);
    remember_acquired_rom_family(digest, "Gy363007");
    require(acquired_rom_family(digest) == "Gy363007", "Capture family bound to exact ROM");
    remember_acquired_rom_family(digest, "Gy362000");
    require(acquired_rom_family(digest) == "Gy363007", "Reject invalid capture identifiers");
    const auto white = QStringLiteral("builtin:variant/9750-white-sh4");
    {
        CalculatorWindow real(std::make_unique<Machine>(rom), QStringLiteral("first.bin"));
        require(real.current_skin_path() == QString::fromLatin1(default_skin_path),
                "Captured model used at startup");
        QAction* manual = nullptr;
        for (auto* candidate : real.findChildren<QAction*>())
            if (candidate->data().toString() == white)
                manual = candidate;
        require(manual, "Manual appearance menu action exists");
        auto* automatic = real.findChild<QAction*>(QStringLiteral("automatic-skin"));
        require(automatic && automatic->isChecked(), "Auto match initially selected");
        QTimer::singleShot(0, &real, [&] {
            if (auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget())) {
                auto* box = dialog->findChild<QDialogButtonBox*>();
                if (box && box->button(QDialogButtonBox::Ok)->text() == ui("Apply skin") &&
                    box->button(QDialogButtonBox::Cancel)->text() == ui("Close"))
                    dialog->accept();
                else
                    dialog->reject();
            }
        });
        real.findChild<QAction*>(QStringLiteral("manage-skins"))->trigger();
        require(automatic->isChecked(), "Applying the current skin preserves ROM matching");
        require(!manual->actionGroup() && !automatic->actionGroup(),
                "Skin selection uses ordinary check marks rather than exclusive radio marks");
        manual->trigger();
        require(real.current_skin_path() == white && !automatic->isChecked() && manual->isChecked(),
                "Manual appearance override disables automatic matching");
    }
    {
        CalculatorWindow renamed(std::make_unique<Machine>(rom), QStringLiteral("renamed.bin"));
        auto* automatic = renamed.findChild<QAction*>(QStringLiteral("automatic-skin"));
        require(renamed.current_skin_path() == white && automatic && !automatic->isChecked(),
                "Same ROM retains manual appearance mode");
        renamed.use_automatic_skin();
        require(renamed.current_skin_path() == QString::fromLatin1(default_skin_path) &&
                    automatic->isChecked(),
                "Clear per-ROM override and re-enable automatic matching");
    }
    {
        CalculatorWindow primary;
        primary.show();
        const auto existing = QApplication::topLevelWidgets();
        for (auto* candidate : primary.findChildren<QAction*>()) {
            if (candidate->shortcut() == QKeySequence(QKeySequence::New)) {
                candidate->trigger();
                break;
            }
        }
        CalculatorWindow* secondary = nullptr;
        for (auto* widget : QApplication::topLevelWidgets())
            if (!existing.contains(widget) && dynamic_cast<CalculatorWindow*>(widget))
                secondary = static_cast<CalculatorWindow*>(widget);
        require(secondary && secondary->isVisible(), "Second window for independent layout");
        // The default layout may already be the developer workspace. Choose
        // both presets so the comparison never depends on screen geometry.
        primary.calculator_layout();
        secondary->developer_layout();
        primary.close();
        const auto layout = settings.value(QStringLiteral("window/layout")).toByteArray();
        require(!layout.isEmpty() && layout != secondary->saveState(1), "Distinct startup layout");
        const auto last_layout = secondary->saveState(1);
        secondary->close();
        require(settings.value(QStringLiteral("window/layout")).toByteArray() == last_layout,
                "The last window closed supplies the startup layout");
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    }
    auto different = rom;
    different.at(gii_sh4a.flash_bytes - 1) = 0x5a;
    require(acquired_rom_family(sha256(different)).empty(),
            "Capture evidence cannot leak to another ROM");
    {
        CalculatorWindow other(std::make_unique<Machine>(different),
                               QStringLiteral("different.bin"));
        require(other.current_skin_path() == QStringLiteral("builtin:variant/9750-sh4"),
                "Independent ROM still matches automatically");
    }
    settings.clear();
}
void program_editor_test(CalculatorWindow& window, const QTemporaryDir& folder) {
    const auto capture_dir = qEnvironmentVariable("EMU98_QT_TEST_PROGRAM_CAPTURE");
    const auto previous = active_language();
    if (!capture_dir.isEmpty())
        require(set_ui_language(QStringLiteral("zh_CN"), false), "Program language");
    auto* menu = window.findChild<QAction*>(QStringLiteral("program-editor"));
    require(menu, "Program editor in Tools");
    menu->trigger();
    auto* form = window.findChild<QMainWindow*>(QStringLiteral("program-editor-window"));
    require(form && form->isVisible(), "Program editor opened");
    const auto capture = [&](const QString& name) {
        QApplication::processEvents();
        if (!capture_dir.isEmpty())
            require(form->grab().save(QDir(capture_dir).filePath(name)), "Program capture");
    };
    auto* code = form->findChild<QPlainTextEdit*>(QStringLiteral("program-source"));
    const auto lang = [&code] { return dynamic_cast<CodeEditor*>(code)->language_id(); };
    auto* save = form->findChild<QAction*>(QStringLiteral("program-save"));
    auto* toggle = form->findChild<QAction*>(QStringLiteral("program-breakpoint"));
    require(code && !form->findChild<QWidget*>("program-language") &&
                !form->findChild<QWidget*>("program-path") && save && toggle &&
                form->findChild<QAction*>(QStringLiteral("program-external")),
            "Program tools");
    auto* basic_editor = dynamic_cast<CodeEditor*>(code);
    require(basic_editor && form->findChild<QToolButton*>(QStringLiteral("program-characters")),
            "Native BASIC palette");
    basic_editor->edit_breakpoint(1);
    auto* condition_field =
        dynamic_cast<CodeEditor*>(form->findChild<QPlainTextEdit*>("breakpoint-condition"));
    require(condition_field && condition_field->token_editor() &&
                condition_field->glyphs().available() == basic_editor->glyphs().available() &&
                condition_field->findChild<QCompleter*>(),
            "BASIC breakpoint expressions use the same calculator font and completion");
    form->findChild<QToolButton*>("insert-≥")->click();
    require(condition_field->toPlainText() == "≥" && code->toPlainText().isEmpty(),
            "Route calculator symbols to the open breakpoint field");
    form->findChild<QFrame*>("breakpoint-widget")->findChild<QToolButton*>()->click();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    const auto tools = form->findChild<QToolBar*>()->actions();
    const auto wrap_at = tools.indexOf(form->findChild<QAction*>("program-wrap"));
    require(wrap_at > 0 && wrap_at + 2 < tools.size() && tools[wrap_at - 1]->isSeparator() &&
                tools[wrap_at + 1]->isSeparator() &&
                tools[wrap_at + 2]->objectName() == "program-send",
            "Word wrap is a separate group just before Send");
    const auto spaces = folder.filePath("draft %l.lua");
    const auto native = QDir::toNativeSeparators(spaces);
    require(external_editor_arguments("--goto %f:%l:%c", spaces, 7, 11) ==
                    QStringList{"--goto", native + ":7:11"} &&
                external_editor_arguments("--title \"My editor\"", spaces, 7, 11) ==
                    QStringList{"--title", "My editor", native},
            "External editor arguments preserve spaces and literal placeholders in file names");
    const auto initial_size = code->font().pointSize();
    const auto wheel = [&](int delta) {
        QWheelEvent roll(QPointF(16, 16), QPointF(16, 16), {}, QPoint(0, delta), Qt::NoButton,
                         Qt::ControlModifier, Qt::NoScrollPhase, false);
        QApplication::sendEvent(code->viewport(), &roll);
    };
    wheel(60);
    wheel(60);
    require(code->font().pointSize() == initial_size + 1,
            "Ctrl+wheel includes high resolution deltas");
    wheel(-120);
    require(code->font().pointSize() == initial_size, "Ctrl+wheel restores editor scale");
    code->setPlainText(QStringLiteral("If A\nThen 1→B\nElse\n2→B\nIfEnd"));
    basic_editor->toggle_fold(0);
    require(!code->document()->findBlockByNumber(1).isVisible() &&
                code->document()->findBlockByNumber(2).isVisible() &&
                code->document()->findBlockByNumber(3).isVisible(),
            "Folding If keeps Else accessible");
    basic_editor->toggle_fold(0);
    code->moveCursor(QTextCursor::Start);
    QKeyEvent right(QEvent::KeyPress, Qt::Key_Right, Qt::NoModifier);
    QApplication::sendEvent(code, &right);
    require(code->textCursor().position() == 3, "Right crosses the entire If token");
    QKeyEvent removeToken(QEvent::KeyPress, Qt::Key_Backspace, Qt::NoModifier);
    QApplication::sendEvent(code, &removeToken);
    require(code->toPlainText().startsWith(QStringLiteral("A\n")), "Backspace deletes one token");
    code->clear();
    // Windows offscreen uses the FreeType backend, which can start without
    // any system fonts. Register one installed face for this process only.
#ifdef Q_OS_WIN
    if (QApplication::platformName() == QStringLiteral("offscreen") &&
        !QFontDatabase::hasFamily(QStringLiteral("Consolas"))) {
        const QDir root(qEnvironmentVariable("SystemRoot"));
        for (const auto& file :
             {QStringLiteral("Fonts/consola.ttf"), QStringLiteral("Fonts/arial.ttf"),
              QStringLiteral("Fonts/segoeui.ttf")}) {
            if (QFontDatabase::addApplicationFont(root.filePath(file)) >= 0)
                break;
        }
    }
#endif
    const char* theme_failure = "Open editor preferences with built-in and user themes";
    // A portable scheme can contain a font absent on the current machine.
    const auto theme = new_resource_path("editor", "Font test");
    write_resource(theme, R"(<plist version="1.0"><dict><key>name</key><string>Font test</string>
<key>settings</key><array><dict><key>settings</key><dict>
<key>foreground</key><string>#333333</string><key>background</key><string>#FFFFFF</string>
</dict></dict><dict><key>scope</key><string>comment</string><key>settings</key><dict>
<key>fontName</key><string>Emu98MissingFont</string>
</dict></dict></array></dict></plist>)");
    QString family;
    auto* editor_prefs = form->findChild<QAction*>(QStringLiteral("program-preferences"));
    require(editor_prefs, "Editor settings in the toolbar");
    QTimer::singleShot(0, form, [&] {
        auto* prefs = qobject_cast<QDialog*>(QApplication::activeModalWidget());
        if (!prefs)
            return;
        auto* basic = prefs->findChild<QComboBox*>("editor-theme-casio-basic");
        auto* python = prefs->findChild<QComboBox*>("editor-theme-casio-python");
        auto* lua_theme = prefs->findChild<QComboBox*>("editor-theme-lua");
        auto* manage = prefs->findChild<QPushButton*>("manage-editor-casio-python");
        auto* color_section = prefs->findChild<QWidget*>("editor-color-section");
        auto* python_section = prefs->findChild<QWidget*>("editor-python-section");
        if (basic && python && lua_theme && manage && color_section && python_section &&
            color_section->isAncestorOf(python) &&
            python_section->findChild<QCheckBox*>("editor-inlay-types") && basic->isVisible() &&
            basic->count() >= 21 && python->findText("Catppuccin Mocha") >= 0 &&
            lua_theme->findText(QStringLiteral("Rosé Pine Dawn")) >= 0 &&
            python->findData(theme) >= 0) {
            if (!capture_dir.isEmpty())
                require(prefs->grab().save(QDir(capture_dir).filePath("editor-page.png")),
                        "Editor preferences capture");
            const auto before = editor_selections();
            python->setCurrentIndex(python->findData(theme));
            const bool staged =
                editor_selections() == before && basic->currentData() == before[0] &&
                lua_theme->currentData() == before[1] && python->currentData() != before[2];
            theme_failure = "Stage a Python theme independently of BASIC and Lua settings";
            if (!staged) {
                prefs->reject();
                return;
            }
            theme_failure = "Open the editor theme manager and its color table";
            QTimer::singleShot(0, prefs, [&] {
                if (auto* manager = qobject_cast<QDialog*>(QApplication::activeModalWidget())) {
                    auto* table = manager->findChild<QTableWidget*>("editor-colors");
                    auto* buttons = manager->findChild<QDialogButtonBox*>();
                    if (manager->objectName() != "editor-manager" || !table ||
                        table->rowCount() != int(Ink::count) || table->columnCount() != 4 ||
                        !buttons) {
                        manager->reject();
                        return;
                    }
                    auto* syntax = manager->findChild<QComboBox*>("editor-theme-language");
                    auto* schemes = manager->findChild<QListWidget*>("editor-manager-list");
                    if (!syntax || syntax->currentIndex() != 0 || !schemes ||
                        !schemes->currentItem() || schemes->currentItem()->text() != "Font test") {
                        theme_failure = "Open the selected Python scheme and sample";
                        manager->reject();
                        return;
                    }
                    for (const int index : {0, 2, 1}) {
                        syntax->setCurrentIndex(index);
                        const auto id = index == 0   ? "editor-theme-preview"
                                        : index == 1 ? "editor-theme-basic-preview"
                                                     : "editor-theme-lua-preview";
                        auto* preview = manager->findChild<QPlainTextEdit*>(id);
                        auto* lines =
                            preview ? preview->findChild<QWidget*>("code-line-numbers") : nullptr;
                        if (preview)
                            preview->selectAll();
                        if (!preview || !lines || !lines->isVisibleTo(manager) ||
                            !preview->isReadOnly() || preview->blockCount() < 3 ||
                            !preview->textCursor().hasSelection()) {
                            theme_failure = "Line numbers and text selection in each scheme sample";
                            manager->reject();
                            return;
                        }
                    }
                    const int original_row = schemes->currentRow();
                    syntax->setCurrentIndex(1);
                    schemes->setCurrentRow(1);
                    auto* sample = dynamic_cast<CodeEditor*>(
                        manager->findChild<QPlainTextEdit*>("editor-theme-basic-preview"));
                    if (!sample || sample->isHidden() || !sample->token_editor() ||
                        sample->glyphs().available() != basic_editor->glyphs().available()) {
                        theme_failure = "Keep the BASIC preview and active ROM font across schemes";
                        manager->reject();
                        return;
                    }
                    schemes->setCurrentRow(original_row);
                    table = manager->findChild<QTableWidget*>("editor-colors");
                    for (const auto role :
                         {Ink::text, Ink::keyword, Ink::builtin, Ink::inlay_type}) {
                        auto* box = qobject_cast<QComboBox*>(table->cellWidget(int(role), 2));
                        if (!box || box->count() < 2) {
                            theme_failure = box ? "No selectable font in the Qt font database"
                                                : "Missing font control for an editor role";
                            manager->reject();
                            return;
                        }
                        // Select the same installed family for every role, independent of
                        // the platform's sorting order and any unavailable saved names.
                        if (family.isEmpty()) {
                            const auto preferred = box->findText(QStringLiteral("Consolas"));
                            family = box->itemText(preferred > 0 ? preferred : 1);
                        }
                        const auto index = box->findText(family);
                        if (index <= 0 || !QFontDatabase::hasFamily(family)) {
                            theme_failure = "All theme roles must offer the installed family";
                            manager->reject();
                            return;
                        }
                        box->setCurrentIndex(index);
                    }
                    theme_failure = nullptr;
                    buttons->button(QDialogButtonBox::Ok)->click();
                }
            });
            manage->click();
        }
        if (prefs)
            prefs->reject();
    });
    editor_prefs->trigger();
    if (theme_failure)
        throw Fault(theme_failure);
    const auto originals = editor_selections();
    save_colors({theme, theme, theme});
    QTextDocument signature;
    CodeHint tip;
    tip.signature = "def add(x, y)";
    signature.setHtml(hints::markup(tip, "casio-python"));
    const auto token = signature.find("def").charFormat();
    code->setPlainText("Locate 1,1,2");
    const auto formats = code->document()->firstBlock().layout()->formats();
    require(std::ranges::any_of(formats,
                                [&](const auto& span) {
                                    return span.start == 0 && span.length >= 6 &&
                                           span.format.property(QTextFormat::FontFamilies)
                                               .toStringList()
                                               .contains(family);
                                }),
            "BASIC Locate uses the theme's built-in font");
    code->clear();
    require(ink_style(Ink::keyword, "lua").family == family &&
                basic_editor->hint_font().family() == family &&
                token.property(QTextFormat::FontFamilies).toStringList().contains(family) &&
                ink_style(Ink::comment, "casio-python").family.isEmpty() &&
                read_resource(theme, 512 * 1024).contains("Emu98MissingFont"),
            "Theme fonts survive save, rendering and missing font fallback");
    save_colors(originals);
    require(QFile::remove(resource_path(theme)), "Remove temporary editor theme");
    const auto archive = make_basic_program("SUM", "0→S\nFor 1→I To 10\nS+I→S\nNext\nS");
    const auto path = folder.filePath("SUM.g1m");
    write_resource(path, QByteArray(reinterpret_cast<const char*>(archive.data.data()),
                                    qsizetype(archive.data.size())));
    window.open_program_editor(path, {}, 3);
    require(lang() == "casio-basic" && code->textCursor().blockNumber() == 2 &&
                code->toPlainText().startsWith("0→S"),
            "Decode BASIC to source lines");
    toggle->trigger();
    code->moveCursor(QTextCursor::End);
    auto* display = form->findChild<QToolButton*>(QStringLiteral("insert-◢"));
    require(display, "Calculator symbols");
    display->click();
    require(form->isWindowModified(), "Editing marks a program dirty");
    save->trigger();
    QFile saved(path);
    require(saved.open(QIODevice::ReadOnly) && !form->isWindowModified(), "Save BASIC");
    const auto bytes = saved.readAll();
    require(open_basic_archive(std::span(reinterpret_cast<const u8*>(bytes.constData()),
                                         std::size_t(bytes.size())))
                .at(0)
                .source.ends_with("S◢"),
            "Save a native BASIC token");
    capture("basic.png");
    auto* new_menu = form->findChild<QAction*>("program-new")->menu();
    require(new_menu && new_menu->actions().front()->text() == "Lua" &&
                !new_menu->actions().back()->isVisible(),
            "Lua first, Python hidden without guest support");
    auto* basic_name = form->findChild<QLineEdit*>("program-name");
    require(basic_name && !basic_name->isReadOnly(), "A saved BASIC program can be renamed");
    saved.close();
    basic_name->setText("RENAME");
    save->trigger();
    require(saved.open(QIODevice::ReadOnly), "Read back renamed program");
    const auto renamed = saved.readAll();
    require(open_basic_archive(std::span(reinterpret_cast<const u8*>(renamed.constData()),
                                         std::size_t(renamed.size())))
                    .at(0)
                    .name == "RENAME",
            "Rename the native program record");
    for (int i : {1, 2}) {
        const auto plain = folder.filePath(QStringLiteral("LONGNAME%1.bas").arg(i));
        write_resource(plain, "A+1");
        window.open_program_editor(plain);
        require(basic_name->text().size() == 8 && basic_name->text().endsWith(QString::number(i)),
                "Preserve distinguishing suffixes in suggested BASIC names");
    }
    const auto script_path = folder.filePath("editor.lua");
    write_resource(script_path, "press \"SHIFT\"\nrun(1000)\nrelease \"SHIFT\"\n");
    window.open_program_editor(script_path, {}, 2);
    require(lang() == "lua" && code->textCursor().blockNumber() == 1 && !toggle->isEnabled() &&
                !form->findChild<QAction*>("program-send")->isVisible(),
            "Edit scripts in the same window with calculator-only actions hidden");
    code->moveCursor(QTextCursor::End);
    code->insertPlainText("assert(calc.cpu.pc >= 0)\n");
    save->trigger();
    require(read_resource(script_path, 1024).endsWith("assert(calc.cpu.pc >= 0)\n"),
            "Save a Lua script");
    window.open_program_editor(script_path, "wait(duration.ms(10))", 2);
    require(!form->isWindowModified() && code->toPlainText().contains("assert(calc.cpu"),
            "A cached script preview cannot replace a newer save");
    window.open_program_editor(path);
    require(lang() == "casio-basic" && toggle->isEnabled() &&
                basic_editor->breakpoint_lines() == QList<int>{3},
            "Return to a BASIC archive with its own breakpoints");
    auto* tabs = form->findChild<QTabBar*>("program-tabs");
    auto* bundle_tree = form->findChild<QTreeWidget*>("program-bundle");
    require(tabs && bundle_tree && tabs->count() >= 4 &&
                !tabs->tabIcon(tabs->currentIndex()).isNull() && tabs->currentIndex() >= 0 &&
                tabs->tabToolTip(tabs->currentIndex()) == QDir::toNativeSeparators(path),
            "File tabs show language icons and full paths");
    const int before_drop = tabs->count();
    const auto first_tab = tabs->currentIndex();
    const auto draft = code->toPlainText();
    code->moveCursor(QTextCursor::End);
    code->insertPlainText("\n8→X");
    const auto bundle_path = folder.filePath("multi.G2M");
    const std::array programs{make_basic_program("LEFT", "1"), make_basic_program("RIGHT", "2")};
    const std::array picks{ProgramSelection{0, 0, "LEFT"}, ProgramSelection{1, 0, "RIGHT"}};
    auto bundle = select_program_archive(programs, picks);
    bundle.data[8] = u8(~0x62);
    bundle.data[21] = 1;
    write_resource(bundle_path, QByteArray(reinterpret_cast<const char*>(bundle.data.data()),
                                           qsizetype(bundle.data.size())));
    QMimeData dropped;
    dropped.setUrls({QUrl::fromLocalFile(script_path), QUrl::fromLocalFile(bundle_path)});
    QDragEnterEvent enter(QPoint(10, 10), Qt::CopyAction, &dropped, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(code->viewport(), &enter);
    QDropEvent drop(QPointF(10, 10), Qt::CopyAction, &dropped, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(code->viewport(), &drop);
    require(enter.isAccepted() && drop.isAccepted() && tabs->count() == before_drop + 1 &&
                bundle_tree->isVisible() && bundle_tree->topLevelItemCount() == 1 &&
                bundle_tree->topLevelItem(0)->childCount() == 2 && code->toPlainText() == "1",
            "Dropping files on the code view reuses an open tab and opens a G2M tree");
    auto* group = bundle_tree->topLevelItem(0);
    code->insertPlainText("3+");
    bundle_tree->setCurrentItem(group->child(1));
    require(tabs->count() == before_drop + 2 && code->toPlainText() == "2",
            "Select a second G2M record");
    code->insertPlainText("4+");
    save->trigger();
    bundle_tree->setCurrentItem(group->child(0));
    require(code->toPlainText() == "3+1" && form->isWindowModified(),
            "Preserve the first G2M draft");
    save->trigger();
    const auto revised = read_resource(bundle_path, 1024);
    const auto entries = open_basic_archive(
        std::span(reinterpret_cast<const u8*>(revised.data()), std::size_t(revised.size())));
    require(entries.size() == 2 && entries[0].source == "3+1" && entries[1].source == "4+2" &&
                u8(revised[8]) == u8(~0x62),
            "Saving the first tab retains edits to its sibling and G2M signature");
    capture("bundle.png");
    tabs->setCurrentIndex(first_tab);
    require(code->toPlainText() == draft + "\n8→X" && form->isWindowModified(),
            "Switch back to the original draft");
    code->undo();
    require(code->toPlainText() == draft && !form->isWindowModified(),
            "Each tab retains its own undo stack");
    window.open_program_editor("untitled:lua", "if calc.isOn then\n    tap \"SHIFT\"\nend");
    const int example = tabs->currentIndex();
    require(lang() == "lua" && form->isWindowModified() &&
                form->findChild<QAction*>("program-run-current") &&
                form->findChild<QAction*>("program-run-isolated"),
            "Lua examples have a session chooser");
    auto cap = code->document()->find("SHIFT");
    cap.setPosition(cap.selectionStart() + 2);
    require(!basic_editor->hint_at(cap).key_image.isNull(),
            "Show the physical key from the current skin");
    if (QFileInfo::exists(QCoreApplication::applicationDirPath() + "/runtime/emmylua_ls") ||
        QFileInfo::exists(QCoreApplication::applicationDirPath() + "/runtime/emmylua_ls.exe")) {
        auto call = code->document()->find("tap");
        call.setPosition(call.selectionStart() + 1);
        const auto doc = basic_editor->hint_at(call);
        require(doc.signature.contains("tap(") && !doc.description.isEmpty() &&
                    !doc.signature.contains("\x60\x60\x60"),
                "Render the Lua host signature separately from its Markdown documentation");
    }
    capture("lua.png");
    tabs->moveTab(example, 0);
    require(tabs->currentIndex() == 0 && code->toPlainText().contains("SHIFT") &&
                form->isWindowModified(),
            "Reordering a tab retains its document");
    code->clear();
    tabs->tabCloseRequested(0);
    require(tabs->count() == before_drop + 2, "Close an example independently");
    for (const auto& dir : {QStringLiteral("one"), QStringLiteral("two")}) {
        require(QDir(folder.path()).mkdir(dir), "Distinct folders for duplicate names");
        const auto duplicate = folder.filePath(dir + "/demo.lua");
        write_resource(duplicate, "-- " + dir.toUtf8());
        window.open_program_editor(duplicate);
    }
    const int last = tabs->currentIndex();
    require(tabs->tabText(last).startsWith("demo.lua") && tabs->tabText(last).endsWith("two") &&
                tabs->tabText(last - 1).endsWith("one"),
            "Qualify matching names with the shortest unique path");
    capture("tabs.png");
    require(form->close(), "Close BASIC editor");
    CalculatorWindow offline(std::unique_ptr<Machine>{}, {}, true);
    const auto py = folder.filePath("series.py");
    const auto source =
        QByteArray("import math\r\n\r\ndef area(radius):\r\n    return math.pi * radius ** "
                   "2\r\n\r\nfor r in range(1, 6):\r\n    print(r, area(r))\r\n");
    write_resource(py, source);
    offline.open_program_editor(py, {}, 4);
    form = offline.findChild<QMainWindow*>(QStringLiteral("program-editor-window"));
    require(form, "Open a local file with no ROM attached");
    code = form->findChild<QPlainTextEdit*>(QStringLiteral("program-source"));
    save = form->findChild<QAction*>(QStringLiteral("program-save"));
    toggle = form->findChild<QAction*>(QStringLiteral("program-breakpoint"));
    require(code && save && toggle && lang() == "casio-python" &&
                code->textCursor().blockNumber() == 3,
            "Select Python source");
    auto* python_editor = dynamic_cast<CodeEditor*>(code);
    require(python_editor, "Python source editor");
    toggle->trigger();
    form->findChild<QAction*>("program-edit-breakpoint")->trigger();
    auto* condition = form->findChild<QPlainTextEdit*>("breakpoint-condition");
    require(condition && condition->isVisible(), "Edit a regular breakpoint in place");
    require(dynamic_cast<CodeEditor*>(condition) && condition->findChild<QCompleter*>(),
            "The breakpoint expression uses a code editor with completion");
    condition->setPlainText("radius > 2");
    capture("breakpoint.png");
    const auto before_condition = code->toPlainText();
    QKeyEvent submit_condition(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier,
                               QStringLiteral("\r"));
    QApplication::sendEvent(condition, &submit_condition);
    require(code->toPlainText() == before_condition,
            "Submitting a breakpoint condition cannot edit the program");
    require(python_editor->breakpoint_conditions().value(4).expression == "radius > 2",
            "Attach an expression to a regular breakpoint");
    code->moveCursor(QTextCursor::Start);
    code->insertPlainText("# header\n\n");
    require(python_editor->breakpoint_lines() == QList<int>{6} &&
                python_editor->breakpoint_conditions().value(6).expression == "radius > 2",
            "Move a Python breakpoint and its condition");
    code->undo();
    require(python_editor->breakpoint_lines() == QList<int>{4}, "Undo moves the breakpoint back");
    code->moveCursor(QTextCursor::End);
    code->insertPlainText("print(area(10))\n");
    save->trigger();
    QFile saved_py(py);
    require(saved_py.open(QIODevice::ReadOnly) &&
                saved_py.readAll() == source + "print(area(10))\r\n",
            "Preserve CRLF");
    offline.open_program_editor(script_path);
    require(lang() == "lua" && python_editor->breakpoint_lines().isEmpty() &&
                !form->findChild<QAction*>("program-debug")->isEnabled(),
            "Edit scripts offline without carrying over Python breakpoints");
    offline.open_program_editor(py);
    require(lang() == "casio-python" &&
                python_editor->breakpoint_conditions().value(4).expression == "radius > 2" &&
                code->toPlainText().endsWith("print(area(10))\n"),
            "Restore Python source and its conditional breakpoint after editing a script");
    const auto mixed = folder.filePath("mixed.py");
    const QByteArray original_mixed("a=1\nb=2\r\nc=3\r\n");
    write_resource(mixed, original_mixed);
    offline.open_program_editor(mixed);
    auto* new_name = form->findChild<QLineEdit*>("program-name");
    require(new_name, "Local script name");
    new_name->setText("newfile.py");
    code->moveCursor(QTextCursor::End);
    code->insertPlainText("d=4\n");
    const auto native_dialogs = QApplication::testAttribute(Qt::AA_DontUseNativeDialogs);
    QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
    QTimer::singleShot(0, form, [] {
        if (auto* picker = qobject_cast<QFileDialog*>(QApplication::activeModalWidget()))
            static_cast<QDialog*>(picker)->accept();
    });
    save->trigger();
    QApplication::setAttribute(Qt::AA_DontUseNativeDialogs, native_dialogs);
    require(read_resource(mixed, 1024) == original_mixed &&
                read_resource(folder.filePath("newfile.py"), 1024) ==
                    "a=1\r\nb=2\r\nc=3\r\nd=4\r\n",
            "Save under a new name with the majority EOL");
    const auto tie = folder.filePath("tie.py");
    write_resource(tie, QByteArray("a=1\r\nb=2\n"));
    offline.open_program_editor(tie);
    code->moveCursor(QTextCursor::End);
    code->insertPlainText("d=4\n");
    save->trigger();
    require(read_resource(tie, 1024) == "a=1\nb=2\nd=4\n", "Equal CRLF and LF counts select LF");
    offline.open_program_editor(py, {}, 4);
    code->moveCursor(QTextCursor::End);
    capture("python.png");
    auto at = code->document()->find(QStringLiteral("area(r)"));
    require(!at.isNull(), "Find Python call");
    at.setPosition(at.selectionStart() + 2);
    const auto pos = code->cursorRect(at).center();
    QMouseEvent pointAtDef(QEvent::MouseMove, QPointF(pos),
                           QPointF(code->viewport()->mapToGlobal(pos)), Qt::NoButton, Qt::NoButton,
                           Qt::ControlModifier);
    QApplication::sendEvent(code->viewport(), &pointAtDef);
    const auto links = code->extraSelections();
    require(std::ranges::any_of(links,
                                [](const auto& link) {
                                    return link.cursor.selectedText() == "area" &&
                                           link.format.underlineStyle() ==
                                               QTextCharFormat::SingleUnderline;
                                }),
            "Ctrl hover underlines the definition link");
    require(code->viewport()->cursor().shape() == Qt::PointingHandCursor,
            "Ctrl hover indicates a definition");
    capture("link.png");
    QKeyEvent releaseControl(QEvent::KeyRelease, Qt::Key_Control, Qt::NoModifier);
    QApplication::sendEvent(code, &releaseControl);
    require(code->viewport()->cursor().shape() == Qt::IBeamCursor,
            "Release restores the text cursor");
    code->insertPlainText("if r == \"#\": # note");
    QKeyEvent newline(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier, QStringLiteral("\r"));
    QApplication::sendEvent(code, &newline);
    require(code->toPlainText().endsWith("if r == \"#\": # note\n    "),
            "Python indentation ignores comment markers in strings");
    code->undo();
    code->undo();
    require(!form->isWindowModified(), "Undo indentation and previous block");
    {
        const auto prior = code->toPlainText();
        auto range = code->textCursor();
        range.setPosition(code->document()->findBlockByNumber(2).position());
        range.setPosition(0, QTextCursor::KeepAnchor);
        code->setTextCursor(range);
        QKeyEvent tab(QEvent::KeyPress, Qt::Key_Tab, Qt::NoModifier);
        QKeyEvent backtab(QEvent::KeyPress, Qt::Key_Backtab, Qt::ShiftModifier);
        QApplication::sendEvent(code, &tab);
        const auto indented = code->toPlainText();
        require(indented.startsWith("    import math\n    \ndef area") &&
                    code->textCursor().position() == 0 && code->textCursor().hasSelection(),
                "Indent a backwards selection without consuming the following row");
        QApplication::sendEvent(code, &backtab);
        require(code->toPlainText() == prior, "Unindent the same rows");
        code->undo();
        require(code->toPlainText() == indented, "Undo outdent in one edit");
        code->undo();
        require(code->toPlainText() == prior, "Undo indent in one edit");
        code->setTextCursor(code->document()->find("radius"));
        const auto original_selection = code->textCursor();
        const int scroll = code->verticalScrollBar()->value();
        form->findChild<QAction*>("program-find")->trigger();
        auto* find = form->findChild<QLineEdit*>("find-text");
        auto* count = form->findChild<QLabel*>("find-count");
        require(find && find->isVisible() && find->text() == "radius", "Seed inline search");
        find->setText("missing_symbol_xyz");
        require(code->textCursor().position() == original_selection.position() &&
                    code->textCursor().anchor() == original_selection.anchor() &&
                    code->verticalScrollBar()->value() == scroll && count &&
                    count->text() == ui("No matches"),
                "Unsuccessful find preserves selection and viewport");
        form->findChild<QAction*>("program-replace")->trigger();
        auto* replace = form->findChild<QLineEdit*>("replace-text");
        require(replace && replace->isVisible(), "Expand inline replace");
        find->setText("radius");
        replace->setText("length");
        capture("replace.png");
        form->findChild<QToolButton*>("replace-once")->click();
        require(code->toPlainText().count("length") == 1 &&
                    code->textCursor().selectedText() == "radius",
                "Replace and advance");
        code->undo();
        form->findChild<QToolButton*>("find-regex")->click();
        find->setText("(radi)us");
        replace->setText("$1i");
        form->findChild<QToolButton*>("replace-all")->click();
        require(code->toPlainText().count("radii") == 2 && !code->toPlainText().contains("radius"),
                "Replace all with captured text");
        code->undo();
        require(code->toPlainText() == prior, "Undo replace all in one step");
        form->findChild<QToolButton*>("find-close")->click();
        require(!find->isVisible(), "Dismiss inline search");
        code->moveCursor(QTextCursor::Start);
        auto* next_match = form->findChild<QAction*>("program-next");
        next_match->trigger();
        const int first_match = code->textCursor().selectionStart();
        require(code->textCursor().selectedText() == "radius" && !find->isVisible(),
                "Resume the last regular expression after closing find");
        next_match->trigger();
        require(code->textCursor().selectionStart() > first_match, "F3 advances");
        form->findChild<QAction*>("program-previous")->trigger();
        require(code->textCursor().selectionStart() == first_match, "Shift+F3 goes back");
        auto* wrap = form->findChild<QAction*>("program-wrap");
        const auto saved_mode = code->lineWrapMode();
        wrap->trigger();
        require(code->lineWrapMode() != saved_mode && code->toPlainText() == prior &&
                    QSettings().value("editor/wordWrap").toBool() == wrap->isChecked(),
                "Toggling word wrap changes layout only");
        wrap->trigger();
    }
    const auto plus = folder.filePath("plus.py");
    write_resource(plus, QByteArray("def add(x: int, y: int):\n    return x+"));
    offline.open_program_editor(plus, {}, 2);
    code->moveCursor(QTextCursor::End);
    QKeyEvent inputY(QEvent::KeyPress, Qt::Key_Y, Qt::NoModifier, QStringLiteral("y"));
    QApplication::sendEvent(code, &inputY);
    auto* completion = code->findChild<QCompleter*>("code-completion");
    require(code->toPlainText().endsWith("x+y") && completion && !completion->popup()->isVisible(),
            "Do not replace an exact Python parameter with yield");
    capture("add.png");
    save->trigger();
    require(code->font().pointSize() == initial_size, "BASIC and Python use one initial scale");
    const auto signatures = folder.filePath("tips.py");
    write_resource(
        signatures,
        QByteArray("def calc(a: int, b: str = 'a,b'):\n    return a\n\ncalc(len('x,y'), "));
    offline.open_program_editor(signatures, {}, 4);
    code->moveCursor(QTextCursor::End);
    QKeyEvent parameters(QEvent::KeyPress, Qt::Key_Space, Qt::ControlModifier | Qt::ShiftModifier);
    QApplication::sendEvent(code, &parameters);
    auto* hint = code->findChild<QTextBrowser*>("code-signature");
    const auto emphasized = [&](const QString& word) {
        auto found = hint->document()->find(word, QTextDocument::FindWholeWords);
        if (found.isNull())
            return false;
        found.setPosition(found.selectionStart() + 1);
        return found.charFormat().fontWeight() >= QFont::Bold;
    };
    require(hint && hint->isVisible() && hint->toPlainText().contains("calc(") && emphasized("b") &&
                !emphasized("a"),
            "Signature parameter after a nested call");
    auto keyword = hint->document()->find("def");
    auto function = hint->document()->find("calc");
    require(!keyword.isNull() && !function.isNull() &&
                keyword.charFormat().foreground().color() == ink(Ink::keyword, "casio-python") &&
                function.charFormat().foreground().color() == ink(Ink::function, "casio-python"),
            "Hover signature uses editor scopes");
    QKeyEvent escape(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
    QApplication::sendEvent(code, &escape);
    require(!hint->isVisible(), "Escape dismisses signature help");
    const auto choices = folder.filePath("choices.py");
    write_resource(choices, QByteArray("def add(x: int, y: int): return x+y\n\nvalue = add(2, "));
    offline.open_program_editor(choices, {}, 3);
    code->moveCursor(QTextCursor::End);
    QApplication::sendEvent(code, &parameters);
    require(hint->isVisible() && emphasized("y") && hint->toPlainText().contains("-> int"),
            "ty infers the result and selects the second argument");
    if (!capture_dir.isEmpty())
        require(hint->grab().save(QDir(capture_dir).filePath("inferred.png")),
                "Capture inferred result");
    QApplication::sendEvent(code, &escape);
    code->insertPlainText("3)\nroot = sqr");
    const auto original = code->toPlainText();
    require(python_editor && form->findChild<QWidget*>("program-key-strip")->isHidden(),
            "Python has no calculator token strip");
    python_editor->set_type_hints(false);
    python_editor->set_type_hints(true);
    require(!python_editor->hints(0).isEmpty() && code->toPlainText() == original,
            "Type hints come from ty without changing the document");
    capture("inlays.png");
    python_editor->set_type_hints(false);
    require(python_editor->hints(0).isEmpty(), "Disable inferred type hints");
    QKeyEvent requestCompletion(QEvent::KeyPress, Qt::Key_Space, Qt::ControlModifier);
    QKeyEvent acceptCompletion(QEvent::KeyPress, Qt::Key_Tab, Qt::NoModifier);
    QApplication::sendEvent(code, &requestCompletion);
    require(completion->popup()->isVisible() && completion->currentCompletion() == "sqrt",
            "Complete calculator math.sqrt");
    QApplication::sendEvent(code, &acceptCompletion);
    require(code->toPlainText().startsWith("from math import sqrt\n") &&
                code->toPlainText().endsWith("root = sqrt"),
            "Apply the server import edit");
    code->undo();
    require(code->toPlainText() == original, "Undo the auto import with the name");
    code->setPlainText("forw");
    code->moveCursor(QTextCursor::Start);
    QKeyEvent downEnd(QEvent::KeyPress, Qt::Key_Down, Qt::NoModifier);
    QApplication::sendEvent(code, &downEnd);
    require(code->textCursor().atEnd(), "Down moves to the end of the last line");
    QApplication::sendEvent(code, &requestCompletion);
    require(completion->currentCompletion() == "forward", "Complete Graph turtle.forward");
    QApplication::sendEvent(code, &acceptCompletion);
    require(code->toPlainText() == "from turtle import forward\nforward",
            "An import at the first character precedes its use");
    code->setPlainText("if s == '#': # comment\n    x = foo + bar\n");
    python_editor->toggle_fold(0);
    require(!code->document()->findBlockByNumber(1).isVisible(), "Fold a quoted hash header");
    const auto diagnostic = [&](const char* shortcut) {
        for (auto* binding : code->findChildren<QShortcut*>())
            if (binding->key() == QKeySequence(QString::fromLatin1(shortcut)))
                binding->activated();
    };
    code->moveCursor(QTextCursor::Start);
    diagnostic("F8");
    require(code->textCursor().positionInBlock() == 3, "First language diagnostic");
    diagnostic("F8");
    require(code->textCursor().blockNumber() == 1 && code->textCursor().positionInBlock() == 8 &&
                code->textCursor().block().isVisible(),
            "F8 reveals a folded diagnostic");
    diagnostic("F8");
    require(code->textCursor().positionInBlock() == 14, "F8 visits another issue on the same line");
    diagnostic("Shift+F8");
    require(code->textCursor().positionInBlock() == 8, "Reverse diagnostic navigation");
    {
        const auto copy = folder.filePath("working.py");
        write_resource(copy, QByteArray("x\0=", 3));
        python_editor->watch_external(copy, code->toPlainText());
        auto* warning = code->findChild<QLabel*>("external-copy-warning");
        require(warning && !python_editor->read_external() && warning->isHidden() &&
                    !python_editor->read_external() && !warning->isHidden() &&
                    warning->text().contains("UTF-8") && code->toPlainText().startsWith("if s"),
                "Ignore a transient save and report a persistent external encoding error");
        write_resource(copy, QByteArray("import math as m\nx = m.sqrt(9)"));
        require(python_editor->read_external() && warning->isHidden(),
                "Resume reading the external working copy");
        python_editor->detach_external();
        auto where = code->document()->find("sqrt");
        where.setPosition(where.selectionStart() + 1);
        code->setTextCursor(where);
        form->findChild<QAction*>("program-help")->trigger();
        auto* reader = offline.findChild<QTextBrowser*>("manual-page");
        require(reader && reader->textCursor().selectedText() == "math.sqrt",
                "F1 resolves an aliased module to the exact manual signature");
        offline.findChild<QDialog*>("user-manual-dialog")->close();
        // Finish the focus transition before typing into the editor. A
        // pending window deactivation would dismiss the next completion.
        form->activateWindow();
        code->setFocus();
        QApplication::processEvents();
    }
    code->setPlainText("from typing import Literal\n\ndef set_mode(mode: Literal['graph', "
                       "'table']):\n    print(mode)\n\nset_mode(");
    code->moveCursor(QTextCursor::End);
    QKeyEvent quote(QEvent::KeyPress, Qt::Key_Apostrophe, Qt::NoModifier, "'");
    QApplication::sendEvent(code, &quote);
    require(completion->popup()->isVisible() && completion->completionCount() == 2,
            "Opening quote suggests only the allowed values");
    if (!capture_dir.isEmpty()) {
        capture("choices.png");
        require(completion->popup()->isVisible() &&
                    completion->popup()->grab().save(QDir(capture_dir).filePath("options.png")),
                "Capture Literal choices");
    }
    QApplication::sendEvent(code, &acceptCompletion);
    require(code->toPlainText().endsWith("'graph'") || code->toPlainText().endsWith("'table'"),
            "Insert a single quoted value");
    code->setPlainText("from typing import Literal\nMode = Literal['light-blue', "
                       "'light-green']\ndef pick(m: Mode): return m\npick('light-old')");
    auto partial = code->document()->find("light-old");
    partial.setPosition(partial.selectionStart() + 6);
    code->setTextCursor(partial);
    QApplication::sendEvent(code, &requestCompletion);
    require(completion->popup()->isVisible() && completion->completionCount() == 2,
            "Complete a hyphenated value in a type alias");
    QApplication::sendEvent(code, &acceptCompletion);
    require(code->toPlainText().endsWith("pick('light-blue')") ||
                code->toPlainText().endsWith("pick('light-green')"),
            "Replace a quoted value without duplicating its prefix or suffix");
    save->trigger();
    const QJsonArray param{QJsonObject{{"label", QJsonArray{1, 7}}}};
    const QJsonObject def{{"label", "(x: int)"}, {"parameters", param}};
    const auto indexed = hints::signature(QJsonObject{{"signatures", QJsonArray{def}}}, 0, "f");
    require(indexed.signature.mid(indexed.active_start,
                                  indexed.active_end - indexed.active_start) == "x: int",
            "Signature ranges refer to the original UTF-16 label");
    if (!capture_dir.isEmpty()) {
        const auto another = folder.filePath("opening.py");
        write_resource(another, QByteArray("pow(2, "));
        offline.open_program_editor(another, {}, 1);
        code->moveCursor(QTextCursor::End);
        QApplication::sendEvent(code, &parameters);
        QApplication::processEvents();
        require(hint->isVisible() && emphasized("y") && !hint->toPlainText().contains("mod=") &&
                    hint->grab().save(QDir(capture_dir).filePath("signature.png")),
                "Capture the second calculator pow argument");
        QApplication::sendEvent(code, &escape);
    }
    {
        bool literal = false;
        QTimer::singleShot(0, form, [&] {
            auto* picker = qobject_cast<QDialog*>(QApplication::activeModalWidget());
            if (!picker)
                return;
            auto* query = picker->findChild<QLineEdit*>("character-search");
            auto* grid = picker->findChild<QListWidget*>("character-grid");
            if (query && grid) {
                query->setText("x");
                literal = grid->currentItem() &&
                          grid->currentItem()->toolTip().startsWith("0x78 ") &&
                          grid->item(0)->isHidden();
                query->setText("0x41");
            }
            picker->accept();
        });
        require(pick_character(form, ProgramFont{}) == "A" && literal,
                "Search literal x and explicit character codes");
        const auto pending = folder.filePath("pending.py");
        write_resource(pending, QByteArray("n = 1\n"));
        offline.open_program_editor(pending);
        const auto copy = folder.filePath("pending-copy.py");
        python_editor->watch_external(copy, code->toPlainText());
        write_resource(copy, QByteArray("n = 2\n"));
        QTimer::singleShot(0, form, [] {
            if (auto* prompt = qobject_cast<QMessageBox*>(QApplication::activeModalWidget()))
                if (auto* button = prompt->button(QMessageBox::Cancel))
                    button->click();
        });
        require(!form->close() && form->isWindowModified() && code->toPlainText() == "n = 2\n",
                "Catch an external write before the polling timer on close");
        write_resource(copy, QByteArray("n = 3\n"));
        save->trigger();
        require(read_resource(pending, 100) == QByteArray("n = 3\n"),
                "Read an external edit before saving");
    }
    require(form->close(), "Close program editor");
    if (!capture_dir.isEmpty())
        require(set_ui_language(previous, false), "Restore program language");
}
void sd_image_drop_test(CalculatorWindow& window, const QTemporaryDir& folder) {
    const auto limit = Session::export_byte_limit;
    require(storage_export_limit_message(64, limit).isEmpty() &&
                storage_export_limit_message(65, 65).isEmpty() &&
                storage_export_limit_message(1, limit + 1).contains(display_size(limit + 1, 2)),
            "Export limits depend on byte count, not the number of files");
    auto* menu = window.findChild<QMenu*>(QStringLiteral("storage-menu"));
    auto* card = window.findChild<QMenu*>(QStringLiteral("sd-menu"));
    auto* mount = window.findChild<QAction*>(QStringLiteral("msc-mount"));
    auto* import = window.findChild<QAction*>(QStringLiteral("sd-import-files"));
    auto* sd_mount = window.findChild<QAction*>(QStringLiteral("sd-mount"));
    require(sd_mount && card && card->actions().contains(sd_mount) && sd_mount->icon().isNull(),
            "SD card has a separate mount command");
    require(menu && card && mount && import && !menu->actions().contains(import) &&
                card->actions().contains(import),
            "SD file import lives in the SD submenu");
    const auto actions = menu->actions();
    for (auto* action : {mount, card->menuAction()}) {
        const auto index = actions.indexOf(action);
        require(index >= 0 && index + 1 < actions.size() && actions[index + 1]->isSeparator(),
                "Storage menu volume boundaries");
    }
    for (const auto& suffix : {QStringLiteral("img"), QStringLiteral("vhd")}) {
        const auto path = folder.filePath(QStringLiteral("drop.") + suffix);
        FileSdImage::create(std::filesystem::path(path.toStdU16String()), 16 * 1024 * 1024);
        QMimeData mime;
        mime.setUrls({QUrl::fromLocalFile(path)});
        QDragEnterEvent enter(QPoint(10, 10), Qt::CopyAction, &mime, Qt::LeftButton,
                              Qt::NoModifier);
        QApplication::sendEvent(&window, &enter);
        require(enter.isAccepted(), "Recognize a dropped SD image");
        bool options = false;
        QTimer::singleShot(0, &window, [&] {
            if (auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget())) {
                options = dialog->objectName() == QStringLiteral("sd-open-mode") &&
                          dialog->findChild<QPushButton*>(QStringLiteral("sd-open-readonly")) &&
                          dialog->findChild<QPushButton*>(QStringLiteral("sd-open-direct")) &&
                          dialog->findChildren<QPushButton*>().size() == 3; // Includes Cancel.
                dialog->reject();
            }
        });
        QDropEvent drop(QPointF(10, 10), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(&window, &drop);
        require(drop.isAccepted() && options && !window.observation().sd_file_backed &&
                    window.observation().sd_present && !window.observation().sd_writable,
                "Cancelling either SD image format preserves the original read-only card");
    }
}

void sd_open_mode_test(const std::vector<u8>& rom, const QTemporaryDir& folder) {
    CalculatorWindow target(std::make_unique<Machine>(rom), {}, true);
    target.show();
    target.set_running(false);
    auto* tree = target.findChild<QTreeWidget*>(QStringLiteral("storage-tree"));
    const auto open = [&](const QString& file, const QString& choice, const QString& mode,
                          bool writable) {
        QMimeData mime;
        mime.setUrls({QUrl::fromLocalFile(folder.filePath(file))});
        QDragEnterEvent enter(QPoint(10, 10), Qt::CopyAction, &mime, Qt::LeftButton,
                              Qt::NoModifier);
        QApplication::sendEvent(&target, &enter);
        require(enter.isAccepted(), "SD attachment drag accepted");
        bool chosen = false, confirmed = false;
        QTimer driver;
        QObject::connect(&driver, &QTimer::timeout, &target, [&] {
            auto* modal = QApplication::activeModalWidget();
            if (auto* message = qobject_cast<QMessageBox*>(modal)) {
                if (auto* yes = message->button(QMessageBox::Yes)) {
                    confirmed = chosen;
                    yes->click();
                } else {
                    message->reject();
                }
            } else if (auto* dialog = qobject_cast<QDialog*>(modal)) {
                if (auto* button = dialog->findChild<QPushButton*>(choice)) {
                    chosen = true;
                    button->click();
                } else {
                    dialog->reject();
                }
            }
        });
        driver.start(10);
        QDropEvent drop(QPointF(10, 10), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(&target, &drop);
        driver.stop();
        const auto state = target.observation();
        const auto* root = tree ? tree->topLevelItem(0) : nullptr;
        require(drop.isAccepted() && chosen && !confirmed && state.sd_present &&
                    state.sd_writable == writable && state.sd_file_backed && root &&
                    root->text(0) == (writable ? ui("SD card") : ui("SD card (%1)").arg(mode)) &&
                    root->toolTip(0).contains(file),
                "Selected SD access mode matches the controller, title and backing file");
    };
    open(QStringLiteral("drop.img"), QStringLiteral("sd-open-direct"), ui("Read/write"), true);
    open(QStringLiteral("drop.vhd"), QStringLiteral("sd-open-readonly"), ui("Read-only"), false);
    target.close();
}

void write_test_program_bundle(const QString& g1_path) {
    // Two X programs in a single PROGRAM group, with different bodies ("1", "2").
    write_resource(g1_path,
                   QByteArray::fromHex(
                       "aaacbdaf90889a8dceffefffefff42feffffff83cb000000000000000000fffd"
                       "50524f4752414d00000000000000000000000002"
                       "73797374656d00005800000000000000010000000c000000000000000000000000003100"
                       "73797374656d00005800000000000000010000000c000000000000000000000000003200"));
}
void program_drop_test(CalculatorWindow& drop_window, const QString& g1_path) {
    const auto capture_dir = qEnvironmentVariable("EMU98_QT_TEST_IMPORT_CAPTURE");
    const auto previous_language = active_language();
    if (!capture_dir.isEmpty())
        require(set_ui_language(QStringLiteral("zh_CN"), false), "Chinese import preview");
    const auto capture = [&](QDialog* dialog, const QString& name) {
        if (!capture_dir.isEmpty())
            require(dialog->grab().save(QDir(capture_dir).filePath(name)), "Capture import UI");
    };
    write_test_program_bundle(g1_path);
    QMimeData g1_mime;
    g1_mime.setUrls({QUrl::fromLocalFile(g1_path)});
    QDragEnterEvent enter_g1(QPoint(10, 10), Qt::CopyAction, &g1_mime, Qt::LeftButton,
                             Qt::NoModifier);
    QApplication::sendEvent(&drop_window, &enter_g1);
    require(enter_g1.isAccepted(), "Uppercase G1M drop accepted");
    bool root_target = false, conflicts = false;
    QTimer::singleShot(0, &drop_window, [&] {
        if (auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget())) {
            auto* destinations =
                dialog->findChild<QComboBox*>(QStringLiteral("import-destination"));
            auto* programs = dialog->findChild<QLabel*>(QStringLiteral("g1m-program-count"));
            auto* icon = dialog->findChild<QLabel*>(QStringLiteral("g1m-program-icon"));
            root_target =
                programs && programs->text() == ui("BASIC programs: %1").arg(2) && icon &&
                !icon->pixmap().isNull() && destinations && destinations->count() == 2 &&
                destinations->itemText(0) == ui("Import into %1").arg(ui("Storage memory")) &&
                destinations->currentText() == ui("Import into %1").arg(ui("Main memory"));
            if (!root_target) {
                dialog->reject();
                return;
            }
            capture(dialog, QStringLiteral("import.png"));
            QTimer::singleShot(0, &drop_window, [&] {
                if (auto* picker = qobject_cast<QDialog*>(QApplication::activeModalWidget())) {
                    conflicts =
                        picker->objectName() == QStringLiteral("import-conflicts") &&
                        picker->findChild<QPushButton*>(QStringLiteral("conflict-replace")) &&
                        picker->findChild<QPushButton*>(QStringLiteral("conflict-skip")) &&
                        picker->findChild<QPushButton*>(QStringLiteral("conflict-copy")) &&
                        picker->findChild<QPushButton*>(QStringLiteral("conflict-compare"));
                    capture(picker, QStringLiteral("choices.png"));
                    picker->reject();
                }
            });
            dialog->accept();
        }
    });
    QDropEvent drop_g1(QPointF(10, 10), Qt::CopyAction, &g1_mime, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(&drop_window, &drop_g1);
    require(drop_g1.isAccepted() && root_target && conflicts && QFileInfo::exists(g1_path),
            "G1M bundle drop previews records, conflicts and both destinations");

    const auto decide = [&](const QString& choice, int versions = 0) {
        QTimer::singleShot(0, &drop_window, [choice, versions, &capture] {
            auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
            if (!dialog)
                return;
            auto* button = dialog->findChild<QPushButton*>(choice);
            if (!button) {
                dialog->reject();
                return;
            }
            button->click();
            if (!versions)
                return;
            auto* tree = dialog->findChild<QTreeWidget*>(QStringLiteral("conflict-versions"));
            auto* root = tree ? tree->topLevelItem(0) : nullptr;
            if (!root || root->childCount() != versions) {
                dialog->reject();
                return;
            }
            root->child(versions - 1)->setCheckState(0, Qt::Checked);
            if (versions == 3)
                capture(dialog, QStringLiteral("compare.png"));
            dialog->accept();
        });
    };
    QFile archive(g1_path);
    require(archive.open(QIODevice::ReadOnly), "Read test archive");
    const auto raw = archive.readAll();
    const std::vector<StorageFile> input{{"test.g1m", {raw.begin(), raw.end()}}};
    decide(QStringLiteral("conflict-skip"));
    auto first = prepare_main_import(drop_window, input, {g1_path}, {});
    require(first && first->files.size() == 1 && first->files.front().data.at(86) == '1',
            "Skip keeps the first incoming record in a bundle");
    first->files.front().name = "X.g1m";
    decide(QStringLiteral("conflict-replace"));
    const auto last = prepare_main_import(drop_window, input, {g1_path}, first->files);
    require(last && last->files.size() == 1 && last->files.front().data.at(86) == '2' &&
                last->replace == std::vector<std::string>{"X"},
            "Replace resolves existing and same-bundle names together");
    decide(QStringLiteral("conflict-copy"));
    const auto copies = prepare_main_import(drop_window, input, {g1_path}, first->files);
    require(copies && copies->replace.empty() && copies->files.size() == 1 &&
                inspect_g1m_programs(copies->files.front().data).at(0).name == "X_2" &&
                inspect_g1m_programs(copies->files.front().data).at(1).name == "X_3",
            "Create copies preserves all versions in a program bundle");
    decide(QStringLiteral("conflict-compare"), 2);
    const auto both = prepare_main_import(drop_window, input, {g1_path}, {});
    require(both && both->items == 2 && both->files.size() == 1 && both->replace.empty() &&
                inspect_g1m_programs(both->files.front().data).at(1).name == "X_2",
            "Keeping both creates a valid renamed native program");
    const std::vector<StorageFile> flash{{"APP.G1A", {1}}, {"app.g1a", {2}}};
    const QStringList sources{QStringLiteral("a/APP.G1A"), QStringLiteral("b/app.g1a")};
    const std::vector<UsbEntry> catalog{{"DIR", "App.G1A", 3}, {"DIR", "APP_2.G1A", 1}};
    decide(QStringLiteral("conflict-compare"), 3);
    const auto extra = prepare_storage_import(drop_window, flash, sources, false, "DIR", catalog);
    require(extra && extra->items == 1 && extra->files.size() == 1 &&
                extra->files.front().name == "app_3.g1a" &&
                extra->files.front().data.front() == 2 && extra->replace.empty(),
            "Compare distinguishes copies and avoids collisions on native storage");
    decide(QStringLiteral("conflict-replace"));
    const auto replaced = prepare_storage_import(drop_window, flash, sources, true, "DIR", catalog);
    require(replaced && replaced->files.size() == 1 && replaced->files.front().data.front() == 2 &&
                replaced->replace == std::vector<std::string>{"App.G1A"},
            "Replacement authorization preserves FAT destination spelling");
    decide(QStringLiteral("conflict-copy"));
    const auto fat_copies =
        prepare_storage_import(drop_window, flash, sources, true, "DIR", catalog);
    require(fat_copies && fat_copies->replace.empty() && fat_copies->files.size() == 2 &&
                fat_copies->files.at(0).name == "APP (2).G1A" &&
                fat_copies->files.at(1).name == "app (3).g1a",
            "Create copies accounts for case folding and all names in the incoming batch");
    const std::vector<CopyName> incoming{{QStringLiteral("SRC"), {}, 0, true}};
    const std::vector<CopyName> existing{{QStringLiteral("SRC"), {}, 0, true},
                                         {QStringLiteral("SRC_2"), {}, 4}};
    decide(QStringLiteral("conflict-copy"));
    const auto folder = resolve_copy_names(drop_window, NameRules::native, incoming, existing);
    require(folder && folder->size() == 1 && !folder->front().replace &&
                folder->front().name == QStringLiteral("SRC_3"),
            "A numbered folder copy also avoids existing files");
    decide(QStringLiteral("conflict-replace"));
    const auto merge = resolve_copy_names(drop_window, NameRules::fat, incoming, existing);
    require(merge && merge->size() == 1 && merge->front().replace == 0,
            "Merging a folder identifies the destination without deleting any children");
    const std::vector<CopyName> peers{{QStringLiteral("SRC"), {}, 0, true},
                                      {QStringLiteral("src"), {}, 0, true}};
    decide(QStringLiteral("conflict-replace"));
    const auto combined = resolve_copy_names(drop_window, NameRules::fat, peers, {});
    require(combined && combined->size() == 2 && combined->front().name == combined->back().name &&
                combined->front().index != combined->back().index,
            "A merged target includes children from every incoming folder");
    if (!capture_dir.isEmpty())
        require(set_ui_language(previous_language, false), "Restore UI after import capture");
}

void preference_test() {
    const QTemporaryDir settings_dir;
    require(settings_dir.isValid(), "Isolated preference store");
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settings_dir.path());
    QSettings::setPath(QSettings::IniFormat, QSettings::SystemScope, settings_dir.path());
    require(AppSettings().format() == QSettings::IniFormat &&
                QFileInfo(AppSettings().fileName()).absolutePath() == personalization_root() &&
                !AppSettings().fallbacksEnabled(),
            "All preference stores share the isolated user INI without native fallback");
    DisplayPreferences display;
    const auto id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    const LcdPalette custom{id, QStringLiteral("Test palette"), QColor(15, 25, 45),
                            QColor(240, 225, 200)};
    display.custom.push_back(custom);
    require(display.select(id), "Select a custom palette");
    display.toggle_backlight();
    require(display.current().backlit, "Illuminated palette selected");
    save_display_preferences(display, true);
    auto restored = load_display_preferences();
    require(restored.selected == id && restored.backlight_enabled && restored.custom.size() == 1,
            "Persistent palette library and independent backlight");
    const auto bundle = export_lcd_palettes(restored);
    DisplayPreferences imported;
    require(import_lcd_palettes(imported, bundle) && imported.custom.size() == 1 &&
                imported.custom.front().backlight == custom.backlight &&
                imported.custom.front().id == id,
            "LCD library bundle round trip");
    require(!import_lcd_palettes(imported, QByteArray("{}")) && imported.custom.size() == 1,
            "Reject invalid LCD bundle without changing library");
    restored.toggle_backlight();
    require(restored.current().foreground == custom.foreground &&
                restored.current().background == custom.background,
            "Restore custom colors after backlight");
    // Cancelling the editor must leave the original preferences untouched.
    std::array<u8, 1024> preview_frame{};
    preview_frame[0] = 0x80;
    preview_frame[1023] = 1;
    bool preview_ok = false;
    QObject preview_scope;
    QTimer::singleShot(0, &preview_scope, [&] {
        auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
        if (dialog) {
            auto* list = dialog->findChild<QListWidget*>(QStringLiteral("lcd-palette-list"));
            auto* preview = dialog->findChild<QLabel*>(QStringLiteral("lcd-palette-preview"));
            if (list && preview) {
                for (int i = 0; i < list->count(); ++i)
                    if (list->item(i)->data(Qt::UserRole).toString() == QStringLiteral("white"))
                        list->setCurrentRow(i);
                const auto image = preview->pixmap().toImage();
                preview_ok = list->count() == 6 && list->item(0)->flags() == Qt::NoItemFlags &&
                             list->item(4)->flags() == Qt::NoItemFlags &&
                             image.size() == QSize(128, 64).scaled(preview->contentsRect().size(),
                                                                   Qt::KeepAspectRatio) *
                                                 preview->devicePixelRatioF() &&
                             image.pixel(0, 0) == qRgb(0, 0, 0) &&
                             image.pixel(qRound(4 * preview->devicePixelRatioF()), 0) ==
                                 qRgb(255, 255, 255) &&
                             image.pixel(image.width() - 1, image.height() - 1) == qRgb(0, 0, 0);
                const auto capture = qEnvironmentVariable("EMU98_QT_TEST_PALETTE_CAPTURE");
                if (!capture.isEmpty())
                    preview_ok = preview_ok && dialog->grab().save(capture);
            }
            dialog->reject();
        }
    });
    require(!manage_display_palettes(nullptr, restored, preview_frame) && restored.selected == id &&
                preview_ok,
            "Current LCD pixel preview and transactional cancel");
    bool correct_filter = false;
    QTimer::singleShot(0, &preview_scope, [&] {
        auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
        if (!dialog)
            return;
        auto* preview = dialog->findChild<QLabel*>("lcd-palette-preview");
        if (preview) {
            const auto palette = restored.current();
            QImage frame(128, 64, QImage::Format_RGB32);
            frame.fill(palette.backlit ? palette.backlight : palette.background);
            frame.setPixelColor(0, 0, palette.foreground);
            frame.setPixelColor(127, 63, palette.foreground);
            const auto check_filter = [&] {
                const auto size =
                    frame.size().scaled(preview->contentsRect().size(), Qt::KeepAspectRatio);
                const auto scaled = pixels::preview(frame, size, preview->devicePixelRatioF(),
                                                    pixels::Filter::scale2x);
                const auto nearest = pixels::preview(frame, size, preview->devicePixelRatioF(),
                                                     pixels::Filter::nearest);
                return scaled.toImage() != nearest.toImage() &&
                       preview->pixmap().toImage() == scaled.toImage();
            };
            const auto initial = preview->pixmap().size();
            correct_filter = check_filter();
            dialog->resize(dialog->width() + 91, dialog->height() + 63);
            QApplication::processEvents();
            correct_filter =
                correct_filter && preview->pixmap().size() != initial && check_filter();
        }
        dialog->reject();
    });
    require(!manage_display_palettes(nullptr, restored, preview_frame, pixels::Filter::scale2x) &&
                correct_filter,
            "LCD scheme preview honors the staged scaling algorithm");
    bool live_ok = false;
    QObject live_scope;
    QTimer::singleShot(0, &live_scope, [&] {
        auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
        if (!dialog)
            return;
        auto* color_button =
            dialog->findChild<QPushButton*>(QStringLiteral("lcd-foreground-color"));
        auto* preview = dialog->findChild<QLabel*>(QStringLiteral("lcd-palette-preview"));
        if (color_button && preview && color_button->isEnabled()) {
            const auto original = preview->pixmap().toImage();
            QTimer::singleShot(0, dialog, [preview, &live_ok] {
                auto* picker = qobject_cast<QColorDialog*>(QApplication::activeModalWidget());
                if (!picker)
                    return;
                picker->setCurrentColor(QColor(18, 41, 95));
                auto* live = picker->findChild<QLabel*>(QStringLiteral("lcd-color-live-preview"));
                live_ok = !live && preview->pixmap().toImage().pixel(0, 0) == qRgb(18, 41, 95);
                picker->reject();
            });
            color_button->click();
            live_ok = live_ok && preview->pixmap().toImage() == original;
        }
        dialog->reject();
    });
    require(!manage_display_palettes(nullptr, restored, preview_frame) && live_ok,
            "Color picker updates LCD immediately and restores on cancel");
    const bool native_dialogs = QApplication::testAttribute(Qt::AA_DontUseNativeDialogs);
    QApplication::setAttribute(Qt::AA_DontUseNativeDialogs, true);
    // Creation starts from defaults, Save as duplicates the selected scheme.
    for (const auto copy : {false, true}) {
        for (bool confirm : {false, true}) {
            bool picker_ok = false;
            QObject create_scope;
            QTimer::singleShot(0, &create_scope, [&] {
                auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
                if (!dialog)
                    return;
                auto* create = dialog->findChild<QPushButton*>(copy ? "lcd-palette-save-as"
                                                                    : "lcd-palette-create");
                QTimer picker_timer;
                QElapsedTimer deadline;
                deadline.start();
                QObject::connect(&picker_timer, &QTimer::timeout, dialog, [&] {
                    auto* active = QApplication::activeModalWidget();
                    if (auto* input = qobject_cast<QInputDialog*>(active)) {
                        picker_ok = input->objectName() != QStringLiteral("resource-save-filename");
                        input->setTextValue(QStringLiteral("新 Test Palette!"));
                        if (confirm)
                            input->accept();
                        else
                            input->reject();
                    } else if (active != dialog && deadline.elapsed() > 4000) {
                        if (auto* other = qobject_cast<QDialog*>(active))
                            other->reject();
                    }
                });
                if (create) {
                    picker_timer.start(10);
                    create->click();
                    picker_timer.stop();
                }
                dialog->reject();
            });
            require(!manage_display_palettes(nullptr, restored, preview_frame) && picker_ok,
                    "New LCD palette uses one display-name dialog");
            const auto saved = QStringLiteral("data:user/lcd/新-test-palette.e98lcd");
            require(QFileInfo::exists(resource_path(saved)) == confirm,
                    "Cancelling a resource save creates no file");
            if (confirm) {
                const auto object =
                    QJsonDocument::fromJson(read_resource(saved, 64 * 1024)).object();
                require(object.value(QStringLiteral("name")).toString() ==
                            QStringLiteral("新 Test Palette!"),
                        "Save one named LCD scheme in the selected file");
                if (copy)
                    require(object.value("id").toString() != restored.selected &&
                                QColor(object.value("fg").toString()) ==
                                    restored.current().foreground &&
                                QColor(object.value("bg").toString()) ==
                                    restored.current().background,
                            "Save as preserves colors with a separate identity");
                require(QFile::remove(resource_path(saved)), "Remove temporary test LCD scheme");
            }
        }
    }
    QApplication::setAttribute(Qt::AA_DontUseNativeDialogs, native_dialogs);
    restored.custom.push_back(custom);
    save_display_preferences(restored, true);
    require(load_display_preferences().custom.size() == 1, "Reject duplicate palette IDs");
    QSettings settings;
    settings.clear();

    // Exercise the previous release's saved default layout, without touching
    // the real user's settings. Independently moved docks must survive reload.
    std::vector<u8> rom(gii_sh4a.flash_bytes, 0xff);
    std::copy_n("CASIOWIN", 8, rom.begin() + 0x10000);
    rom[0] = 0xaf;
    rom[1] = 0xfe;
    rom[2] = 0;
    rom[3] = 9;
    {
        CalculatorWindow legacy(std::make_unique<Machine>(rom), {}, true);
        legacy.addDockWidget(Qt::TopDockWidgetArea,
                             legacy.findChild<QDockWidget*>(QStringLiteral("lcd-dock")));
        legacy.addDockWidget(Qt::BottomDockWidgetArea,
                             legacy.findChild<QDockWidget*>(QStringLiteral("keypad-dock")));
        settings.setValue(QStringLiteral("window/layout"), legacy.saveState(1));
        settings.setValue(QStringLiteral("window/split-lcd"), true);
    }
    {
        CalculatorWindow migrated(std::make_unique<Machine>(rom), {});
        migrated.show();
        QApplication::processEvents();
        auto* lcd = migrated.findChild<QDockWidget*>(QStringLiteral("lcd-dock"));
        auto* keypad = migrated.findChild<QDockWidget*>(QStringLiteral("keypad-dock"));
        require(lcd->isVisible() && keypad->isVisible() &&
                    migrated.dockWidgetArea(lcd) == Qt::LeftDockWidgetArea &&
                    migrated.dockWidgetArea(keypad) == Qt::LeftDockWidgetArea &&
                    lcd->geometry().bottom() < keypad->geometry().top(),
                "Previous stock split layout migrates to a vertical column");
        migrated.addDockWidget(Qt::RightDockWidgetArea, keypad);
        migrated.showMaximized();
        QApplication::processEvents();
        migrated.close();
    }
    {
        CalculatorWindow custom_layout(std::make_unique<Machine>(rom), {});
        auto* keypad = custom_layout.findChild<QDockWidget*>(QStringLiteral("keypad-dock"));
        require(custom_layout.dockWidgetArea(keypad) == Qt::RightDockWidgetArea,
                "Custom split layout remains unchanged on reload");
        custom_layout.show();
        custom_layout.set_split_display(false);
        auto* lcd = custom_layout.findChild<QDockWidget*>(QStringLiteral("lcd-dock"));
        custom_layout.addDockWidget(Qt::RightDockWidgetArea, lcd);
        custom_layout.set_split_display(true);
        QApplication::processEvents();
        // Native platform geometry is asynchronous when an actual window manager
        // has just received show/resize requests. Wait for the layout event.
        QEventLoop placement;
        QTimer::singleShot(80, &placement, &QEventLoop::quit);
        placement.exec();
        self_test_report(QStringLiteral("Reopened split: LCD area %1 at %2, keypad area %3 at %4")
                             .arg(int(custom_layout.dockWidgetArea(lcd)))
                             .arg(lcd->geometry().top())
                             .arg(int(custom_layout.dockWidgetArea(keypad)))
                             .arg(keypad->geometry().top())
                             .toUtf8());
        require(custom_layout.dockWidgetArea(lcd) == Qt::LeftDockWidgetArea &&
                    custom_layout.dockWidgetArea(keypad) == Qt::LeftDockWidgetArea &&
                    lcd->geometry().bottom() < keypad->geometry().top(),
                "Fresh split resets stale right-hand placement");
        custom_layout.set_split_display(false);
        custom_layout.showNormal();
        custom_layout.calculator_layout();
        require(resource_files(QStringLiteral("layout"), true).size() == 9,
                "All nine built-in layouts are distributed resources");
        // Every debugger panel must appear in a built-in workflow, on both
        // compact and tall work areas. Verify the actual action and dock groups.
        auto* presets_menu = custom_layout.findChild<QMenu*>(QStringLiteral("layout-menu"));
        require(presets_menu, "Built-in layout menu");
        require(QMetaObject::invokeMethod(presets_menu, "aboutToShow") &&
                    presets_menu->actions().size() >= 2 &&
                    presets_menu->actions().at(1)->text() == ui("Developer workspace"),
                "Developer workspace is the second preset");
        QSet<QString> covered;
        for (const auto& path : resource_files(QStringLiteral("layout"), true)) {
            const auto definition =
                QJsonDocument::fromJson(read_resource(path, 64 * 1024)).object();
            const auto recipes =
                parse_layout_recipe(definition.value(QStringLiteral("variants")).toArray());
            for (const auto& variant : recipes)
                for (const auto& area : variant.areas)
                    for (const auto& group : area.groups)
                        for (const auto& name : group.docks)
                            covered.insert(name);
            const auto name = definition.value(QStringLiteral("name")).toString();
            if (name != QStringLiteral("BASIC workspace") &&
                name != QStringLiteral("Python workspace") &&
                name != QStringLiteral("CPU debugging") &&
                name != QStringLiteral("Hardware analysis") &&
                name != QStringLiteral("Memory and variables") &&
                name != QStringLiteral("Tracing and testing"))
                continue;
            for (const auto height : {600, 900}) {
                const auto& wide = layout_variant(recipes, QSize(1600, height));
                require(wide.areas.size() == 2 &&
                            wide.areas.front().side == Qt::LeftDockWidgetArea &&
                            wide.areas.back().side == Qt::RightDockWidgetArea,
                        "Wide debugging preset uses both sides");
                const auto& compact = layout_variant(recipes, QSize(1024, height));
                require(compact.areas.size() == 1, "Compact preset preserves single column");
            }
            require(QMetaObject::invokeMethod(presets_menu, "aboutToShow"), "Reload preset menu");
            const auto label = ui(name.toUtf8().constData());
            auto actions = presets_menu->actions();
            const auto action = std::ranges::find_if(
                actions, [&](const auto* item) { return item->text() == label; });
            require(action != actions.end(), "New debugging preset is discoverable");
            (*action)->trigger();
            QEventLoop layout_events;
            QTimer::singleShot(50, &layout_events, &QEventLoop::quit);
            layout_events.exec();
            const QSize available = custom_layout.screen()->availableGeometry().size() -
                                    (custom_layout.frameGeometry().size() - custom_layout.size());
            const auto& selected = layout_variant(recipes, available);
            for (const auto& area : selected.areas) {
                for (const auto& group : area.groups) {
                    auto* anchor = custom_layout.findChild<QDockWidget*>(group.docks.front());
                    require(anchor && !anchor->isHidden() &&
                                custom_layout.dockWidgetArea(anchor) == area.side,
                            "Preset shows its primary panel on the declared side");
                    for (qsizetype i = 1; i < group.docks.size(); ++i) {
                        auto* panel = custom_layout.findChild<QDockWidget*>(group.docks.at(i));
                        require(panel && custom_layout.tabifiedDockWidgets(anchor).contains(panel),
                                "Preset contains all declared tabs");
                    }
                }
            }
            if (name == QStringLiteral("CPU debugging")) {
                custom_layout.set_split_display(true);
                QApplication::processEvents();
                const auto glass = lcd->geometry();
                require(glass.bottom() < keypad->geometry().top() &&
                            glass.left() == keypad->geometry().left(),
                        "CPU split display and keypad share an independent column");
                for (const auto& area : selected.areas) {
                    for (const auto& group : area.groups) {
                        const auto* anchor =
                            custom_layout.findChild<QDockWidget*>(group.docks.front());
                        if (!anchor->visibleRegion().isEmpty())
                            require(area.side == Qt::LeftDockWidgetArea
                                        ? anchor->geometry().right() < glass.left()
                                        : anchor->geometry().left() > glass.right(),
                                    "CPU debugger must stay beside the split calculator");
                    }
                }
                custom_layout.set_split_display(false);
            }
        }
        require(covered.size() == 21, "Built-in workflows cover every standard dock");
        custom_layout.calculator_layout();
        // Exercise a user-authored recipe through the same menu/action path.
        const auto recipe_file = QStringLiteral("data:user/layout/test-recipe.e98layout");
        const auto recipe = QByteArray(R"({"format":"e98layout","version":2,
            "name":"External recipe","variants":[{"min_width":0,"min_height":0,
            "window":[900,700],"areas":[{"side":"right","size":360,
            "groups":[{"docks":["memory-dock"],"size":0}]}]}]})");
        write_resource(recipe_file, recipe);
        auto* layout_menu = custom_layout.findChild<QMenu*>(QStringLiteral("layout-menu"));
        require(layout_menu && QMetaObject::invokeMethod(layout_menu, "aboutToShow"),
                "Discover user layout recipes");
        QAction* recipe_action = nullptr;
        for (auto* action : layout_menu->actions())
            if (action->text() == QStringLiteral("External recipe"))
                recipe_action = action;
        require(recipe_action, "User-authored layout appears in menu");
        recipe_action->trigger();
        QApplication::processEvents();
        auto* memory_panel = custom_layout.findChild<QDockWidget*>(QStringLiteral("memory-dock"));
        require(memory_panel && !memory_panel->isHidden() &&
                    custom_layout.dockWidgetArea(memory_panel) == Qt::RightDockWidgetArea,
                "User recipe applies its declared dock placement");
        require(QFile::remove(resource_path(recipe_file)), "Remove temporary layout recipe");
        require(QMetaObject::invokeMethod(layout_menu, "aboutToShow"), "Refresh layout menu");
        custom_layout.calculator_layout();
        bool skin_ok = false;
        QTimer::singleShot(0, &custom_layout, [&] {
            auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
            if (!dialog)
                return;
            auto* list = dialog->findChild<QTreeWidget*>(QStringLiteral("skin-manager-list"));
            auto* preview = dialog->findChild<QWidget*>(QStringLiteral("skin-manager-preview"));
            auto* meta = dialog->findChild<QTreeWidget*>("skin-manager-metadata");
            skin_ok = meta && meta->topLevelItemCount() == 4 &&
                      meta->topLevelItem(3)->text(0) == ui("Screen type") &&
                      meta->topLevelItem(3)->text(1) == ui("Monochrome") &&
                      !meta->topLevelItem(0)->text(1).isEmpty() &&
                      meta->topLevelItem(2)->text(0) == ui("Visible LCD area") && list &&
                      list->topLevelItemCount() == 8 && list->currentItem() &&
                      list->currentItem()->parent() && preview && preview->layout() &&
                      preview->layout()->count() == 1 &&
                      dynamic_cast<Faceplate*>(preview->layout()->itemAt(0)->widget()) &&
                      !preview->autoFillBackground();
            const auto capture = qEnvironmentVariable("EMU98_QT_TEST_SKIN_MANAGER_CAPTURE");
            if (!capture.isEmpty())
                skin_ok = skin_ok && dialog->grab().save(capture);
            skin_ok = skin_ok && !dialog->findChild<QPushButton*>("skin-manager-save-as");
            dialog->reject();
        });
        custom_layout.findChild<QAction*>(QStringLiteral("manage-skins"))->trigger();
        require(skin_ok, "Skin manager actual rendered preview");
        custom_layout.findChild<QAction*>(QStringLiteral("debug-add-memory"))->trigger();
        auto* extra_address =
            custom_layout.findChild<QLineEdit*>(QStringLiteral("debug-extra-address"));
        require(extra_address, "Additional memory view created");
        extra_address->setText(QStringLiteral("A0000000"));
        bool layout_ok = false;
        QTimer::singleShot(0, &custom_layout, [&] {
            auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
            if (!dialog)
                return;
            auto* save = dialog->findChild<QPushButton*>(QStringLiteral("layout-manager-save"));
            auto* list = dialog->findChild<QListWidget*>(QStringLiteral("layout-manager-list"));
            auto* preview = dialog->findChild<QLabel*>(QStringLiteral("layout-manager-preview"));
            auto* components =
                dialog->findChild<QTreeWidget*>(QStringLiteral("layout-manager-components"));
            if (save && list && preview && components) {
                bool picker_ok = false;
                const bool native_dialog = QApplication::testAttribute(Qt::AA_DontUseNativeDialogs);
                QApplication::setAttribute(Qt::AA_DontUseNativeDialogs, true);
                QTimer picker_timer;
                QElapsedTimer deadline;
                deadline.start();
                QObject::connect(&picker_timer, &QTimer::timeout, dialog, [&] {
                    auto* active = QApplication::activeModalWidget();
                    if (auto* input = qobject_cast<QInputDialog*>(active)) {
                        picker_ok = input->objectName() != QStringLiteral("resource-save-filename");
                        input->setTextValue(QStringLiteral("My workspace"));
                        input->accept();
                    } else if (active != dialog && deadline.elapsed() > 4000) {
                        if (auto* other = qobject_cast<QDialog*>(active))
                            other->reject();
                    }
                });
                picker_timer.start(10);
                save->click();
                picker_timer.stop();
                QApplication::setAttribute(Qt::AA_DontUseNativeDialogs, native_dialog);
                layout_ok =
                    picker_ok && components->minimumHeight() == components->maximumHeight() &&
                    components->header()->sectionResizeMode(0) == QHeaderView::Interactive &&
                    components->columnCount() == 2 && components->rootIsDecorated() &&
                    components->header()->sectionResizeMode(1) == QHeaderView::Stretch &&
                    list->currentItem() &&
                    list->currentItem()->text() == QStringLiteral("My workspace") &&
                    !preview->pixmap().isNull() && components->topLevelItemCount() >= 2;
                // Built-in developer layout contains both active and inactive
                // native tabs. Selecting a component should paint its region,
                // including the tab header for a hidden page.
                // Preview memory inspector is an independent native widget,
                // not a scaled capture of the currently hidden live dock.
                QDockWidget preview_memory;
                preview_memory.setAttribute(Qt::WA_DontShowOnScreen);
                const auto inspector = build_memory_inspector(&preview_memory);
                preview_memory.resize(520, 380);
                preview_memory.show();
                QApplication::processEvents();
                layout_ok = layout_ok && inspector.memory->height() > 180 &&
                            inspector.memory->width() > 300;
                preview_memory.hide();
                const auto saved_item = list->currentItem();
                const auto live_geometry = custom_layout.geometry();
                const auto live_state =
                    custom_layout.windowState() & (Qt::WindowMaximized | Qt::WindowFullScreen);
                for (int pass = 0; pass < 2; ++pass) {
                    for (int row = 0; row < list->count(); ++row) {
                        auto* item = list->item(row);
                        if (!item->flags().testFlag(Qt::ItemIsSelectable))
                            continue;
                        list->setCurrentItem(item);
                        QApplication::processEvents();
                        layout_ok = layout_ok && !preview->pixmap().isNull() &&
                                    custom_layout.geometry() == live_geometry &&
                                    (custom_layout.windowState() &
                                     (Qt::WindowMaximized | Qt::WindowFullScreen)) == live_state;
                    }
                }
                list->setCurrentItem(saved_item);
                const auto developers =
                    list->findItems(ui("Developer workspace"), Qt::MatchExactly);
                if (developers.size() == 1) {
                    list->setCurrentItem(developers.front());
                    QApplication::processEvents();
                    const auto unmarked = preview->grab().toImage();
                    bool marked_page = false, marked_tab = false;
                    for (int group = 0; group < components->topLevelItemCount(); ++group) {
                        auto* parent = components->topLevelItem(group);
                        for (int i = 0; i < parent->childCount(); ++i) {
                            auto* child = parent->child(i);
                            const auto area = child->data(0, Qt::UserRole).toRect();
                            components->scrollToItem(child);
                            QApplication::processEvents();
                            const auto point = components->visualItemRect(child).center();
                            QMouseEvent hover(QEvent::MouseMove, QPointF(point),
                                              QPointF(components->viewport()->mapToGlobal(point)),
                                              Qt::NoButton, Qt::NoButton, Qt::NoModifier);
                            QApplication::sendEvent(components->viewport(), &hover);
                            QApplication::processEvents();
                            if (area.isValid() &&
                                preview->property("highlightRect").toRect() == area &&
                                preview->grab().toImage() != unmarked) {
                                marked_tab |= area.height() < 64;
                                marked_page |= area.height() >= 64;
                            }
                        }
                    }
                    layout_ok = layout_ok && marked_page && marked_tab;
                    QEvent leave(QEvent::Leave);
                    QApplication::sendEvent(components->viewport(), &leave);
                    layout_ok = layout_ok && !preview->property("highlightRect").toRect().isValid();
                    // Capture the interactive developer preview if requested.
                    const auto capture =
                        qEnvironmentVariable("EMU98_QT_TEST_LAYOUT_HIGHLIGHT_CAPTURE");
                    if (!capture.isEmpty())
                        layout_ok = layout_ok && dialog->grab().save(capture);
                } else {
                    layout_ok = false;
                }
                list->setCurrentItem(saved_item);
                const auto initial = preview->pixmap().size();
                dialog->resize(dialog->width() + 180, dialog->height() + 180);
                QApplication::processEvents();
                layout_ok = layout_ok && preview->pixmap().size() != initial;
                const auto capture = qEnvironmentVariable("EMU98_QT_TEST_LAYOUT_MANAGER_CAPTURE");
                if (!capture.isEmpty())
                    layout_ok = layout_ok && dialog->grab().save(capture);
            }
            dialog->accept();
        });
        auto* layout_action = custom_layout.findChild<QAction*>(QStringLiteral("manage-layouts"));
        require(layout_action, "Layout manager action");
        layout_action->trigger();
        require(layout_ok, "Save and apply named desktop layout with actual preview");
        bool copied_preset = false;
        QTimer::singleShot(0, &custom_layout, [&] {
            auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
            if (!dialog)
                return;
            auto* list = dialog->findChild<QListWidget*>("layout-manager-list");
            auto* copy = dialog->findChild<QPushButton*>("layout-manager-save-as");
            if (list && copy) {
                const auto presets = list->findItems(ui("Developer workspace"), Qt::MatchExactly);
                if (!presets.empty()) {
                    list->setCurrentItem(presets.first());
                    QTimer::singleShot(0, dialog, [] {
                        if (auto* input =
                                qobject_cast<QInputDialog*>(QApplication::activeModalWidget())) {
                            input->setTextValue("Copied preset");
                            input->accept();
                        }
                    });
                    copy->click();
                    copied_preset =
                        list->currentItem() && list->currentItem()->text() == "Copied preset";
                }
            }
            dialog->reject();
        });
        layout_action->trigger();
        const auto copied = QStringLiteral("data:user/layout/copied-preset.e98layout");
        const auto copy_data = QJsonDocument::fromJson(read_resource(copied, 1024 * 1024)).object();
        require(copied_preset && copy_data.value("version").toInt() == 2 &&
                    !copy_data.value("variants").toArray().isEmpty() &&
                    QFile::remove(resource_path(copied)),
                "Save as retains the selected layout's recipe");
        auto* restored_view =
            custom_layout.findChild<QDockWidget*>(QStringLiteral("debug-extra-memory-1"));
        require(restored_view && !restored_view->isHidden() &&
                    restored_view->findChild<QLineEdit*>(QStringLiteral("debug-extra-address"))
                            ->text() == QStringLiteral("A0000000"),
                "Saved layout reconstructs additional memory view and its address");
    }
    // Separate resource payloads from the native settings and history. The
    // test uses the same isolated settings directory as the preference tests.
    const auto saved_lcds = resource_files(QStringLiteral("lcd"));
    const auto saved_layouts = resource_files(QStringLiteral("layout"));
    require(saved_lcds.size() == 1 && saved_layouts.size() == 1 &&
                !settings.contains(QStringLiteral("display/custom")) &&
                !settings.contains(QStringLiteral("layouts/library")),
            "Personal LCD and layout files, not QSettings payloads");
    const auto lcd_bytes = read_resource(saved_lcds.front(), 64 * 1024);
    const auto layout_bytes = read_resource(saved_layouts.front(), 1024 * 1024);
    // Exercise migration of an independently stored legacy skin and its
    // current/per-ROM selection without touching the original file.
    const auto legacy_skin = QDir(settings_dir.path()).filePath(QStringLiteral("old.e98skin"));
    const auto skin_bytes = read_resource(QString::fromLatin1(default_skin_path), 8 * 1024 * 1024);
    write_resource(legacy_skin, skin_bytes);
    const auto rom_key = QStringLiteral("skins/rom/") + QString(64, QLatin1Char('a'));
    settings.setValue(QStringLiteral("skins/library"), QStringList{legacy_skin});
    settings.setValue(QStringLiteral("window/skin"), legacy_skin);
    settings.setValue(rom_key, legacy_skin);
    migrate_workspace_resources();
    const auto skin_files = resource_files(QStringLiteral("skin"));
    require(skin_files.size() == 1 && settings.value(rom_key).toString() == skin_files.front() &&
                settings.value(QStringLiteral("window/skin")).toString() == skin_files.front() &&
                !settings.contains(QStringLiteral("skins/library")) &&
                read_resource(legacy_skin, 8 * 1024 * 1024) == skin_bytes &&
                load_skin(skin_files.front()).model == QStringLiteral("fx-9860GII"),
            "Legacy skin library migration keeps the source and relocates selections");
    const QStringList history{QStringLiteral("/old/a.bin"), QStringLiteral("/old/b.bin")};
    settings.setValue(QStringLiteral("recentBackups"), history);
    settings.setValue(QStringLiteral("test/bytes"), QByteArray("\0\xFF", 2));
    settings.setValue(QStringLiteral("test/bindings"),
                      QVariantMap{{QStringLiteral("F1"),
                                   QStringList{QStringLiteral("F1"), QStringLiteral("1")}}});
    settings.sync();
    const auto future_data =
        QDir(personalization_root()).filePath(QStringLiteral("data/future/nested/readme.txt"));
    write_resource(future_data, QByteArray("Future resource"));
    const auto archive = export_personalization();
    const auto pending = QDir(personalization_root()).filePath(QStringLiteral("restore.e98data"));
    const auto reject_archive = [&](const QByteArray& invalid) {
        bool rejected = false;
        try {
            stage_personalization(invalid);
        } catch (const std::exception&) {
            rejected = true;
        }
        require(rejected && !QFileInfo::exists(pending) &&
                    read_resource(saved_lcds.front(), 64 * 1024) == lcd_bytes &&
                    settings.value(QStringLiteral("recentBackups")).toStringList() == history,
                "Invalid personalization archive leaves current data unchanged");
    };
    reject_archive(QByteArray("{}"));
    auto malformed = QJsonDocument::fromJson(archive).object();
    auto files = malformed.value(QStringLiteral("files")).toArray();
    require(files.size() == 4, "Archive includes personal resources and future data categories");
    auto first_file = files[0].toObject();
    first_file.insert(QStringLiteral("path"), QStringLiteral("../escape.e98lcd"));
    files[0] = first_file;
    malformed.insert(QStringLiteral("files"), files);
    reject_archive(QJsonDocument(malformed).toJson());
    malformed = QJsonDocument::fromJson(archive).object();
    files = malformed.value(QStringLiteral("files")).toArray();
    first_file = files[0].toObject();
    first_file.insert(QStringLiteral("sha256"), QString(64, QLatin1Char('0')));
    files[0] = first_file;
    malformed.insert(QStringLiteral("files"), files);
    reject_archive(QJsonDocument(malformed).toJson());
    stage_personalization(archive);
    require(settings.value(QStringLiteral("recentBackups")).toStringList() == history &&
                QFileInfo::exists(pending),
            "Import is staged until restart");
    settings.setValue(QStringLiteral("recentBackups"), QStringList{QStringLiteral("/new.bin")});
    settings.sync();
    require(QFile::remove(resource_path(saved_layouts.front())) && QFile::remove(future_data),
            "Delete test resources before restore");
    require(apply_pending_personalization(), "Restore staged personal archive");
    settings.sync();
    require(
        !QFileInfo::exists(pending) &&
            QFileInfo::exists(
                QDir(personalization_root()).filePath(QStringLiteral("before-restore.e98data"))) &&
            settings.value(QStringLiteral("recentBackups")).toStringList() == history &&
            settings.value(QStringLiteral("test/bytes")).toByteArray() == QByteArray("\0\xFF", 2) &&
            settings.value(QStringLiteral("test/bindings"))
                    .toMap()
                    .value(QStringLiteral("F1"))
                    .toStringList()
                    .size() == 2 &&
            read_resource(saved_lcds.front(), 64 * 1024) == lcd_bytes &&
            read_resource(saved_layouts.front(), 1024 * 1024) == layout_bytes &&
            read_resource(skin_files.front(), 8 * 1024 * 1024) == skin_bytes &&
            read_resource(future_data, 1024) == QByteArray("Future resource"),
        "Personalization round trip preserves history, typed settings and exact files");
    // Drag-drop resources use the same import library, without forcing application.
    {
        const QTemporaryDir sources;
        require(sources.isValid(), "Drop resource source directory");
        const auto drop_skin = sources.filePath(QStringLiteral("New skin.E98SKIN"));
        const auto drop_layout = sources.filePath(QStringLiteral("New layout.E98LAYOUT"));
        const auto drop_lcd = sources.filePath(QStringLiteral("New colors.E98LCD"));
        write_resource(drop_skin, skin_bytes);
        const QByteArray recipe(R"({"format":"e98layout","version":2,
            "name":"Dropped layout","variants":[{"min_width":0,"min_height":0,
            "window":[900,700],"areas":[{"side":"right","size":360,
            "groups":[{"docks":["memory-dock"],"size":0}]}]}]})");
        write_resource(drop_layout, recipe);
        DisplayPreferences dropped_palette;
        const auto drop_id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        dropped_palette.custom.push_back(
            {drop_id, QStringLiteral("Dropped colors"), QColor(12, 34, 56), QColor(222, 233, 244)});
        const auto scheme_bytes = export_lcd_palettes(dropped_palette);
        write_resource(drop_lcd, scheme_bytes);
        std::vector<u8> drop_rom(gii_sh4a.flash_bytes, 0xff);
        std::copy_n("CASIOWIN", 8, drop_rom.begin() + 0x10000);
        drop_rom[0] = 0xaf;
        drop_rom[1] = 0xfe;
        drop_rom[2] = 0;
        drop_rom[3] = 9;
        CalculatorWindow drop_window(std::make_unique<Machine>(drop_rom), {}, true);
        drop_window.show();
        QApplication::processEvents();
        const auto previous_skin = drop_window.current_skin_path();
        const auto previous_palette = drop_window.lcd_palette_id();
        // The welcome/calculator window and its child receivers use one dispatcher.
        int prompts = 0;
        bool invalid_prompt = false;
        QTimer responder;
        responder.setInterval(5);
        QObject::connect(&responder, &QTimer::timeout, &drop_window, [&] {
            if (auto* message = qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) {
                ++prompts;
                auto* button = message->button(prompts == 2 ? QMessageBox::Yes : QMessageBox::No);
                if (button)
                    button->click();
                else {
                    invalid_prompt = true;
                    message->reject();
                }
            }
        });
        QMimeData resources;
        resources.setUrls({QUrl::fromLocalFile(drop_skin), QUrl::fromLocalFile(drop_lcd),
                           QUrl::fromLocalFile(drop_layout)});
        QDragEnterEvent enter_resources(QPoint(10, 10), Qt::CopyAction, &resources, Qt::LeftButton,
                                        Qt::NoModifier);
        QApplication::sendEvent(&drop_window, &enter_resources);
        require(enter_resources.isAccepted(), "Mixed case-insensitive personalization file drop");
        responder.start();
        QDropEvent drop_resources(QPointF(10, 10), Qt::CopyAction, &resources, Qt::LeftButton,
                                  Qt::NoModifier);
        QApplication::sendEvent(&drop_window, &drop_resources);
        responder.stop();
        require(drop_resources.isAccepted() && prompts == 3 && !invalid_prompt &&
                    drop_window.current_skin_path() == previous_skin &&
                    drop_window.lcd_palette_id() == drop_id && previous_palette != drop_id &&
                    read_resource(QStringLiteral("data:user/skin/New skin.E98SKIN"),
                                  8 * 1024 * 1024) == skin_bytes &&
                    read_resource(QStringLiteral("data:user/layout/New layout.E98LAYOUT"),
                                  1024 * 1024) == recipe &&
                    read_resource(QStringLiteral("data:user/lcd/New colors.E98LCD"), 64 * 1024) ==
                        scheme_bytes,
                "Dropped resources persist; only confirmed palette applies");
        require(read_resource(drop_skin, 8 * 1024 * 1024) == skin_bytes &&
                    read_resource(drop_layout, 1024 * 1024) == recipe &&
                    read_resource(drop_lcd, 64 * 1024) == scheme_bytes,
                "Drop never moves or changes host source files");
        // Native ROM suffixes and G1 resource extensions are case-insensitive.
        const auto raw_path = sources.filePath(QStringLiteral("TEST.ROM"));
        QFile raw(raw_path);
        require(raw.open(QIODevice::WriteOnly) &&
                    raw.write(reinterpret_cast<const char*>(drop_rom.data()),
                              qsizetype(drop_rom.size())) == qsizetype(drop_rom.size()),
                "ROM drop fixture");
        raw.close();
        QMimeData rom_mime;
        rom_mime.setUrls({QUrl::fromLocalFile(raw_path)});
        QDragEnterEvent enter_rom(QPoint(10, 10), Qt::CopyAction, &rom_mime, Qt::LeftButton,
                                  Qt::NoModifier);
        QApplication::sendEvent(&drop_window, &enter_rom);
        require(enter_rom.isAccepted(), "ROM extension alias accepted");
        for (const auto* extension : {"g1m", "G1R", "g2m", "g1l", "g1n", "g1p", "py"}) {
            const auto native =
                sources.filePath(QStringLiteral("TEST.") + QString::fromLatin1(extension));
            write_resource(native, QByteArray("fixture"));
            QMimeData file;
            file.setUrls({QUrl::fromLocalFile(native)});
            QDragEnterEvent enter(QPoint(10, 10), Qt::CopyAction, &file, Qt::LeftButton,
                                  Qt::NoModifier);
            QApplication::sendEvent(&drop_window, &enter);
            require(enter.isAccepted(), "Native calculator file accepted");
        }
        program_editor_test(drop_window, sources);
        program_drop_test(drop_window, sources.filePath(QStringLiteral("DEMO.G1M")));
        drop_window.close();
    }
    settings.clear();
}

void language_test(QApplication& app) {
    for (const auto& language : ui_languages) {
        const auto code = QString::fromLatin1(language.code);
        if (code == QStringLiteral("en"))
            continue;
        UiTranslator translator(code);
        require(!translator.isEmpty(), "Embedded translation catalog");
        require(app.installTranslator(&translator), "Install UI translator");
        const auto invalid = localized_error("unknown key: KEY%2");
        require(
            invalid.contains(QStringLiteral("KEY%2")) &&
                !invalid.startsWith(QStringLiteral("Unknown key"), Qt::CaseInsensitive) &&
                localized_error("USB capture requires a booted, detached, fault-free calculator") !=
                    QStringLiteral(
                        "USB capture requires a booted, detached, fault-free calculator"),
            "Localize dynamic key errors and native USB failures");
        require(ui("Monochrome LCD colors") != QStringLiteral("Monochrome LCD colors") &&
                    ui("Manage color schemes…") != QStringLiteral("Manage color schemes…") &&
                    ui("Breakpoint %1").contains(QStringLiteral("%1")),
                "Localized display controls and dynamic arguments");
        {
            CalculatorWindow localized(std::unique_ptr<Machine>{}, {}, true);
            auto* view = localized.findChild<QMenu*>(QStringLiteral("view-menu"));
            require(view && view->title() == ui("&View"), "Localized real Qt menu");
            auto* display = localized.findChild<QMenu*>(QStringLiteral("lcd-colors-menu"));
            require(display && display->title() == ui("Monochrome LCD colors"),
                    "Localized LCD menu");
            auto* scripts = localized.findChild<QAction*>("manage-scripts");
            require(scripts && scripts->text() == ui("Manage Lua scripts…") &&
                        scripts->text() != "Manage Lua scripts…",
                    "Translated script manager action");
            scripts->trigger();
            auto* manager = localized.findChild<QDialog*>("script-manager");
            auto* execute = manager ? manager->findChild<QToolButton*>("script-execute") : nullptr;
            require(manager && manager->windowTitle().startsWith(ui("Manage Lua scripts")) &&
                        execute && execute->text() == ui("Execute") && execute->menu() &&
                        execute->menu()->actions().first()->text() == ui("Run in current session"),
                    "Translated Lua manager and session choices");
            manager->close();
        }
        app.removeTranslator(&translator);
    }
}

void serial_window_test(QApplication& app) {
    std::vector<u8> rom(gii_sh4a.flash_bytes, 0xff);
    std::copy_n("CASIOWIN", 8, rom.begin() + 0x10000);
    rom[0] = 0xaf;
    rom[1] = 0xfe;
    rom[2] = 0;
    rom[3] = 9;
    const auto endpoint = [&] { return std::make_unique<Machine>(rom); };
    CalculatorWindow left(endpoint(), QStringLiteral("left.bin"), true);
    CalculatorWindow right(endpoint(), QStringLiteral("right.bin"), true);
    left.show();
    right.show();
    app.processEvents();
    const auto setup = [](Machine& m) {
        m.set_sr(MD | IMASK);
        m.write(Scif::base, 2, 9);
        m.write(Scif::base + 4, 1, 11);
        m.write(Scif::base + 8, 2, 0x30);
        return m.serial()->frame_cycles();
    };
    auto* battery = left.findChild<QAction*>(QStringLiteral("battery-input"));
    auto* rate = left.findChild<QComboBox*>(QStringLiteral("emulation-speed"));
    require(battery && battery->isEnabled() && rate &&
                rate->itemText(rate->findData(100)) == QStringLiteral("x1.0") &&
                rate->itemText(rate->findData(25)) == QStringLiteral("x0.25"),
            "Battery control and speed multipliers");
    bool off = false;
    QTimer::singleShot(0, [&off] {
        auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
        if (!dialog)
            return;
        auto* curve = dialog->findChild<QWidget*>(QStringLiteral("battery-curve"));
        if (auto* kind = dialog->findChild<QComboBox*>(QStringLiteral("battery-type"))) {
            off = kind->currentIndex() == 0 && curve && !curve->isVisible();
            kind->setCurrentIndex(3);
        }
        if (auto* input = dialog->findChild<QSpinBox*>(QStringLiteral("battery-adc")))
            input->setValue(490);
        dialog->accept();
    });
    battery->trigger();
    require(off && left.test_machine([](Machine& m) { return m.adc_input(2); }) == 490 &&
                right.test_machine([](Machine& m) { return m.adc_input(2); }) != 490,
            "ADC setting is local to one calculator");
    bool automatic = false;
    QTimer::singleShot(0, [&automatic] {
        auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
        if (!dialog)
            return;
        auto* kind = dialog->findChild<QComboBox*>(QStringLiteral("battery-type"));
        auto* charge = dialog->findChild<QSpinBox*>(QStringLiteral("battery-charge"));
        auto* input = dialog->findChild<QSpinBox*>(QStringLiteral("battery-adc"));
        if (kind && charge && input) {
            kind->setCurrentIndex(Battery::nimh);
            charge->setValue(50);
            auto* curve = dialog->findChild<QWidget*>(QStringLiteral("battery-curve"));
            automatic = charge->isVisible() && input->isReadOnly() && curve && curve->isVisible();
            const auto capture = qEnvironmentVariable("EMU98_QT_TEST_BATTERY_CAPTURE");
            if (!capture.isEmpty())
                dialog->grab().save(capture);
        }
        dialog->accept();
    });
    battery->trigger();
    auto* status_battery = left.findChild<QLabel*>(QStringLiteral("status-battery"));
    require(status_battery && status_battery->text() == ui("Battery %1%").arg(50),
            "Status uses the active battery charge");
    require(automatic && left.test_machine([](Machine& m) {
        const auto pack = m.battery();
        const bool valid =
            pack.kind == Battery::nimh && pack.charge_ppm == 500000 &&
            m.adc_input(m.profile.battery_channel) == pack.adc_code(m.profile.battery_adc);
        return valid;
    }),
            "Battery chemistry updates the active calculator's analog input");
    QTimer::singleShot(0, [] {
        auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
        if (!dialog)
            return;
        if (auto* kind = dialog->findChild<QComboBox*>(QStringLiteral("battery-type")))
            kind->setCurrentIndex(0);
        dialog->accept();
    });
    battery->trigger();
    require(left.test_machine([](Machine& m) {
        const bool valid = m.battery() == Battery{} &&
                           m.adc_input(m.profile.battery_channel) == m.profile.battery_adc;
        m.set_adc_input(m.profile.battery_channel, 490);
        return valid;
    }),
            "Turning off discharge restores a full battery");
    const auto period = left.test_machine(setup);
    right.test_machine(setup);
    left.advance(10);
    right.advance(20);
    left.connect_serial(right);
    require(left.serial_connected() && right.serial_connected(), "Two connected windows");
    auto* save = left.findChild<QAction*>(QStringLiteral("state-save"));
    auto* storage = left.findChild<QAction*>(QStringLiteral("storage-action"));
    auto* step = left.findChild<QAction*>(QStringLiteral("step-action"));
    auto* speed = left.findChild<QComboBox*>(QStringLiteral("emulation-speed"));
    auto* disconnect = right.findChild<QAction*>(QStringLiteral("serial-disconnect"));
    require(save && !save->isEnabled() && storage && !storage->isEnabled() && step &&
                !step->isEnabled() && speed && !speed->isEnabled() && disconnect &&
                disconnect->isEnabled(),
            "Linked action boundaries");
    const auto check_disassembly = [&](bool linked) {
        auto* notice = left.findChild<QLabel*>("disassembly-link-notice");
        auto* browse = left.findChild<QPushButton*>("disassembly-go");
        require(notice && notice->isHidden() != linked && browse && browse->isEnabled(),
                "Linked disassembly keeps browsing available and explains the restriction");
        for (const auto* id :
             {"debug-step-over", "debug-step-out", "debug-run-to", "debug-toggle-breakpoint"}) {
            auto* control = left.findChild<QPushButton*>(QString::fromLatin1(id));
            require(control && control->isEnabled() != linked, "Serial disassembly action state");
        }
    };
    check_disassembly(true);
    left.test_machine([](Machine& m) { m.write(Scif::base + 0xc, 1, 0x55); });
    right.test_machine([](Machine& m) { m.write(Scif::base + 0xc, 1, 0xaa); });
    left.advance(period * 4);
    require(left.test_machine([](Machine& m) { return m.read(Scif::base + 0x14, 1); }) == 0xaau &&
                right.test_machine([](Machine& m) { return m.read(Scif::base + 0x14, 1); }) ==
                    0x55u,
            "Desktop linked endpoints exchange guest serial bytes");
    const auto prior = left.observation().cpu.cycles;
    right.set_running(true);
    QEventLoop events;
    for (int retry = 0; retry < 40 && left.observation().cpu.cycles <= prior; ++retry) {
        QTimer::singleShot(50, &events, &QEventLoop::quit);
        events.exec();
    }
    require(left.observation().running && right.observation().running &&
                left.observation().cpu.cycles > prior,
            "Desktop shared Run");
    left.set_running(false);
    const auto a = left.observation().cpu.cycles;
    const auto b = right.observation().cpu.cycles;
    QTimer::singleShot(30, &events, &QEventLoop::quit);
    events.exec();
    require(left.observation().cpu.cycles == a && right.observation().cpu.cycles == b,
            "Desktop shared Pause");
    const auto capture = qEnvironmentVariable("EMU98_QT_TEST_SERIAL_CAPTURE");
    if (!capture.isEmpty())
        require(left.grab().save(capture), "Capture linked desktop");
    disconnect->trigger();
    require(!left.serial_connected() && !right.serial_connected() && storage->isEnabled() &&
                save->isEnabled(),
            "Disconnect restores storage access and snapshots");
    check_disassembly(false);
    left.set_running(true);
    right.set_running(true);
    left.connect_serial(right);
    require(left.observation().running && right.observation().running,
            "Hotplug preserves running ordinary windows");
    right.disconnect_serial();
    require(!left.serial_connected() && !right.serial_connected() && left.observation().running &&
                right.observation().running,
            "Hot unplug preserves independent Run state");
    left.connect_serial(right);
    right.close();
    require(!left.serial_connected() && !left.observation().running,
            "Closing a peer releases cable and pauses remaining window");
#ifndef _WIN32
    const int pt = posix_openpt(O_RDWR | O_NOCTTY | O_NONBLOCK);
    require(pt >= 0 && grantpt(pt) == 0 && unlockpt(pt) == 0, "Desktop physical PTY");
    const auto* port = ptsname(pt);
    require(port != nullptr, "Desktop physical PTY path");
    auto* physical = left.findChild<QAction*>(QStringLiteral("serial-connect-host"));
    require(physical && physical->isEnabled(), "Physical port menu action");
    left.connect_host_serial(QString::fromLocal8Bit(port));
    require(left.serial_connected() && left.observation().physical_serial && !save->isEnabled() &&
                !storage->isEnabled() && !step->isEnabled(),
            "Physical port uses runtime and protects attached state");
    left.disconnect_serial();
    require(!left.serial_connected() && save->isEnabled() && storage->isEnabled(),
            "Physical port disconnect restores actions");
    close(pt);
#endif
    left.close();
}

void rom_wizard_test() {
    const QTemporaryDir directory;
    require(directory.isValid(), "ROM wizard test directory");
    const auto path = directory.filePath(QStringLiteral("candidate.bin"));
    QByteArray image(qsizetype(gii_sh4a.flash_bytes), '\xff');
    image.replace(0, 4, QByteArray::fromHex("affe0009"));
    image.replace(gii_sh4a.signature_offset, 8, QByteArrayLiteral("CASIOWIN"));
    image.replace(0xffd0, 8, QByteArrayLiteral("AbJXz123"));
    const auto digest = sha256(std::span<const u8>(reinterpret_cast<const u8*>(image.constData()),
                                                   std::size_t(image.size())));
    QFile file(path);
    require(file.open(QIODevice::WriteOnly | QIODevice::NewOnly), "Write wizard fixture");
    require(file.write(image) == image.size() && file.flush(), "Write complete wizard fixture");
    file.close();
    CalculatorWindow window(std::unique_ptr<Machine>{}, {}, true);
    auto* wizard = window.findChild<QAction*>(QStringLiteral("rom-wizard"));
    auto* information = window.findChild<QAction*>(QStringLiteral("rom-information"));
    require(wizard && information && !information->isEnabled(), "ROM actions on welcome page");
    bool checked = false, acquisition_checked = false, captures_ok = true;
    const auto capture_dialog = [&](QDialog* dialog, const char* variable) {
        const auto destination = qEnvironmentVariable(variable);
        if (!destination.isEmpty())
            captures_ok = dialog->grab().save(destination) && captures_ok;
    };
    // The production file picker stays native. Use Qt's own file dialog in the
    // self-test so it can exercise selection and cancellation on every platform.
    const bool native_dialogs = QApplication::testAttribute(Qt::AA_DontUseNativeDialogs);
    QApplication::setAttribute(Qt::AA_DontUseNativeDialogs, true);
    const auto choose_file = [](const QString& name) {
        QTimer::singleShot(0, [name] {
            auto* picker = qobject_cast<QFileDialog*>(QApplication::activeModalWidget());
            if (picker) {
                // With synchronous focus changes selectFile() can leave the
                // focused file-name field empty. Enter the full path directly.
                if (auto* field = picker->findChild<QLineEdit*>("fileNameEdit"))
                    field->setText(name);
                else
                    picker->selectFile(name);
                static_cast<QDialog*>(picker)->accept();
            } else if (auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget())) {
                dialog->reject();
            }
        });
    };
    const auto bad_path = directory.filePath(QStringLiteral("invalid.bin"));
    QFile bad(bad_path);
    require(bad.open(QIODevice::WriteOnly | QIODevice::NewOnly) && bad.write("invalid") == 7,
            "Write invalid ROM fixture");
    bad.close();
    QTimer::singleShot(0, [&] {
        auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
        if (!dialog)
            return;
        capture_dialog(dialog, "EMU98_QT_TEST_ROM_SOURCE_CAPTURE");
        auto* acquire = dialog->findChild<QPushButton*>(QStringLiteral("rom-wizard-acquire"));
        auto* open = dialog->findChild<QPushButton*>(QStringLiteral("rom-wizard-open"));
        if (!acquire || !open) {
            dialog->reject();
            return;
        }
        QTimer::singleShot(0, [&] {
            auto* capture = qobject_cast<QDialog*>(QApplication::activeModalWidget());
            if (!capture || capture == dialog)
                return;
            auto* native = capture->findChild<QPushButton*>(QStringLiteral("rom-capture-native"));
            auto* save = capture->findChild<QPushButton*>(QStringLiteral("rom-capture-save"));
            auto* dump = capture->findChild<QPushButton*>(QStringLiteral("rom-dumper-save"));
            auto* progress =
                capture->findChild<QProgressBar*>(QStringLiteral("rom-capture-progress"));
            bool clean = true;
            for (const auto* item : capture->findChildren<QLabel*>())
                clean &= !item->text().contains("CRC32") && !item->text().contains("fxlink");
            const auto app_dir = QCoreApplication::applicationDirPath();
            const auto companion_dir = app_dir + QStringLiteral("/resources/rom-dumper/");
            const auto native_path = companion_dir + QStringLiteral("E98DUMP-NATIVE.G1A");
            const auto legacy_path = companion_dir + QStringLiteral("E98DUMP.G1A");
            // The native companion has priority; legacy-only distributions remain supported.
            const auto companion = QFileInfo(native_path).isFile() ? native_path : legacy_path;
            const bool bundled = QFileInfo(companion).isFile();
            acquisition_checked = native && native->isEnabled() == host_usb_available() && save &&
                                  !save->isVisible() && progress && progress->value() == 0 &&
                                  dump && dump->isVisible() == bundled && clean;
            if (bundled && dump) {
                const auto output = directory.filePath(QStringLiteral("E98DUMP.G1A"));
                choose_file(output);
                dump->click();
                QFile original(companion), exported(output);
                acquisition_checked &= original.open(QIODevice::ReadOnly) &&
                                       exported.open(QIODevice::ReadOnly) &&
                                       original.readAll() == exported.readAll();
            }
            capture_dialog(capture, "EMU98_QT_TEST_ROM_USB_CAPTURE");
            capture->reject();
        });
        acquire->click();
        // Cancelling the first file picker does not close ROM setup.
        QTimer::singleShot(0, [] {
            if (auto* picker = qobject_cast<QDialog*>(QApplication::activeModalWidget()))
                picker->reject();
        });
        open->click();
        const bool cancelled = dialog->isVisible();
        // An invalid file raises an error and leaves setup open, with no review page.
        QTimer::singleShot(0, [&] {
            auto* picker = qobject_cast<QFileDialog*>(QApplication::activeModalWidget());
            QTimer::singleShot(0, [] {
                if (auto* warning = qobject_cast<QMessageBox*>(QApplication::activeModalWidget()))
                    warning->accept();
            });
            if (picker) {
                if (auto* field = picker->findChild<QLineEdit*>("fileNameEdit"))
                    field->setText(bad_path);
                else
                    picker->selectFile(bad_path);
                static_cast<QDialog*>(picker)->accept();
            }
        });
        open->click();
        checked = cancelled && dialog->isVisible() &&
                  !dialog->findChild<QLineEdit*>(QStringLiteral("rom-flash-sha256"));
        choose_file(path);
        open->click();
        if (dialog->isVisible())
            dialog->reject();
    });
    wizard->trigger();
    QApplication::setAttribute(Qt::AA_DontUseNativeDialogs, native_dialogs);
    window.set_running(false);
    require(acquisition_checked, "ROM acquisition uses native USB and exports bundled add-in");
    require(checked && window.observation().loaded && information->isEnabled() &&
                window.test_machine([](Machine& m) { return sha256(m.flash_image()); }) == digest,
            "ROM setup opens a structurally valid candidate directly");
    bool information_ok = false;
    QTimer::singleShot(0, [&] {
        auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
        if (dialog) {
            auto* firmware = dialog->findChild<QLabel*>(QStringLiteral("rom-firmware"));
            auto* device = dialog->findChild<QLabel*>(QStringLiteral("rom-device-id"));
            auto* filename = dialog->findChild<QLabel*>(QStringLiteral("rom-filename"));
            auto* boot_checksum = dialog->findChild<QLabel*>(QStringLiteral("rom-boot-checksum"));
            auto* os_checksum = dialog->findChild<QLabel*>(QStringLiteral("rom-os-checksum"));
            information_ok = !boot_checksum && !os_checksum && firmware && device &&
                             device->parentWidget() == firmware->parentWidget() &&
                             device->text() == QStringLiteral("41624A587A313233") &&
                             device->toolTip().contains(QStringLiteral("AbJXz123")) &&
                             firmware->text() == ui("Unknown") && filename &&
                             filename->text() == QStringLiteral("candidate.bin") &&
                             !dialog->findChild<QLineEdit*>(QStringLiteral("rom-flash-sha256"));
            capture_dialog(dialog, "EMU98_QT_TEST_ROM_INFO_CAPTURE");
            dialog->reject();
        }
    });
    const auto before = window.observation().cpu.cycles;
    information->trigger();
    require(information_ok && window.observation().cpu.cycles == before,
            "ROM information is read-only and contains no fingerprints");
    auto* about = window.findChild<QAction*>(QStringLiteral("about-emu98"));
    require(about, "About action");
    auto* help_menu = window.findChild<QMenu*>(QStringLiteral("help-menu"));
    auto* manual = window.findChild<QAction*>(QStringLiteral("user-manual"));
    require(help_menu && manual && help_menu->actions().size() >= 4 &&
                help_menu->actions()[0] == manual && help_menu->actions()[1]->isSeparator() &&
                help_menu->actions()[2] == about,
            "User manual heads the Help menu");
    manual->trigger();
    auto* book = window.findChild<QDialog*>(QStringLiteral("user-manual-dialog"));
    auto* reader = window.findChild<QTextBrowser*>(QStringLiteral("manual-page"));
    require(book && reader && reader->toPlainText().contains("Ctrl+S") &&
                reader->toPlainText().contains("RUN-MAT"),
            "Qt Help manual content");
    auto* sidebar = book->findChild<QTabWidget*>(QStringLiteral("manual-sidebar"));
    auto* contents = book->findChild<QTreeWidget*>(QStringLiteral("manual-contents"));
    auto* keyword = book->findChild<QLineEdit*>(QStringLiteral("manual-keyword"));
    auto* terms = book->findChild<QListWidget*>(QStringLiteral("manual-index"));
    auto* search = book->findChild<QLineEdit*>(QStringLiteral("manual-search"));
    auto* toggle_sidebar = book->findChild<QAction*>(QStringLiteral("manual-toggle"));
    auto* go_back = book->findChild<QAction*>(QStringLiteral("manual-back"));
    auto* go_forward = book->findChild<QAction*>(QStringLiteral("manual-forward"));
    require(sidebar && sidebar->count() == 3 && toggle_sidebar && contents && keyword && terms &&
                search && go_back && go_forward && contents->topLevelItemCount() == 4 &&
                contents->topLevelItem(0)->childCount() > 0 &&
                contents->topLevelItem(1)->childCount() >= 6 &&
                contents->topLevelItem(2)->childCount() >= 6 &&
                contents->topLevelItem(3)->childCount() == 8,
            "Native Qt Help contents, index and search");
    toggle_sidebar->trigger();
    require(sidebar->isHidden(), "Hide manual navigation");
    toggle_sidebar->trigger();
    require(!sidebar->isHidden(), "Show manual navigation");
    const auto manual_size = book->size();
    book->resize(720, 420);
    QApplication::processEvents();
    auto* chapter = contents->topLevelItem(0);
    const auto active_topic = [contents] {
        auto* item = contents->currentItem();
        while (item && item->data(0, Qt::UserRole + 1).toBool())
            item = item->parent();
        return item;
    };
    require(chapter->isExpanded(), "The current page exposes its sections");
    auto* page_outline = chapter->child(0);
    require(page_outline && page_outline->text(0) == ui("On this page") &&
                page_outline->childCount() > 0,
            "Group headings even on pages without child topics");
    auto* first_heading = page_outline->child(0);
    contents->itemActivated(first_heading, 0);
    require(contents->currentItem() == first_heading &&
                reader->textCursor().block().text() == first_heading->text(0),
            "Jump to a page heading from the contents tree");
    contents->itemActivated(chapter, 0);
    // Reproduce collations in which longer substring matches sort first.
    auto* collision = new QListWidgetItem("Example and execution trace");
    terms->insertItem(0, collision);
    keyword->setText(QStringLiteral("exe"));
    require(terms->currentItem() && terms->currentItem()->text() == "EXE",
            "Exact key takes precedence over an earlier substring match");
    delete collision;
    const auto key_entries = terms->findItems(QStringLiteral("EXE"), Qt::MatchExactly);
    require(key_entries.size() > 1 &&
                std::ranges::is_sorted(
                    key_entries, {},
                    [](const QListWidgetItem* entry) { return entry->data(Qt::UserRole).toInt(); }),
            "Repeated key entries follow manual reading order");
    keyword->setText(QStringLiteral("EXE"));
    QMetaObject::invokeMethod(keyword, "returnPressed");
    require(reader->verticalScrollBar()->value() > 0, "Jump from index to a section");
    go_back->trigger();
    require(active_topic() == chapter && go_forward->isEnabled(), "Manual history back");
    go_forward->trigger();
    require(active_topic() == chapter && reader->verticalScrollBar()->value() > 0 &&
                reader->textCursor().selectedText() == QString(QChar::ObjectReplacementCharacter),
            "Stay on the same manual page and restore the selected key in history");
    contents->itemActivated(chapter, 0);
    require(reader->verticalScrollBar()->value() == 0, "Page contents returns to the title");
    keyword->setText(QStringLiteral("EXE"));
    require(terms->currentItem() && terms->currentItem()->text() == QStringLiteral("EXE"),
            "Manual index includes calculator keys");
    QMetaObject::invokeMethod(keyword, "returnPressed");
    require(reader->textCursor().selectedText() == QString(QChar::ObjectReplacementCharacter),
            "Open an index entry for a calculator key");
    reader->copy();
    require(QApplication::clipboard()->text() == QStringLiteral("EXE"),
            "Copy a physical key as text");
    keyword->clear();
    search->setText(QStringLiteral("tap \"EXE\""));
    QMetaObject::invokeMethod(search, "returnPressed");
    require(active_topic() == contents->topLevelItem(1) &&
                reader->textCursor().selectedText() == QStringLiteral("tap \"EXE\""),
            "Search jumps to Lua syntax in a separate topic");
    search->clear();
    reader->anchorClicked(QUrl(QStringLiteral("lua-start.en.html")));
    require(active_topic() == contents->topLevelItem(1)->child(0)->child(0) &&
                contents->topLevelItem(1)->isExpanded() &&
                reader->toPlainText().contains(QStringLiteral("UTF-8")),
            "A reference link opens a child page and expands its chapter");
    go_back->trigger();
    require(active_topic() == contents->topLevelItem(1), "Back to reference overview");
    go_forward->trigger();
    require(active_topic() == contents->topLevelItem(1)->child(0)->child(0),
            "Forward to linked reference page");
    go_back->trigger();
    go_back->trigger();
    require(active_topic() == chapter, "Back across topics");
    reader->moveCursor(QTextCursor::Start);
    search->setText(QStringLiteral("EXE"));
    QMetaObject::invokeMethod(search, "returnPressed");
    require(reader->textCursor().selectedText() == QString(QChar::ObjectReplacementCharacter),
            "Find labels of keys shown as images");
    search->clear();
    const auto exe_key = [&] {
        return reader->document()
            ->resource(QTextDocument::ImageResource, QUrl(QStringLiteral("key:EXE")))
            .value<QImage>();
    };
    const auto original_skin = window.current_skin_path();
    const auto original_key = exe_key();
    window.select_skin(QStringLiteral("builtin:variant/9750-giii-pink"));
    require(!original_key.isNull() && !exe_key().isNull() && original_key != exe_key(),
            "Open manual follows calculator skin");
    window.select_skin(original_skin);
    const auto key_height = exe_key().height();
    QWheelEvent wheel_zoom(QPointF(16, 16), QPointF(16, 16), {}, QPoint(0, 120), Qt::NoButton,
                           Qt::ControlModifier, Qt::NoScrollPhase, false);
    QApplication::sendEvent(reader->viewport(), &wheel_zoom);
    require(exe_key().height() > key_height, "Zoom scales skin keys with text");
    book->findChild<QAction*>("manual-zoom-out")->trigger();
    book->resize(manual_size);
    require(set_ui_language(QStringLiteral("zh_CN"), false), "Switch manual language");
    QApplication::processEvents();
    require(reader->toPlainText().contains(QStringLiteral("开始使用 Emu98")) &&
                book->windowTitle() == QStringLiteral("用户手册 - Emu98"),
            "Localize open manual");
    require(contents->topLevelItemCount() == 4 && contents->topLevelItem(0)->childCount() > 0 &&
                contents->topLevelItem(0)->text(0) == QStringLiteral("开始使用 Emu98") &&
                contents->accessibleName() == QStringLiteral("目录") &&
                sidebar->tabText(1) == QStringLiteral("索引"),
            "Localize open contents with the page");
    require(terms->findItems(QStringLiteral("保存和恢复进度"), Qt::MatchExactly).size() == 1 &&
                terms->findItems(QStringLiteral("保"), Qt::MatchExactly).isEmpty() &&
                terms->findItems(QStringLiteral("存和恢复进度"), Qt::MatchExactly).isEmpty(),
            "An anchor or fallback font must not split a Chinese heading");
    contents->setCurrentItem(contents->topLevelItem(0));
    const auto duplicates = terms->findItems(QStringLiteral("文件格式"), Qt::MatchExactly);
    require(duplicates.size() >= 2 && duplicates.at(0)->toolTip() != duplicates.at(1)->toolTip(),
            "Same index heading in different books");
    capture_dialog(book, "EMU98_QT_TEST_MANUAL_CAPTURE");
    reader->anchorClicked(QUrl(QStringLiteral("python.zh_CN.html")));
    require(!exe_key().isNull() &&
                reader->toPlainText().contains(QChar::ObjectReplacementCharacter) &&
                !reader->toPlainText().contains("[[key:"),
            "Python instructions use physical key images");
    auto* python_book = active_topic();
    require(python_book->childCount() > 0 &&
                python_book->child(0)->text(0) == QStringLiteral("Python 教程"),
            "Tutorial first in Python contents");
    capture_dialog(book, "EMU98_QT_TEST_PYTHON_HOME");
    contents->itemActivated(python_book->child(0), 0);
    capture_dialog(book, "EMU98_QT_TEST_PYTHON_TUTORIAL");
    require(contents->topLevelItem(0)->childCount() == 0,
            "Only the current page displays an outline");
    reader->anchorClicked(QUrl(QStringLiteral("python-interpreter.zh_CN.html#section-2")));
    const auto emphasis = reader->document()->find(QStringLiteral("交互模式"),
                                                   reader->textCursor().block().next().position());
    require(!emphasis.isNull() && emphasis.charFormat().fontItalic(), "Emphasis in Python prose");
    reader->anchorClicked(QUrl(QStringLiteral("python-arithmetic.zh_CN.html#section-1")));
    reader->anchorClicked(QUrl(QStringLiteral("#fn-1")));
    require(reader->textCursor().charFormat().anchorHref() == "#fnref-1",
            "Open the footnote from a superscript");
    reader->anchorClicked(QUrl(QStringLiteral("#fnref-1")));
    require(reader->textCursor().charFormat().anchorHref() == "#fn-1",
            "Return to the footnote reference");
    reader->anchorClicked(QUrl(QStringLiteral("python-versions.zh_CN.html")));
    QImage previous_model;
    for (const auto* name : {"fx-9750GIII", "fx-9860GIII", "Graph 35+E II"}) {
        auto model = reader->document()->find(QString::fromLatin1(name));
        require(!model.isNull() && model.selectionStart() >= 2, "A model name remains searchable");
        model.setPosition(model.selectionStart() - 2);
        model.movePosition(QTextCursor::NextCharacter, QTextCursor::KeepAnchor);
        const auto icon = model.charFormat().toImageFormat();
        const auto miniature = reader->document()
                                   ->resource(QTextDocument::ImageResource, QUrl(icon.name()))
                                   .value<QImage>();
        require(icon.name() == QStringLiteral("model:") + name && !miniature.isNull() &&
                    miniature != previous_model && miniature.hasAlphaChannel() &&
                    miniature.pixelColor(0, 0).alpha() < 128,
                "Use the referenced machine's own transparent face before its name");
        previous_model = miniature;
    }
    auto* zoom_in = book->findChild<QAction*>("manual-zoom-in");
    const auto model_height = [&] {
        auto model = reader->document()->find("fx-9860GIII");
        model.setPosition(model.selectionStart() - 2);
        model.movePosition(QTextCursor::NextCharacter, QTextCursor::KeepAnchor);
        return model.charFormat().toImageFormat().height();
    };
    const auto original_height = model_height();
    zoom_in->trigger();
    require(model_height() > original_height, "Zoom scales model illustrations with text");
    book->findChild<QAction*>("manual-zoom-out")->trigger();
    capture_dialog(book, "EMU98_QT_TEST_MANUAL_MODELS");
    reader->anchorClicked(QUrl(QStringLiteral("python-17-editor.zh_CN.html")));
    const auto text_inset = [&] {
        return reader->cursorRect(QTextCursor(reader->document())).left() +
               reader->horizontalScrollBar()->value();
    };
    const auto image_cursor = reader->document()->find(QString(QChar::ObjectReplacementCharacter));
    const auto figure = image_cursor.charFormat().toImageFormat();
    const auto screenshot = reader->document()
                                ->resource(QTextDocument::ImageResource, QUrl(figure.name()))
                                .value<QImage>();
    require(figure.name() == QStringLiteral("images/program.zh_CN.png") && !screenshot.isNull() &&
                figure.width() > 0 && figure.width() <= screenshot.width() &&
                figure.width() + 2 * text_inset() <= reader->viewport()->width(),
            "Local screenshot fits the manual text column");
    capture_dialog(book, "EMU98_QT_TEST_MANUAL_SCREENSHOT");
    require(qAbs(figure.width() * reader->devicePixelRatioF() - screenshot.width()) < 1 &&
                figure.width() <= 710 && figure.isAnchor(),
            "Inline screenshot uses the requested device density");
    reader->anchorClicked(QUrl(figure.anchorHref()));
    auto* viewer = book->findChild<QDialog*>("manual-figure");
    auto* original = viewer ? viewer->findChild<QLabel*>() : nullptr;
    require(viewer && viewer->isVisible() && original &&
                original->pixmap().size() == QSize(1420, 760),
            "Open the original screenshot independently of column width");
    viewer->close();
    reader->anchorClicked(QUrl(QStringLiteral("basic-01-program.zh_CN.html")));
    require(!exe_key().isNull() &&
                reader->toPlainText().contains(QChar::ObjectReplacementCharacter),
            "BASIC instructions use physical key images");
    reader->anchorClicked(QUrl(QStringLiteral("python-02-lexical.zh_CN.html#section-2")));
    require(reader->textCursor().block().text().contains(QStringLiteral("标识符")),
            "Reference subsection anchor");
    reader->anchorClicked(QUrl(QStringLiteral("python-14-plot.zh_CN.html")));
    auto* graphics = active_topic()->parent();
    auto* library = graphics ? graphics->parent() : nullptr;
    require(graphics && graphics->text(0) == QStringLiteral("图形与显示") && library &&
                library->text(0) == QStringLiteral("Python 标准库") &&
                library->parent() == contents->topLevelItem(3) && library->isExpanded() &&
                graphics->isExpanded() &&
                reader->toPlainText().contains(QStringLiteral("绘图函数")) &&
                reader->toPlainText().contains(QStringLiteral("cp.get_pixel")),
            "Chinese Python overview links to the graphics API");
    capture_dialog(book, "EMU98_QT_TEST_PYTHON_MANUAL_CAPTURE");
    const auto sample = reader->document()->find("import casioplot");
    require(!sample.isNull(), "Python manual code example");
    auto token = sample;
    token.setPosition(sample.selectionStart() + 1);
    require(token.charFormat().foreground().color() == ink(Ink::keyword, "casio-python"),
            "Python manual uses selected syntax colors");
    auto* copy_example = reader->findChild<QToolButton*>("manual-copy-code");
    auto* open_example = reader->findChild<QToolButton*>("manual-open-code");
    require(copy_example && open_example && !copy_example->isVisible(),
            "Code actions hidden before hover");
    reader->setTextCursor(sample);
    reader->ensureCursorVisible();
    const QPointF code_point = reader->cursorRect(sample).center();
    QMouseEvent over_code(QEvent::MouseMove, code_point,
                          reader->viewport()->mapToGlobal(code_point.toPoint()), Qt::NoButton,
                          Qt::NoButton, Qt::NoModifier);
    QApplication::sendEvent(reader->viewport(), &over_code);
    require(copy_example->isVisible() && open_example->isVisible(), "Hover Python example");
    const auto aligned_actions = [&] {
        const auto* panel = copy_example->parentWidget();
        const auto margin = text_inset();
        return panel->x() >= margin &&
               panel->geometry().right() < reader->viewport()->width() - margin;
    };
    require(aligned_actions(), "Python example actions stay inside the reading column");
    capture_dialog(book, "EMU98_QT_TEST_CODE_HOVER");
    self_test_report("Code example clipboard and editor");
    copy_example->click();
    require(QApplication::clipboard()->text().contains("import casioplot as cp\n") &&
                QApplication::clipboard()->text().contains("cp.get_pixel("),
            "Copy unformatted Python example");
    open_example->click();
    auto* example_editor = window.findChild<QMainWindow*>("program-editor-window");
    auto* example_source =
        example_editor ? example_editor->findChild<QPlainTextEdit*>("program-source") : nullptr;
    require(example_source && example_editor->isVisible() && example_editor->isWindowModified() &&
                example_source->toPlainText() == QApplication::clipboard()->text(),
            "Open example as unsaved Python source");
    example_source->clear();
    require(!example_editor->isWindowModified(), "Cleared example");
    example_editor->close();
    book->raise();
    reader->anchorClicked(QUrl(QStringLiteral("python-shell.zh_CN.html")));
    auto shell = reader->document()->find("import math");
    require(!shell.isNull(), "Python SHELL transcript");
    shell.setPosition(shell.selectionStart() + 1);
    require(shell.charFormat().foreground().color() == ink(Ink::keyword, "casio-python"),
            "Highlight Python input in SHELL transcripts");
    reader->setTextCursor(shell);
    reader->ensureCursorVisible();
    const QPointF shell_point = reader->cursorRect(shell).center();
    QMouseEvent over_shell(QEvent::MouseMove, shell_point,
                           reader->viewport()->mapToGlobal(shell_point.toPoint()), Qt::NoButton,
                           Qt::NoButton, Qt::NoModifier);
    QApplication::sendEvent(reader->viewport(), &over_shell);
    require(copy_example->isVisible() && !open_example->isVisible() && aligned_actions(),
            "SHELL transcripts can be copied but are not scripts");
    capture_dialog(book, "EMU98_QT_TEST_SHELL");
    copy_example->click();
    require(QApplication::clipboard()->text().startsWith(">>> import math\n"),
            "Copy original SHELL prompts");
    reader->anchorClicked(QUrl(QStringLiteral("python-library.zh_CN.html")));
    reader->anchorClicked(QUrl(QStringLiteral("python-13-math.zh_CN.html#api-math.sqrt")));
    require(reader->textCursor().selectedText() == "math.sqrt" &&
                active_topic()->parent()->parent() == library,
            "Open an exact library definition");
    go_back->trigger();
    require(active_topic() == library, "Return to the Python library");
    reader->anchorClicked(QUrl(QStringLiteral("python-11-builtins.zh_CN.html")));
    auto* scroll = reader->verticalScrollBar();
    const int middle = scroll->maximum() / 2;
    scroll->setValue(middle);
    reader->anchorClicked(QUrl(QStringLiteral("python.zh_CN.html")));
    go_back->trigger();
    require(middle > 0 && qAbs(scroll->value() - middle) <= 1,
            "Back restores the previous reading position within a long page");
    sidebar->setCurrentIndex(2);
    search->setText("ValueError");
    auto* hits = book->findChild<QListWidget*>("manual-hits");
    auto* match_count = book->findChild<QLabel*>("manual-match-count");
    auto* enlarge = book->findChild<QAction*>("manual-zoom-in");
    require(hits && match_count && enlarge && hits->count() > 5 &&
                hits->item(4)->text().contains("Python") &&
                hits->item(4)->data(Qt::AccessibleTextRole).toString().contains("ValueError"),
            "Search result includes the book and matching passage");
    hits->setCurrentRow(4);
    contents->itemActivated(contents->topLevelItem(0), 0);
    hits->itemClicked(hits->currentItem());
    require(reader->textCursor().selectedText() == "ValueError", "Revisit selected search result");
    const auto hit_number = match_count->text();
    const auto hit_start = reader->textCursor().selectionStart();
    enlarge->trigger();
    require(hits->currentRow() == 4 && match_count->text() == hit_number &&
                reader->textCursor().selectionStart() == hit_start &&
                reader->textCursor().selectedText() == "ValueError",
            "Zoom preserves the fifth search match and its selection");
    QMetaObject::invokeMethod(search, "returnPressed");
    require(hits->currentRow() == 5, "Continue from the same match after zoom");
    contents->itemActivated(contents->topLevelItem(0), 0);
    require(set_ui_language(QStringLiteral("en"), false), "Restore manual language");
    QApplication::processEvents();
    require(reader->toPlainText().contains(QStringLiteral("Getting started with Emu98")),
            "Restore English manual content");
    book->close();
    bool about_ok = false;
    QTimer::singleShot(0, [&] {
        auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
        if (!dialog || dialog->objectName() != QStringLiteral("about-emu98-dialog"))
            return;
        const auto* version = dialog->findChild<QLabel*>(QStringLiteral("about-version"));
        const auto* commit = dialog->findChild<QLabel*>(QStringLiteral("about-build-commit"));
        const auto* logo = dialog->findChild<QLabel*>(QStringLiteral("about-logo"));
        const auto* disclaimer = dialog->findChild<QLabel*>(QStringLiteral("about-disclaimer"));
        const auto hash = QString::fromLatin1(EMU98_BUILD_COMMIT);
        const auto* nameLabel = dialog->findChild<QLabel*>(QStringLiteral("about-name"));
        about_ok =
            version && nameLabel && nameLabel->text() == QStringLiteral("Emu98") &&
            version->font().pointSize() < nameLabel->font().pointSize() &&
            version->geometry().bottom() == nameLabel->geometry().bottom() &&
            version->fontMetrics().descent() + version->contentsMargins().bottom() ==
                nameLabel->fontMetrics().descent() + nameLabel->contentsMargins().bottom() &&
            version->text() == QStringLiteral("%1 “%2”").arg(QCoreApplication::applicationVersion(),
                                                             QStringLiteral(EMU98_CODENAME)) &&
            logo && logo->pixmap().size() == QSize(128, 128) && disclaimer &&
            disclaimer->text().contains(QStringLiteral("CASIO COMPUTER CO., LTD.")) && commit &&
            (hash == QStringLiteral("unknown") ||
             (commit->openExternalLinks() &&
              commit->text().contains(QStringLiteral("/commit/") + hash) &&
              commit->text().contains(QStringLiteral(">") + hash.left(7) +
                                      QStringLiteral("</a>"))));
        capture_dialog(dialog, "EMU98_QT_TEST_ABOUT_CAPTURE");
        const auto initial = dialog->height();
        auto* details = dialog->findChild<QPushButton*>("about-details");
        auto* texts = dialog->findChild<QComboBox*>("about-licenses");
        auto* terms_view = dialog->findChild<QPlainTextEdit*>("about-license-text");
        about_ok = about_ok && details && !details->icon().isNull() &&
                   details->iconSize() == QSize(12, 12) && texts && terms_view &&
                   !terms_view->isVisible();
        if (about_ok) {
            details->click();
            about_ok = !details->icon().isNull() && details->text() == ui("Details") &&
                       terms_view->isVisible() && terms_view->isReadOnly() &&
                       dialog->height() > initial &&
                       terms_view->toPlainText().contains("GNU GENERAL PUBLIC LICENSE");
            capture_dialog(dialog, "EMU98_QT_TEST_ABOUT_DETAILS");
            about_ok = about_ok && texts->currentText().contains("GPL") &&
                       texts->currentData() == "LICENSE";
            for (int i = 0; i < texts->count(); ++i)
                about_ok = about_ok && !texts->itemText(i).endsWith(".txt");
            texts->setCurrentIndex(texts->findData("Pygments.txt"));
            about_ok = about_ok && terms_view->toPlainText().contains("Pygments");
            details->click();
            about_ok = about_ok && !terms_view->isVisible() && dialog->height() == initial;
        }
        dialog->accept();
    });
    about->trigger();
    require(about_ok && captures_ok, "Native About dialog and visual checkpoints");
    window.close();
}

void debug_workspace_test(QApplication& app) {
    std::vector<u8> rom(gii_sh4a.flash_bytes, 0xff);
    std::copy_n("CASIOWIN", 8, rom.begin() + gii_sh4a.signature_offset);
    constexpr std::array<u8, 8> code{0x21, 0x02, 0x62, 0x12, 0xaf, 0xfe, 0, 9};
    std::ranges::copy(code, rom.begin());
    CalculatorWindow window(std::make_unique<Machine>(rom), {}, true);
    window.show();
    window.test_machine([](Machine& m) {
        m.cpu.r[0] = 0x12345678;
        m.cpu.r[1] = 0x88001000;
        m.cpu.r[15] = 0x88001000;
        constexpr std::array<u8, 4> bytes{0x80, 0, 0, 0};
        m.debug_write_array(0x88000000, bytes);
    });
    window.refresh();
    auto* debug = window.findChild<QMenu*>(QStringLiteral("debug-menu"));
    auto* view = window.findChild<QMenu*>(QStringLiteral("view-menu"));
    auto* menu = view->findChild<QMenu*>("debug-windows-menu");
    const auto* layout = view->findChild<QMenu*>("layout-menu");
    require(!debug && layout && menu &&
                view->actions().indexOf(menu->menuAction()) ==
                    view->actions().indexOf(layout->menuAction()) + 1 &&
                menu->actions().size() >= 15,
            "Subwindows follow Layouts in View");
    require(
        !view->actions().contains(window.findChild<QAction*>(QStringLiteral("storage-action"))) &&
            window.findChild<QMenu*>(QStringLiteral("storage-menu"))
                ->actions()
                .contains(window.findChild<QAction*>(QStringLiteral("storage-action"))),
        "Storage window belongs to Storage and connection");
    const auto show_dock = [&](const char* name) {
        auto* dock = window.findChild<QDockWidget*>(QString::fromLatin1(name));
        require(dock && menu->actions().contains(dock->toggleViewAction()),
                "Debug menu opens real dock");
        dock->toggleViewAction()->trigger();
        dock->raise();
        app.processEvents();
        return dock;
    };
    const auto wait_for = [&](const auto& predicate) {
        QEventLoop loop;
        QTimer poll;
        poll.setInterval(20);
        QObject::connect(&poll, &QTimer::timeout, &loop, [&] {
            if (predicate())
                loop.quit();
        });
        poll.start();
        QTimer::singleShot(4000, &loop, &QEventLoop::quit);
        if (!predicate())
            loop.exec();
        return predicate();
    };
    auto* timers = show_dock("debug-timers-dock");
    auto* timer_table = timers->findChild<QTableWidget*>(QStringLiteral("debug-timer-table"));
    require(timer_table && wait_for([&] { return timer_table->rowCount() == 9; }),
            "Real timer values in dock");
    auto* edit_timer = timers->findChild<QPushButton*>(QStringLiteral("debug-edit-timer"));
    require(edit_timer && edit_timer->isEnabled(), "Timer editor available while paused");
    timer_table->selectRow(0);
    QTimer::singleShot(0, [] {
        auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
        if (!dialog)
            return;
        const auto fields = dialog->findChildren<QLineEdit*>();
        if (fields.size() == 3) {
            fields[0]->setText(QStringLiteral("00001234"));
            fields[1]->setText(QStringLiteral("00001230"));
            fields[2]->setText(QStringLiteral("00000001"));
        }
        if (auto* checkbox = dialog->findChild<QCheckBox*>())
            checkbox->setChecked(true);
        dialog->accept();
    });
    edit_timer->click();
    require(window.test_machine([](Machine& m) {
        const auto timer = m.inspect_hardware().timers[0];
        return timer.reload == 0x1234 && timer.counter == 0x1230 && timer.enabled;
    }),
            "Timer editor changes actual hardware state");
    timers->hide();
    auto* frozen = show_dock("debug-freezes-dock");
    auto* freeze_target = frozen->findChild<QLineEdit*>(QStringLiteral("debug-freeze-target"));
    auto* freeze_value = frozen->findChild<QLineEdit*>(QStringLiteral("debug-freeze-value"));
    auto* freeze_set = frozen->findChild<QPushButton*>(QStringLiteral("debug-freeze-set"));
    auto* freeze_clear = frozen->findChild<QPushButton*>(QStringLiteral("debug-freeze-clear"));
    auto* freeze_table = frozen->findChild<QTableWidget*>(QStringLiteral("debug-freeze-table"));
    require(freeze_target && freeze_value && freeze_set && freeze_clear && freeze_table,
            "Freeze controls");
    freeze_target->setText(QStringLiteral("R0"));
    freeze_value->setText(QStringLiteral("12345678"));
    freeze_set->click();
    require(freeze_table->rowCount() == 1 && window.test_machine([](Machine& m) {
        return m.debug_freezes().size() == 1 && m.cpu.r[0] == 0x12345678;
    }),
            "Freeze controls reach machine");
    freeze_clear->click();
    require(freeze_table->rowCount() == 0 &&
                window.test_machine([](Machine& m) { return m.debug_freezes().empty(); }),
            "Clear freezes");
    frozen->hide();
    auto* ports = show_dock("debug-ports-dock");
    auto* port_tabs = ports->findChild<QTabWidget*>();
    auto* port_table = ports->findChild<QTableWidget*>(QStringLiteral("debug-editable-port-table"));
    auto* edit_port = ports->findChild<QPushButton*>(QStringLiteral("debug-edit-port"));
    require(port_tabs && port_table && edit_port, "Port editor controls");
    port_tabs->setCurrentIndex(1);
    require(wait_for([&] { return port_table->rowCount() == 19; }), "Native port catalog");
    port_table->selectRow(3); // PQDR output latch.
    QTimer::singleShot(0, [] {
        auto* dialog = qobject_cast<QInputDialog*>(QApplication::activeModalWidget());
        if (!dialog)
            return;
        dialog->setTextValue(QStringLiteral("3E"));
        dialog->accept();
    });
    edit_port->click();
    require(window.test_machine([](Machine& m) {
        const auto entries = m.debug_editable_ports();
        return entries[3].address == 0xa405013a && entries[3].value == 0x3e;
    }),
            "Port editor changes the hardware latch");
    ports->hide();
    auto* variables = show_dock("debug-variables-dock");
    auto* variable_table =
        variables->findChild<QTableWidget*>(QStringLiteral("debug-variable-table"));
    require(variable_table && variable_table->rowCount() == 0,
            "Unknown synthetic ROM has no fabricated BASIC variables");
    variables->hide();
    auto* basic = show_dock("debug-basic-dock");
    auto* basic_source = basic->findChild<QTableWidget*>(QStringLiteral("debug-basic-source"));
    auto* basic_frames = basic->findChild<QTableWidget*>(QStringLiteral("debug-basic-frames"));
    require(basic_source && basic_source->rowCount() == 0 && basic_frames &&
                basic_frames->rowCount() == 0 &&
                basic->findChild<QPushButton*>(QStringLiteral("debug-basic-over")) &&
                basic->findChild<QPushButton*>(QStringLiteral("debug-basic-out")) &&
                basic->findChild<QPushButton*>(QStringLiteral("debug-basic-next")) &&
                basic->findChild<QPushButton*>(QStringLiteral("debug-basic-toggle")),
            "BASIC source dock does not fabricate programs for a synthetic ROM");
    basic->hide();
    auto* trace = show_dock("debug-trace-dock");
    auto* capture = trace->findChild<QCheckBox*>(QStringLiteral("debug-capture-instructions"));
    auto* trace_text = trace->findChild<QPlainTextEdit*>(QStringLiteral("debug-instruction-trace"));
    require(capture && trace_text, "Trace controls");
    capture->setChecked(true);
    window.advance(2);
    require(
        wait_for([&] { return trace_text->toPlainText().contains(QStringLiteral("A0000002")); }),
        "Execution trace from guest instructions");
    window.advance(600);
    capture->setChecked(false);
    const auto captured =
        window.test_machine([](Machine& m) { return m.inspect_trace().instructions.size(); });
    require(captured > 512 && wait_for([&] {
                return trace_text->toPlainText().count(QLatin1Char('\n')) == qsizetype(captured);
            }),
            "Pause to read every trace record");
    auto* scroll_trace = trace_text->verticalScrollBar();
    scroll_trace->setValue(12);
    capture->setChecked(true);
    window.advance(6);
    capture->setChecked(false);
    require(wait_for([&] {
                return trace_text->toPlainText().count(QLatin1Char('\n')) > qsizetype(captured);
            }) &&
                scroll_trace->value() == 12,
            "Reading position survives trace append");
    auto* clear = trace->findChild<QPushButton*>(QStringLiteral("clear-instruction-trace"));
    require(clear && !trace->findChild<QPushButton*>(QStringLiteral("clear-all-traces")),
            "Trace docks only clear their own channel");
    clear->click();
    require(wait_for([&] { return trace_text->toPlainText().isEmpty(); }),
            "Clear instruction trace");
    trace->hide();
    auto* stack = show_dock("debug-stack-dock");
    auto* stack_table = stack->findChild<QTableWidget*>(QStringLiteral("debug-stack-table"));
    require(stack_table && wait_for([&] { return stack_table->rowCount() == 32; }) &&
                stack_table->item(0, 1)->text() == QStringLiteral("12345678"),
            "System stack data");
    auto* capture_calls = stack->findChild<QCheckBox*>(QStringLiteral("debug-capture-calls"));
    auto* call_table = stack->findChild<QTableWidget*>(QStringLiteral("debug-call-table"));
    require(capture_calls && call_table, "Call capture panel");
    capture_calls->setChecked(true);
    require(window.test_machine([](Machine& m) { return m.inspect_call_stack().enabled; }),
            "Call capture toggle reaches actual machine");
    capture_calls->setChecked(false);
    stack->hide();
    auto* add_memory = menu->findChild<QAction*>(QStringLiteral("debug-add-memory"));
    auto* add_visualizer = menu->findChild<QAction*>(QStringLiteral("debug-add-visualizer"));
    require(add_memory && add_visualizer, "Additional memory actions");
    add_memory->trigger();
    add_memory->trigger();
    add_visualizer->trigger();
    app.processEvents();
    const auto views =
        window.findChildren<QPlainTextEdit*>(QStringLiteral("debug-extra-memory-view"));
    auto* image = window.findChild<QLabel*>(QStringLiteral("debug-memory-image"));
    require(views.size() == 2 && views[0]->toPlainText().contains(QStringLiteral("80 00 00 00")),
            "Independent memory views");
    require(image && !image->pixmap().isNull() &&
                image->pixmap().toImage().pixel(0, 0) == qRgb(0, 0, 0) &&
                image->pixmap().toImage().pixel(2, 0) == qRgb(255, 255, 255),
            "Memory visualizer uses actual RAM bits");
    for (auto* dock : window.findChildren<QDockWidget*>())
        if (dock->objectName().startsWith(QStringLiteral("debug-extra-memory-")))
            dock->close();
    QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    require(window.findChildren<QPlainTextEdit*>(QStringLiteral("debug-extra-memory-view")).empty(),
            "Closed dynamic memory panels destroyed");
    for (int i = 0; i < 13; ++i) {
        add_memory->trigger();
        const auto current =
            window.findChildren<QPlainTextEdit*>(QStringLiteral("debug-extra-memory-view"));
        require(current.size() == 1, "Dynamic memory registry releases closed view");
        auto* extra = current[0]->parentWidget();
        while (extra && !qobject_cast<QDockWidget*>(extra))
            extra = extra->parentWidget();
        require(extra, "Find dynamic memory dock");
        extra->close();
        QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    }
    auto* tester = show_dock("script-dock");
    auto* script = tester->findChild<QPlainTextEdit*>("script-source");
    auto* run = tester->findChild<QToolButton*>("script-execute");
    auto* result = tester->findChild<QLabel*>("script-status");
    auto* mode = tester->findChild<QAction*>("script-isolated");
    auto* create = tester->findChild<QToolButton*>("script-new");
    require(script && script->isReadOnly() && run && result && mode && create, "Lua controls");
    const auto before = window.test_machine([](Machine& m) { return m.status_json(); });
    create->click();
    auto* editor = window.findChild<QMainWindow*>("program-editor-window");
    require(editor && editor->isVisible(), "Lua opens the program editor");
    auto* source = editor->findChild<QPlainTextEdit*>("program-source");
    auto* execute = editor->findChild<QAction*>("program-debug");
    require(source && execute, "Run script in editor");
    source->setPlainText("assert(emu.isolated)\nrun(8)\nassert(calc.cpu.r2==0x12345678)\nassert("
                         "calc.memory.read32(0x88001000)==0x12345678)");
    tester->hide();
    editor->findChild<QAction*>("program-run-isolated")->trigger();
    require(script->toPlainText() == source->toPlainText() && tester->isVisible() &&
                !tester->isFloating() && window.dockWidgetArea(tester) == Qt::RightDockWidgetArea,
            "Lua opens docked progress panel");
    require(wait_for([&] { return run->isEnabled(); }) && result->text() == ui("Completed") &&
                window.test_machine([](Machine& m) { return m.status_json(); }) == before,
            "Isolated Lua execution");
    const auto capture_panel = qEnvironmentVariable("EMU98_QT_TEST_SCRIPT_DOCK_CAPTURE");
    if (!capture_panel.isEmpty())
        tester->grab().save(capture_panel);
    require(wait_for([&] { return execute->isEnabled(); }), "Editor re-enables Lua after success");
    source->setPlainText("assert(confirm('Check <b>text</b>'))");
    execute->trigger();
    require(wait_for([&] { return window.findChild<QMessageBox*>("script-dialog") != nullptr; }),
            "Lua prompt");
    auto* prompt = window.findChild<QMessageBox*>("script-dialog");
    require(prompt->textFormat() == Qt::PlainText && prompt->text() == "Check <b>text</b>",
            "Plain script message");
    prompt->button(QMessageBox::Yes)->click();
    require(wait_for([&] { return execute->isEnabled() && result->text() == ui("Completed"); }),
            "Lua receives confirmation");
    source->setPlainText("assert(false)");
    execute->trigger();
    require(wait_for([&] { return result->text() == ui("Failed"); }) &&
                window.test_machine([](Machine& m) { return m.status_json(); }) == before,
            "Failed script isolated");
    require(wait_for([&] { return execute->isEnabled(); }), "Editor re-enables Lua after failure");
    source->setPlainText("press '7'\nwait(duration.s(60))");
    execute->trigger();
    auto* pause = tester->findChild<QPushButton*>("script-pause");
    auto* stop = tester->findChild<QPushButton*>("script-stop");
    require(pause && stop && pause->isEnabled() && stop->isEnabled(), "Script controls");
    pause->click();
    require(result->text() == ui("Paused"), "Lua paused");
    stop->click();
    require(wait_for([&] { return result->text() == ui("Stopped"); }), "Stop while paused");
    source->clear();
    source->document()->setModified(false);
    window.close();
    app.processEvents();
}
// Opt-in real firmware UI test; all source is created with the stock PRGM editor.
void python_modules_ui_test(QApplication& app, Session session) {
    QTemporaryDir directory;
    require(directory.isValid(), "Temporary Python project");
    const auto script = [&](const QString& name, const QByteArray& content) {
        QFile output(directory.filePath(name));
        require(output.open(QIODevice::WriteOnly) && output.write(content) == content.size(),
                "Write Python module");
    };
    script("main.py", "from arith import twice\nq=21\nresult=twice(q)\nprint(result)\n");
    script("arith.py", "import num\ndef twice(n):\n    mid=num.add(n,n)\n    return mid\n");
    script("num.py", "def add(a,b):\n    x=a+b\n    return x\n");
    script("junk.py", QByteArray("bad\0source", 10));
    CalculatorWindow view(std::move(session), {}, true);
    view.show();
    view.open_program_editor(directory.filePath("arith.py"), {}, 3);
    auto* editor = view.findChild<QMainWindow*>("program-editor-window");
    auto* source = view.findChild<QPlainTextEdit*>("program-source");
    auto* stack = view.findChild<QTableWidget*>("debug-python-frames");
    auto* vars = view.findChild<QTableWidget*>("debug-python-variables");
    auto* file_name = view.findChild<QLineEdit*>("program-name");
    auto* point = view.findChild<QAction*>("program-breakpoint");
    auto* run = view.findChild<QAction*>("program-debug");
    auto* step = view.findChild<QAction*>("program-into");
    auto* out = view.findChild<QAction*>("program-out");
    auto* stop = view.findChild<QAction*>("program-stop");
    require(editor && source && stack && vars && file_name && point && run && step && out && stop,
            "Python project editor controls");
    point->trigger();
    view.open_program_editor(directory.filePath("main.py"));
    source->appendPlainText("# import junk\nlabel='import junk'");
    const auto unsaved = source->toPlainText();
    const auto wait_for = [&](const auto& predicate) {
        QElapsedTimer timer;
        timer.start();
        while (!predicate() && timer.elapsed() < 10000) {
            app.processEvents(QEventLoop::AllEvents, 20);
            QEventLoop loop;
            QTimer::singleShot(20, &loop, &QEventLoop::quit);
            loop.exec();
        }
        return predicate();
    };
    const auto stopped = [&](int frames, const QString& file, int line) {
        return wait_for([&] {
            return !view.observation().running && step->isEnabled() &&
                   stack->rowCount() == frames && stack->item(0, 2) &&
                   stack->item(0, 2)->text() == file && file_name->text() == file &&
                   source->textCursor().blockNumber() == line - 1;
        });
    };
    require(wait_for([&] { return run->isEnabled(); }), "Start Python project");
    const bool ambiguous = !QFileInfo::exists(directory.filePath("Arith.py"));
    if (ambiguous)
        script("Arith.py", "def twice(n): return 0\n");
    for (bool send : {false, true}) {
        bool picked = false, reviewed = false;
        QTimer watch;
        QObject::connect(&watch, &QTimer::timeout, &view, [&] {
            auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
            if (!dialog)
                return;
            auto* list = dialog->findChild<QTreeWidget*>();
            auto* apply = dialog->findChild<QPushButton*>("python-accept");
            if (dialog->objectName() == "python-module-picker") {
                picked = list && list->topLevelItemCount() == 2 && list->currentItem() &&
                         list->currentItem()->text(0) == "arith.py";
                if (picked && apply) {
                    apply->click();
                    return;
                }
            } else if (dialog->objectName() == "python-transfer") {
                reviewed = list && list->topLevelItemCount() == 3 &&
                           list->topLevelItem(0)->text(0) == "main.py" &&
                           list->findItems("arith.py", Qt::MatchExactly).size() == 1 &&
                           list->findItems("num.py", Qt::MatchExactly).size() == 1;
                if (reviewed && send && apply) {
                    apply->click();
                    return;
                }
            }
            dialog->reject();
        });
        watch.start(20);
        run->trigger();
        watch.stop();
        require(picked == ambiguous && reviewed,
                "Choose a matching module and review the complete transfer before F5");
    }
    require(stopped(2, "arith.py", 3) && source->toPlainText().contains("def twice") &&
                stack->item(1, 2)->text() == "main.py",
            "F5 transfers dependencies and honors a module-only breakpoint");
    step->trigger();
    require(stopped(3, "num.py", 2) && source->toPlainText().contains("def add"),
            "Python step into a transitive dependency");
    stack->selectRow(1);
    require(wait_for([&] {
                return source->toPlainText().contains("def twice") &&
                       !vars->findItems("n", Qt::MatchExactly).empty();
            }),
            "Python caller source and locals");
    stack->selectRow(0);
    require(wait_for([&] { return source->toPlainText().contains("def add"); }),
            "Python current frame");
    out->trigger();
    require(stopped(2, "arith.py", 4), "Python return to first module");
    out->trigger();
    require(stopped(1, "main.py", 4) && source->toPlainText() == unsaved &&
                editor->isWindowModified() && !source->isReadOnly() &&
                !vars->findItems("42", Qt::MatchExactly).empty(),
            "Python return to unsaved entry source and imported result");
    source->setPlainText("from arith import twice\nq=21\nresult=twice(q)\nprint(result)\n");
    stop->trigger();
    view.close();
}

int python_ui_test(QApplication& app, const QString& path) {
    QFile file(path);
    require(file.open(QIODevice::ReadOnly), "Open native Python test ROM");
    const auto bytes = file.readAll();
    Session session(Machine::open_giii_research(std::vector<u8>(bytes.begin(), bytes.end())));
    session.run(200'000'000);
    session.machine().key("EXIT");
    session.run(120'000'000);
    python_modules_ui_test(app, session.fork());
    constexpr std::string_view script =
        "def twice(a):\n    return a*2\nx = 3\ny = twice(x)\nprint(y)\n";
    session.import_storage(std::array{StorageFile{"DEMO.py", {script.begin(), script.end()}}});
    session.machine().key("EXIT");
    session.run(120'000'000);
    CalculatorWindow window(std::move(session), {}, true);
    window.show();
    window.python_layout();
    auto* source = window.findChild<QTableWidget*>(QStringLiteral("debug-python-source"));
    auto* values = window.findChild<QTableWidget*>(QStringLiteral("debug-python-variables"));
    auto* frames = window.findChild<QTableWidget*>(QStringLiteral("debug-python-frames"));
    auto* enable = window.findChild<QCheckBox*>(QStringLiteral("debug-python-enable"));
    auto* select = window.findChild<QPushButton*>(QStringLiteral("debug-python-select"));
    auto* toggle = window.findChild<QPushButton*>(QStringLiteral("debug-python-toggle"));
    auto* into = window.findChild<QPushButton*>(QStringLiteral("debug-python-next"));
    auto* out = window.findChild<QPushButton*>(QStringLiteral("debug-python-out"));
    auto* assign = window.findChild<QPushButton*>(QStringLiteral("debug-python-assign"));
    auto* edit = window.findChild<QPushButton*>(QStringLiteral("debug-python-editor"));
    const auto wait_for = [&](const auto& predicate) {
        QElapsedTimer timer;
        timer.start();
        while (!predicate() && timer.elapsed() < 5000) {
            app.processEvents(QEventLoop::AllEvents, 20);
            QEventLoop loop;
            QTimer::singleShot(20, &loop, &QEventLoop::quit);
            loop.exec();
        }
        return predicate();
    };
    require(source && values && frames && enable && select && toggle && into && out && assign &&
                edit && wait_for([&] { return source->isVisible() && select->isEnabled(); }),
            "Native Python layout");
    QTimer::singleShot(0, &window, [] {
        if (auto* dialog = qobject_cast<QInputDialog*>(QApplication::activeModalWidget()))
            dialog->accept();
    });
    select->click();
    require(enable->isChecked() && source->rowCount() >= 5 &&
                source->item(3, 2)->text() == QStringLiteral("y = twice(x)") && edit->isEnabled(),
            "Native Python source selection");
    source->selectRow(3);
    toggle->click();
    require(!source->item(3, 0)->text().isEmpty(), "Python source breakpoint");
    edit->click();
    auto* editor = window.findChild<QMainWindow*>(QStringLiteral("program-editor-window"));
    require(editor && editor->isVisible(), "Python debugger opens the program editor");
    auto* start = editor->findChild<QAction*>(QStringLiteral("program-debug"));
    require(start && wait_for([&] { return start->isEnabled(); }), "Python F5 action");
    start->trigger();
    require(wait_for([&] {
                return frames->rowCount() == 1 && frames->item(0, 1)->text() == QStringLiteral("4");
            }) &&
                into->isEnabled(),
            "Python source stop");
    auto* code = editor->findChild<QPlainTextEdit*>(QStringLiteral("program-source"));
    auto* step = editor->findChild<QAction*>(QStringLiteral("program-into"));
    require(code && step && wait_for([&] { return step->isEnabled(); }) &&
                code->toPlainText().contains(QStringLiteral("y = twice(x)")) &&
                code->textCursor().blockNumber() == 3,
            "Python editor links to paused source line");
    step->trigger();
    require(wait_for([&] { return !window.observation().running && frames->rowCount() == 2; }) &&
                source->currentRow() == 1 &&
                frames->item(0, 0)->text() == QStringLiteral("twice") && values->rowCount() >= 2 &&
                values->item(0, 0)->text() == ui("Parameter") &&
                values->item(0, 1)->text() == QStringLiteral("a") &&
                values->item(0, 3)->text() == QStringLiteral("3"),
            "Python stack and argument");
    values->selectRow(0);
    require(assign->isEnabled(), "Small argument editable");
    QTimer::singleShot(0, &window, [] {
        if (auto* dialog = qobject_cast<QInputDialog*>(QApplication::activeModalWidget())) {
            dialog->setIntValue(7);
            dialog->accept();
        }
    });
    assign->click();
    require(values->item(0, 3)->text() == QStringLiteral("7") && out->isEnabled(),
            "Edited Python argument");
    out->click();
    require(wait_for([&] { return !window.observation().running && source->currentRow() == 4; }) &&
                frames->rowCount() == 1 &&
                !values->findItems(QStringLiteral("14"), Qt::MatchExactly).empty(),
            "Python step out and edited result");
    enable->click();
    require(!enable->isChecked() && !into->isEnabled(), "Python detach");
    window.close();
    std::cout << "PASS Qt native Python debugger\n";
    return 0;
}
int basic_ui_test(QApplication& app, const QString& path) {
    QFile file(path);
    require(file.open(QIODevice::ReadOnly), "Open native BASIC test ROM");
    const auto bytes = file.readAll();
    const bool giii = bytes.size() == giii_firmware_bytes;
    require(giii || bytes.size() == gii_sh4a.flash_bytes || bytes.size() == 0x250000 ||
                bytes.size() == 0x270000,
            "Native BASIC test ROM size");
    std::vector<u8> image(giii ? giii_firmware_bytes : gii_sh4a.flash_bytes, 0xff);
    std::copy(bytes.begin(), bytes.end(), image.begin());
    Session session(giii ? Machine::open_giii_research(image)
                         : Machine::open_image(image, false, NorProfile{}));
    auto& m = session.machine();
    if (giii) {
        session.run(200'000'000);
        m.key("EXIT");
        session.run(120'000'000);
    } else {
        session.run(m.profile.architecture == CpuArchitecture::sh3 ? 25'000'000 : 40'000'000);
    }
    if (m.profile.architecture == CpuArchitecture::sh3)
        for (auto key : {"F6", "EXE", "MENU"}) {
            m.key(key);
            session.run(15'000'000);
        }
    for (auto key :
         {"MENU",  "B",     "F3",    "SIN",   "EXE",   "1",     "STORE", "A",     "EXE",   "2",
          "+",     "3",     "SHIFT", "0",     "STORE", "B",     "EXE",   "B",     "+",     "1",
          "STORE", "C",     "EXE",   "7",     "STORE", "D",     "EXE",   "SHIFT", "*",     "1",
          ",",     "2",     ",",     "3",     "SHIFT", "/",     "STORE", "SHIFT", "1",     "1",
          "EXE",   "SHIFT", "+",     "SHIFT", "+",     "2",     "+",     "3",     "SHIFT", "0",
          ",",     "4",     "SHIFT", "-",     "SHIFT", "+",     "0",     ",",     "NEG",   "5",
          "SHIFT", "0",     "SHIFT", "-",     "SHIFT", "-",     "STORE", "SHIFT", "2",     "B",
          "EXE",   "SHIFT", "2",     "B",     "SHIFT", "+",     "1",     ",",     "1",     "SHIFT",
          "-",     "+",     "SHIFT", "1",     "1",     "SHIFT", "+",     "2",     "SHIFT", "-",
          "STORE", "E",     "EXE",   "EXIT"}) {
        m.key(key);
        session.run(m.profile.model_ips / 3);
    }
    CalculatorWindow window(std::move(session), {}, true);
    window.resize(1120, 760);
    window.show();
    const auto palette_capture = qEnvironmentVariable("EMU98_QT_TEST_NATIVE_PALETTE_CAPTURE");
    if (!palette_capture.isEmpty()) {
        DisplayPreferences staged;
        bool captured = false;
        QTimer::singleShot(0, [&] {
            if (auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget())) {
                captured = dialog->grab().save(palette_capture);
                dialog->reject();
            }
        });
        (void)manage_display_palettes(&window, staged, window.observation().lcd);
        require(captured, "Native LCD palette preview capture");
    }
    const auto wait_for = [&](const auto& predicate) {
        QElapsedTimer timer;
        timer.start();
        while (!predicate() && timer.elapsed() < 5000) {
            app.processEvents(QEventLoop::AllEvents, 20);
            QEventLoop loop;
            QTimer::singleShot(20, &loop, &QEventLoop::quit);
            loop.exec();
        }
        return predicate();
    };
    auto* basic = window.findChild<QDockWidget*>(QStringLiteral("debug-basic-dock"));
    auto* variables = window.findChild<QDockWidget*>(QStringLiteral("debug-variables-dock"));
    require(basic && variables, "Native debugger docks");
    basic->show();
    basic->raise();
    auto* source = basic->findChild<QTableWidget*>(QStringLiteral("debug-basic-source"));
    auto* frames = basic->findChild<QTableWidget*>(QStringLiteral("debug-basic-frames"));
    auto* enable = basic->findChild<QCheckBox*>(QStringLiteral("debug-basic-enable"));
    auto* toggle = basic->findChild<QPushButton*>(QStringLiteral("debug-basic-toggle"));
    auto* into = basic->findChild<QPushButton*>(QStringLiteral("debug-basic-next"));
    auto* out = basic->findChild<QPushButton*>(QStringLiteral("debug-basic-out"));
    auto* state = basic->findChild<QLabel*>(QStringLiteral("debug-basic-status"));
    auto* current_program =
        basic->findChild<QLabel*>(QStringLiteral("debug-basic-current-program"));
    auto* current_line = basic->findChild<QLabel*>(QStringLiteral("debug-basic-current-line"));
    require(source && frames && enable && toggle && into && out && state && current_program &&
                current_line && wait_for([&] { return source->rowCount() == 7; }),
            "Real BASIC source and independent status controls");
    require(source->isColumnHidden(2) && frames->isColumnHidden(2) && !out->isEnabled() &&
                !into->isEnabled() && !toggle->isEnabled(),
            "Initial control availability");
    require(source->horizontalHeader()->sectionResizeMode(3) == QHeaderView::Interactive &&
                source->textElideMode() == Qt::ElideNone && !source->wordWrap(),
            "Native BASIC long source is horizontally readable");
    auto* search = basic->findChild<QLineEdit*>(QStringLiteral("debug-basic-find"));
    auto* next_match = basic->findChild<QPushButton*>(QStringLiteral("debug-basic-find-next"));
    auto* previous_match = basic->findChild<QPushButton*>(QStringLiteral("debug-basic-find-prev"));
    require(search && next_match && previous_match, "Native source search controls");
    search->setText(QStringLiteral("b"));
    require(next_match->isEnabled() && source->currentRow() >= 0 &&
                source->item(source->currentRow(), 3)
                    ->text()
                    .contains(QStringLiteral("B"), Qt::CaseInsensitive),
            "Case-insensitive source search");
    const auto match = source->currentRow();
    const auto offset = source->item(match, 2)->text();
    next_match->click();
    previous_match->click();
    require(source->rowCount() == 7 && source->currentRow() == match &&
                source->item(match, 2)->text() == offset,
            "Search navigation preserves native statement offsets");
    search->clear();
    enable->click();
    require(enable->isChecked() && into->isEnabled() && !out->isEnabled(), "Enable native BASIC");
    source->selectRow(2);
    require(toggle->isEnabled(), "Select a source breakpoint");
    toggle->click();
    require(window.test_machine([](Machine& guest) {
        return guest.debug_basic_inspection().breakpoints.size() == 1;
    }),
            "Source breakpoint reaches original machine");
    auto* resume = basic->findChild<QPushButton*>(QStringLiteral("debug-basic-continue"));
    require(resume && resume->isEnabled(), "BASIC program launch control");
    resume->click();
    require(wait_for([&] {
                return frames->rowCount() == 1 && current_line->text() == QStringLiteral("3");
            }) &&
                current_program->text() == QStringLiteral("D") && state->text() == ui("Paused") &&
                source->currentRow() == 2 && !out->isEnabled(),
            "Native stop updates source and status");
    variables->show();
    variables->raise();
    auto* vars = variables->findChild<QTableWidget*>(QStringLiteral("debug-variable-table"));
    auto* edit = variables->findChild<QPushButton*>(QStringLiteral("debug-edit-variable"));
    require(vars && edit && wait_for([&] { return vars->rowCount() == 26; }) &&
                vars->item(1, 1)->text() == ui("Complex") &&
                vars->item(1, 2)->text() == QStringLiteral("2 + 3i") && vars->isColumnHidden(3) &&
                !edit->isEnabled(),
            "Typed native variable view");
    vars->selectRow(1);
    require(edit->isEnabled(), "Complex variable is editable");
    bool dialog_seen = false;
    QTimer::singleShot(0, [&] {
        auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
        if (!dialog)
            return;
        auto* real = dialog->findChild<QLineEdit*>(QStringLiteral("debug-variable-real"));
        auto* imaginary = dialog->findChild<QLineEdit*>(QStringLiteral("debug-variable-imaginary"));
        auto* buttons = dialog->findChild<QDialogButtonBox*>();
        dialog_seen = real && imaginary && buttons && real->text() == QStringLiteral("2") &&
                      imaginary->text() == QStringLiteral("3");
        if (!dialog_seen) {
            dialog->reject();
            return;
        }
        real->setText(QStringLiteral("4.25"));
        imaginary->setText(QStringLiteral("-1.5"));
        buttons->button(QDialogButtonBox::Ok)->click();
        if (dialog->isVisible()) {
            dialog_seen = false;
            dialog->reject();
        }
    });
    edit->click();
    require(dialog_seen &&
                wait_for([&] { return vars->item(1, 2)->text() == QStringLiteral("4.25 - 1.5i"); }),
            "Native complex editor has separate inputs and commits exact value");
    require(vars->item(1, 2)->font().bold() &&
                vars->item(1, 2)->background().style() != Qt::NoBrush,
            "Recently edited scalar is highlighted");
    window.splitDockWidget(basic, variables, Qt::Horizontal);
    window.resizeDocks({basic, variables}, {360, 310}, Qt::Horizontal);
    app.processEvents();
    const auto capture = qEnvironmentVariable("EMU98_QT_TEST_BASIC_CAPTURE");
    if (!capture.isEmpty())
        require(window.grab().save(capture), "Capture native BASIC debugger workspace");
    into->click();
    require(wait_for([&] {
                return !window.observation().running && current_line->text() == QStringLiteral("4");
            }) &&
                window.test_machine([](Machine& guest) {
                    return inspect_basic_scalars(guest)[2].complex == BasicComplex{"5.25", "-1.5"};
                }),
            "Step Into executes native complex arithmetic after editing");
    // Run the original calculator's array assignments and stop before reading them.
    window.test_machine([](Machine& guest) {
        const auto programs = guest.debug_basic_programs();
        const auto p = std::ranges::find(programs, std::string("D"), &BasicProgram::name);
        if (p == programs.end() || p->statements.size() != 7)
            throw Fault("Native Qt array fixture missing");
        guest.debug_basic_break("D", p->statements[6].offset);
        guest.debug_basic_resume(false);
    });
    window.advance(15'000'000);
    require(wait_for([&] { return current_line->text() == QStringLiteral("7"); }),
            "Native array assignments completed");
    auto* tabs = variables->findChild<QTabWidget*>(QStringLiteral("debug-variable-tabs"));
    auto* catalog = variables->findChild<QTableWidget*>(QStringLiteral("debug-array-catalog"));
    auto* grid = variables->findChild<QTableView*>(QStringLiteral("debug-array-grid"));
    auto* edit_cell = variables->findChild<QPushButton*>(QStringLiteral("debug-array-edit"));
    require(tabs && catalog && grid && edit_cell && tabs->count() == 3, "Native array controls");
    tabs->setCurrentIndex(1);
    require(wait_for([&] { return catalog->rowCount() >= 2; }), "Native array catalog");
    const auto select_array = [&](const QString& name) {
        for (int row = 0; row < catalog->rowCount(); ++row) {
            if (catalog->item(row, 0)->text() == name) {
                catalog->selectRow(row);
                return;
            }
        }
        throw Fault("Native array not visible in Qt catalog");
    };
    select_array(ui("List %1").arg(1));
    require(wait_for([&] {
                return grid->model()->rowCount() == 3 && grid->model()->columnCount() == 1;
            }),
            "List grid dimensions");
    grid->setCurrentIndex(grid->model()->index(1, 0));
    require(edit_cell->isEnabled(), "List cell is editable");
    bool cell_dialog_seen = false;
    QTimer::singleShot(0, [&] {
        auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
        if (!dialog)
            return;
        auto* real = dialog->findChild<QLineEdit*>(QStringLiteral("debug-array-real"));
        auto* imaginary = dialog->findChild<QLineEdit*>(QStringLiteral("debug-array-imaginary"));
        auto* buttons = dialog->findChild<QDialogButtonBox*>();
        cell_dialog_seen = real && !imaginary && buttons && real->text() == QStringLiteral("2");
        if (!cell_dialog_seen) {
            dialog->reject();
            return;
        }
        real->setText(QStringLiteral("10.25"));
        buttons->button(QDialogButtonBox::Ok)->click();
        if (dialog->isVisible()) {
            cell_dialog_seen = false;
            dialog->reject();
        }
    });
    edit_cell->click();
    require(cell_dialog_seen && wait_for([&] {
                return grid->model()->index(1, 0).data().toString() == QStringLiteral("10.25");
            }),
            "List edit through Qt dialog");
    require(grid->model()->index(1, 0).data(Qt::BackgroundRole).isValid() &&
                !grid->model()->index(0, 0).data(Qt::BackgroundRole).isValid(),
            "Only changed list cell is highlighted");
    select_array(ui("Mat %1").arg(QStringLiteral("B")));
    require(wait_for([&] {
                return grid->model()->rowCount() == 2 && grid->model()->columnCount() == 2;
            }),
            "Matrix grid dimensions");
    grid->setCurrentIndex(grid->model()->index(0, 0));
    require(edit_cell->isEnabled(), "Complex matrix cell is editable");
    cell_dialog_seen = false;
    QTimer::singleShot(0, [&] {
        auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
        if (!dialog)
            return;
        auto* real = dialog->findChild<QLineEdit*>(QStringLiteral("debug-array-real"));
        auto* imaginary = dialog->findChild<QLineEdit*>(QStringLiteral("debug-array-imaginary"));
        auto* buttons = dialog->findChild<QDialogButtonBox*>();
        cell_dialog_seen = real && imaginary && buttons && real->text() == QStringLiteral("2") &&
                           imaginary->text() == QStringLiteral("3");
        if (!cell_dialog_seen) {
            dialog->reject();
            return;
        }
        real->setText(QStringLiteral("4.25"));
        imaginary->setText(QStringLiteral("-1.5"));
        buttons->button(QDialogButtonBox::Ok)->click();
        if (dialog->isVisible()) {
            cell_dialog_seen = false;
            dialog->reject();
        }
    });
    edit_cell->click();
    require(cell_dialog_seen && wait_for([&] {
                return grid->model()->index(0, 0).data().toString() ==
                       QStringLiteral("4.25 - 1.5i");
            }),
            "Complex matrix edit through Qt dialog");
    const auto array_capture = qEnvironmentVariable("EMU98_QT_TEST_ARRAY_CAPTURE");
    if (!array_capture.isEmpty()) {
        app.processEvents();
        require(window.grab().save(array_capture), "Capture native array workspace");
    }
    into->click();
    require(wait_for([&] {
                return !window.observation().running && current_line->text() == QStringLiteral("8");
            }) &&
                window.test_machine([](Machine& guest) {
                    return inspect_basic_scalars(guest)['E' - 'A'].complex ==
                           BasicComplex{"14.5", "-1.5"};
                }),
            "Original BASIC uses Qt-edited array values");
    auto* edit_basic = basic->findChild<QPushButton*>(QStringLiteral("debug-basic-editor"));
    require(edit_basic && edit_basic->isEnabled(), "BASIC editor action");
    edit_basic->click();
    auto* editor = window.findChild<QMainWindow*>(QStringLiteral("program-editor-window"));
    require(editor && editor->isVisible(), "Open a running BASIC program");
    auto* step = editor->findChild<QAction*>(QStringLiteral("program-into"));
    require(step && wait_for([&] { return step->isEnabled(); }),
            "BASIC editor bound to the paused debugger");
    step->trigger();
    require(wait_for([&] {
                return !window.observation().running && state->text() == ui("Program completed");
            }) &&
                frames->rowCount() == 0 && !out->isEnabled(),
            "Native completion clears pending step and updates the workspace");
    window.close();
    std::cout << "PASS native Qt BASIC source, breakpoint, step, scalar and array editing\n";
    return 0;
}
// Exercise the desktop's real file-opening path, capability gating, and native
// LCD rendering independently of the private firmware acceptance fixture.
// Composite the expected host shade over one reference pixel, independently
// of the LCD renderer. All physical margins must be shaded as well.
QRgb paused_pixel(QRgb color) {
    QImage swatch(1, 1, QImage::Format_RGB32);
    swatch.fill(color);
    QPainter painter(&swatch);
    painter.fillRect(swatch.rect(), overlay_shade);
    painter.end();
    return swatch.pixel(0, 0);
}
void giii_desktop_test(QApplication& app) {
    const QTemporaryDir directory;
    require(directory.isValid(), "GIII temporary directory");
    std::vector<u8> image(giii_firmware_bytes, u8{0xff});
    std::copy_n("838A", 4, image.begin() + 0x300);
    image[0x304] = 0;
    image[0x305] = 0x55;
    image[0x337] = 2;
    std::copy_n("CASIOABS", 8, image.begin() + 0x338);
    std::copy_n("2019.0318.1507", 14, image.begin() + 0xffb0);
    std::copy_n("CASIOWIN", 8, image.begin() + 0x10000);
    std::copy_n("03.50.0000", 10, image.begin() + 0x10020);
    const auto sum = [&](unsigned begin, unsigned end) {
        return std::accumulate(image.begin() + begin, image.begin() + end, u32{0});
    };
    const auto store = [&](unsigned offset, u32 value) {
        for (unsigned i = 0; i < 4; ++i)
            image[offset + i] = u8(value >> (24 - 8 * i));
    };
    store(0xfffc, sum(0, 0x300) + sum(0x340, 0xffc0));
    store(0x3afff8, sum(0x10000, 0x3afff8));
    const auto path = directory.filePath(QStringLiteral("unknown.bin"));
    write_export(path, image);
    auto selected = open_rom_path(nullptr, path);
    require(selected.has_value(), "GIII ROM chooser accepts structured firmware prefix");
    CalculatorWindow window(std::move(selected->machine), selected->path, true);
    window.show();
    app.processEvents();
    require(window.findChild<QAction*>(QStringLiteral("create-giii-unit")) == nullptr,
            "Opening firmware uses the standard ROM picker");
    require(window.current_skin_path() == QStringLiteral("builtin:variant/9750-giii"),
            "GIII skin selected by board, not filename");
    auto* status = window.findChild<QLabel*>(QStringLiteral("status-profile"));
    require(status && status->text() == QStringLiteral("GIII (SH4A)"), "GIII profile shown");
    auto* processor = window.findChild<QLabel*>(QStringLiteral("status-cpu"));
    require(processor && processor->text() == QStringLiteral("SH7305") &&
                processor->toolTip() == QStringLiteral("SH7305"),
            "Compact processor label omits internal annotations");
    auto* storage = window.findChild<QAction*>(QStringLiteral("storage-action"));
    require(storage && storage->isEnabled(), "GIII native storage manager available");
    program_drop_test(window, directory.filePath(QStringLiteral("BUNDLE.G1M")));
    auto* mount = window.findChild<QAction*>(QStringLiteral("msc-mount"));
    require(mount && mount->isEnabled(), "GIII native mount action available");
    auto* storage_manage = window.findChild<QPushButton*>(QStringLiteral("storage-manage"));
    require(storage_manage && storage_manage->menu() &&
                storage_manage->menu()->actions().contains(mount),
            "Storage panel shares the native mount action");
    for (const auto* name : {"serial-connect", "serial-connect-host"}) {
        auto* action = window.findChild<QAction*>(QString::fromLatin1(name));
        require(action && action->isEnabled(), "GIII serial transport available");
    }
    for (const auto* name : {"sd-create", "sd-attach", "sd-import-files"}) {
        auto* action = window.findChild<QAction*>(QString::fromLatin1(name));
        require(action && !action->isEnabled(), "Unqualified GIII desktop action disabled");
    }
    for (const auto* name : {"debug-basic-dock", "debug-variables-dock"}) {
        auto* dock = window.findChild<QDockWidget*>(QString::fromLatin1(name));
        require(dock && dock->widget()->isEnabled(), "GIII semantic debugger available");
    }
    auto* save = window.findChild<QAction*>(QStringLiteral("state-save"));
    require(save && save->isEnabled(), "GIII snapshot action available");
    window.test_machine([](Machine& m) {
        m.write(0xb4000000, 1, 0);
        m.write(0xb4010000, 1, 0x2c);
        m.write(0xb4000000, 1, 8);
        m.write(0xb4010000, 1, 0x80);
        m.write(0xb4010000, 1, 4);
        m.write(0xb4000000, 1, 10);
        m.write(0xb4010000, 1, 0x80);
    });
    window.refresh();
    require(window.observation().lcd[0] == 0x80 &&
                window.rendered().pixel(0, 0) != window.rendered().pixel(1, 0),
            "GIII ML9801A frame reaches Qt renderer");
    const auto state = directory.filePath(QStringLiteral("giii.e98state"));
    window.save_state_file(state);
    window.test_session([](Session& s) { s.restart(); });
    window.load_state_file(state);
    require(window.observation().lcd[0] == 0x80, "GIII Qt snapshot restores LCD");
    const auto skin = load_skin(window.current_skin_path());
    require(skin.display_bounds == QRect(38, 70, 244, 141) &&
                skin.display_active_bounds == QRect(46, 83, 228, 114),
            "GIII independent glass and active geometry loaded from skin");
    window.test_machine([](Machine& m) {
        for (unsigned row = 0; row < 64; ++row) {
            m.write(0xb4000000, 1, 8);
            m.write(0xb4010000, 1, 0x80u | row);
            m.write(0xb4010000, 1, 4);
            m.write(0xb4000000, 1, 10);
            for (unsigned col = 0; col < 16; ++col)
                m.write(0xb4010000, 1, 0xff);
        }
    });
    window.refresh();
    app.processEvents();
    const auto bounds = [&](const char* name) {
        const auto widgets = window.findChildren<QWidget*>(QString::fromLatin1(name));
        const auto visible =
            std::ranges::find_if(widgets, [](QWidget* w) { return w->isVisible(); });
        require(visible != widgets.end(), name);
        const auto picture = (*visible)->grab().toImage();
        const auto ink = paused_pixel(window.rendered().pixel(0, 0));
        QRect active;
        for (int y = 0; y < picture.height(); ++y)
            for (int x = 0; x < picture.width(); ++x)
                if (picture.pixel(x, y) == ink)
                    active |= QRect(x, y, 1, 1);
        require(!active.isEmpty(), "Rendered active pixel area");
        return std::pair{picture.size(), active};
    };
    const auto [glass, active] = bounds("faceplate-lcd");
    require(std::abs(active.x() - qRound(glass.width() * 8.0 / 244)) <= 2 &&
                std::abs(active.y() - qRound(glass.height() * 13.0 / 141)) <= 2 &&
                std::abs(active.width() - qRound(glass.width() * 228.0 / 244)) <= 3 &&
                std::abs(active.height() - qRound(glass.height() * 114.0 / 141)) <= 3,
            "GIII rendered active area leaves reference-derived glass margins");
    window.set_split_display(true);
    app.processEvents();
    const auto [detached, pixels] = bounds("detached-lcd");
    require(std::abs(pixels.width() - std::min(detached.width(), 2 * detached.height())) <= 2,
            "Detached LCD does not inherit physical glass margins");
    require(load_bytes(path, giii_firmware_bytes) == image, "Original GIII input unchanged");
    const auto raw = window.observation().lcd;
    const auto original_ink = window.rendered().pixel(0, 0);
    window.test_machine([](Machine& m) {
        m.write(0xb4000000, 1, 2);
        m.write(0xb4010000, 1, 9);
    });
    window.refresh();
    require(window.observation().lcd == raw && window.rendered().pixel(0, 0) != original_ink,
            "Contrast updates rendered ink without touching VRAM");
    window.set_split_display(false);
    std::vector<u8> legacy(gii_sh4a.flash_bytes, 0xff);
    std::copy_n("CASIOWIN", 8, legacy.begin() + 0x10000);
    std::copy_n("Gy363007\0\0\0\0RENESAS SH735501", 28, legacy.begin() + 0x18000);
    const auto other = directory.filePath(QStringLiteral("GII.bin"));
    write_export(other, legacy);
    QMimeData mime;
    mime.setUrls({QUrl::fromLocalFile(other)});
    QDragEnterEvent enter(QPoint(10, 10), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(&window, &enter);
    QDropEvent drop(QPointF(10, 10), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(&window, &drop);
    window.set_running(false);
    require(drop.isAccepted() &&
                window.current_skin_path() == QString::fromLatin1(default_skin_path),
            "GIII to GII drop immediately rematches the skin");
    window.close();
}

int giii_native_desktop_test(QApplication& app, const QString& path, const QString& output) {
    auto selected = open_rom_path(nullptr, path);
    require(selected.has_value(), "Native GIII ROM opened");
    const auto original = load_bytes(path, giii_sh4a_research.flash_bytes);
    const auto identity = identify_rom(original);
    const auto& code = identity.observed_board_code;
    require(code == "835A" || code == "838A" || code == "837A",
            "Expected qualified GIII retail board");
    CalculatorWindow window(std::move(selected->machine), selected->path, true);
    require(window.current_skin_path() == match_rom_skin(identify_rom(original), path).path,
            "Native GIII faceplate matches board and finish");
    window.resize(430, 820);
    window.show();
    app.processEvents();
    const auto capture = [&](const QString& name) {
        window.refresh();
        app.processEvents();
        require(window.grab().save(QDir(output).filePath(name)), "Native GIII Qt capture");
    };
    const auto tap = [&](const char* key, u64 cycles = 30'000'000) {
        auto* button =
            window.findChild<QPushButton*>(QStringLiteral("key-") + QString::fromLatin1(key));
        require(button && button->isEnabled(), "Native GIII faceplate key");
        button->click();
        window.advance(cycles);
        app.processEvents();
    };
    window.advance(200'000'000);
    capture(QStringLiteral("diagnostic.png"));
    tap("EXIT", 120'000'000);
    const auto menu = window.observation().lcd;
    capture(QStringLiteral("menu.png"));
    const auto state = QDir(output).filePath(QStringLiteral("menu.e98state"));
    window.save_state_file(state);
    tap("1");
    tap("2");
    tap("+");
    tap("3");
    tap("EXE", 60'000'000);
    const auto result = window.observation().lcd;
    const std::string header = "P4\n128 64\n";
    std::vector<u8> pbm(header.begin(), header.end());
    pbm.insert(pbm.end(), result.begin(), result.end());
    // Graph 35+E II 3.71 uses CALCUL, whose F1 label is SUPP.
    // Select one exact reference frame before comparing the LCD.
    const bool calcul =
        identity.os_sha256 == "c098a8cc8329218adb06709b71895a726689e305d0f99fc2873c56d42f8bcea2";
    const auto expected = calcul
                              ? "bf33992707f97c50a5020f8196c98a6e8064aae6ca21c60c2731bcade5afd90c"
                              : "d6ece9b02185af5fa8b0b2bd51446ed50c9124a08c79cccb47fb39a262012243";
    require(sha256(pbm) == expected, "Native GIII calculation frame matches CLI reference");
    capture(QStringLiteral("calculation.png"));
    tap("MENU");
    require(window.observation().lcd == menu, "Return to original GIII menu");
    window.load_state_file(state);
    require(window.observation().lcd == menu, "GIII Qt state restore");
    window.set_split_display(true);
    app.processEvents();
    capture(QStringLiteral("split.png"));
    require(window.observation().lcd == menu && window.observation().cpu.exceptions == 0 &&
                window.observation().cpu.illegal == 0 &&
                load_bytes(path, giii_sh4a_research.flash_bytes) == original,
            "Native GIII GUI remains deterministic and preserves input");
    std::cout << "PASS native GIII Qt " << code << " " << window.current_skin_path().toStdString()
              << " menu, faceplate keys, calculation, state and split LCD\n";
    window.close();
    return 0;
}

int giii_native_storage_test(QApplication& app, const QString& path, const QString& output) {
    auto selected = open_rom_path(nullptr, path);
    require(selected.has_value(), "Native GIII ROM opened");
    const auto original = load_bytes(path, giii_sh4a_research.flash_bytes);
    CalculatorWindow window(std::move(selected->machine), selected->path, true);
    window.resize(780, 820);
    window.show();
    window.advance(200'000'000);
    auto* exit = window.findChild<QPushButton*>(QStringLiteral("key-EXIT"));
    require(exit, "GIII native EXIT button");
    exit->click();
    window.advance(120'000'000);
    auto* dock = window.findChild<QDockWidget*>(QStringLiteral("storage-dock"));
    auto* action = window.findChild<QAction*>(QStringLiteral("storage-action"));
    require(dock && action && action->isEnabled(), "GIII native storage action");
    auto* tree = dock->findChild<QTreeWidget*>(QStringLiteral("storage-tree"));
    auto* refresh = dock->findChild<QPushButton*>(QStringLiteral("storage-refresh"));
    auto* import = dock->findChild<QPushButton*>(QStringLiteral("storage-import"));
    auto* export_file = dock->findChild<QPushButton*>(QStringLiteral("storage-export"));
    require(tree && refresh && import && export_file, "GIII native storage controls");
    const auto wait_for = [&](const auto& ready, const char* message) {
        QElapsedTimer elapsed;
        elapsed.start();
        QEventLoop events;
        while (!ready() && elapsed.elapsed() < 90'000) {
            QTimer::singleShot(25, &events, &QEventLoop::quit);
            events.exec();
            if (auto* error = qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) {
                const auto detail = error->text();
                error->reject();
                throw Fault(detail.toStdString());
            }
        }
        require(ready(), message);
    };
    const auto find = [&](const QString& name) -> QTreeWidgetItem* {
        const auto items = tree->findItems(name, Qt::MatchExactly | Qt::MatchRecursive);
        return items.size() == 1 ? items.front() : nullptr;
    };
    action->trigger();
    wait_for([&] { return refresh->isEnabled() && find(QStringLiteral("@MainMem")); },
             "GIII native FAT catalog ready");
    require(tree->topLevelItemCount() == 1 && find(QStringLiteral("SETUP.g2m")) &&
                !dock->findChild<QAction*>(QStringLiteral("storage-optimize"))->isEnabled(),
            "GIII native catalog has no SD volume or legacy optimizer");
    auto* capacity = dock->findChild<QLabel*>(QStringLiteral("storage-capacity"));
    require(capacity && capacity->text() ==
                            QLocale().toString(qulonglong(3'112'960)) + QStringLiteral(" B"),
            "GIII actual FAT free capacity");
    tree->clearSelection();
    find(QStringLiteral("@MainMem"))->setSelected(true);
    require(import->isEnabled() &&
                !dock->findChild<QAction*>(QStringLiteral("storage-delete"))->isEnabled() &&
                !dock->findChild<QAction*>(QStringLiteral("storage-rename"))->isEnabled(),
            "GIII main root accepts program imports, with no root deletion or rename");
    tree->clearSelection();
    auto* programs = find(QStringLiteral("PROGRAM"));
    require(programs && programs->parent() == find(QStringLiteral("@MainMem")),
            "GIII program import directory missing from projected main memory");
    programs->setSelected(true);
    require(import->isEnabled(), "GIII PROGRAM directory accepts G1M archives");
    tree->clearSelection();
    find(QStringLiteral("SETUP.g2m"))->setSelected(true);
    // Selecting an archive targets its parent memory for mixed imports.
    // SETUP itself is a fixed slot and still needs explicit replacement.
    require(import->isEnabled() &&
                import->toolTip() == ui("Import into %1").arg(ui("Main memory")) &&
                dock->findChild<QAction*>(QStringLiteral("storage-copy"))->isEnabled() &&
                !dock->findChild<QAction*>(QStringLiteral("storage-delete"))->isEnabled(),
            "SETUP selects main memory for import and permits copy but not deletion");
    dock->findChild<QAction*>(QStringLiteral("storage-copy"))->trigger();
    auto* paste_fixed = dock->findChild<QAction*>(QStringLiteral("storage-paste"));
    tree->clearSelection();
    find(QStringLiteral("@MainMem"))->setSelected(true);
    require(paste_fixed && paste_fixed->isEnabled(), "Paste SETUP into the projected main root");
    bool confirmed_fixed = false;
    QTimer::singleShot(0, &window, [&] {
        if (auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget())) {
            auto* summary = dialog->findChild<QLabel*>(QStringLiteral("conflict-summary"));
            auto* copy = dialog->findChild<QPushButton*>(QStringLiteral("conflict-copy"));
            confirmed_fixed = summary && summary->text().contains(QStringLiteral("SETUP.g2m")) &&
                              copy && !copy->isVisible();
            dialog->reject();
        }
    });
    paste_fixed->trigger();
    require(confirmed_fixed, "Replacing an OS record requires explicit confirmation");
    tree->clearSelection();
    programs->setSelected(true);
    require(!paste_fixed->isEnabled(), "SETUP must not be pasted as a BASIC program");
    tree->clearSelection();
    tree->topLevelItem(0)->setSelected(true);
    // Explicit flash-root drops must not inherit the calculator-body default.
    const auto bundle = QDir(output).filePath(QStringLiteral("ROOT.G1M"));
    write_test_program_bundle(bundle);
    QMimeData mime;
    mime.setUrls({QUrl::fromLocalFile(bundle)});
    const auto pos = tree->visualItemRect(tree->topLevelItem(0)).center();
    QDragEnterEvent enter(pos, Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(tree->viewport(), &enter);
    require(enter.isAccepted(), "GIII flash root accepts a program archive");
    auto* memory_root = find(QStringLiteral("@MainMem"));
    memory_root->setExpanded(false);
    const auto hover_at = tree->visualItemRect(memory_root).center();
    QDragMoveEvent hover_memory(hover_at, Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(tree->viewport(), &hover_memory);
    require(hover_memory.isAccepted(), "GIII main memory accepts drag motion");
    QEventLoop hover_wait;
    QTimer::singleShot(900, &hover_wait, &QEventLoop::quit);
    hover_wait.exec();
    require(memory_root->isExpanded() && tree->topLevelItem(0)->isSelected(),
            "The hovered main memory folder expands without selecting it");
    QDragMoveEvent back(pos, Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(tree->viewport(), &back);
    bool flash_selected = false;
    QTimer::singleShot(0, &window, [&] {
        if (auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget())) {
            const auto* combo = dialog->findChild<QComboBox*>(QStringLiteral("import-destination"));
            flash_selected = combo && combo->count() == 2 && combo->currentIndex() == 0;
            dialog->reject();
        }
    });
    QDropEvent drop(pos, Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(tree->viewport(), &drop);
    require(drop.isAccepted() && flash_selected,
            "Flash-root G1M preview preserves the drop target");
    bool validated = false;
    auto* mkdir = dock->findChild<QAction*>(QStringLiteral("storage-mkdir"));
    require(mkdir && mkdir->isEnabled(), "Create GIII directory action");
    QTimer::singleShot(0, &window, [&] {
        if (auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget())) {
            auto* name = dialog->findChild<QLineEdit*>();
            auto* buttons = dialog->findChild<QDialogButtonBox*>();
            if (name && buttons) {
                auto* ok = buttons->button(QDialogButtonBox::Ok);
                name->setText(QStringLiteral("A/B"));
                validated = ok && !ok->isEnabled() && name->text() == QStringLiteral("A/B");
                name->setText(QStringLiteral("AB"));
                validated = validated && ok->isEnabled();
            }
            dialog->reject();
        }
    });
    mkdir->trigger();
    require(validated, "Invalid FAT names remain editable in the open dialog");
    const auto source = QDir(output).filePath(QStringLiteral("Hello world.py"));
    const std::string script = "print(6*7)\r\n";
    write_export(source, std::vector<u8>(script.begin(), script.end()));
    QApplication::setAttribute(Qt::AA_DontUseNativeDialogs, true);
    const auto choose_target = [](QFileDialog* dialog, const QString& target) {
        dialog->setDirectory(QFileInfo(target).absolutePath());
        if (auto* name = dialog->findChild<QLineEdit*>(QStringLiteral("fileNameEdit")))
            name->setText(QFileInfo(target).fileName());
        if (dialog->selectedFiles() != QStringList{target}) {
            dialog->reject();
            return false;
        }
        static_cast<QDialog*>(dialog)->accept();
        return true;
    };
    QTimer picker;
    QString picker_error;
    bool picked = false;
    QObject::connect(&picker, &QTimer::timeout, &window, [&] {
        auto* modal = QApplication::activeModalWidget();
        if (auto* dialog = qobject_cast<QFileDialog*>(modal))
            picked = choose_target(dialog, source);
        else if (auto* error = qobject_cast<QMessageBox*>(modal)) {
            picker_error = error->text();
            error->reject();
        } else if (auto* preview = qobject_cast<QDialog*>(modal);
                   preview && preview->objectName() == QStringLiteral("import-preview"))
            preview->accept();
    });
    const auto prior =
        window.test_session([](Session& session) { return session.save_snapshot(); });
    picker.start(10);
    import->click();
    picker.stop();
    auto* transfer = window.findChild<QDialog*>(QStringLiteral("storage-import-progress"));
    require(picked && transfer && transfer->isVisible() &&
                transfer->windowFlags().testFlag(Qt::WindowCloseButtonHint) &&
                !transfer->findChild<QPushButton*>(),
            "Native import uses the window close button for cancellation");
    transfer->close();
    wait_for([&] { return refresh->isEnabled() && window.menuBar()->isEnabled(); },
             "Closing import progress returns the original session");
    require(!find(QStringLiteral("Hello world.py")) &&
                prior ==
                    window.test_session([](Session& session) { return session.save_snapshot(); }),
            "Cancelled import leaves RAM, flash and CPU unchanged");
    picked = false;
    picker.start(10);
    import->click();
    picker.stop();
    if (!picker_error.isEmpty())
        throw Fault(picker_error.toStdString());
    require(picked, "GIII import picker selected the exact test file");
    wait_for([&] { return refresh->isEnabled() && find(QStringLiteral("Hello world.py")); },
             "GIII Qt native import and refreshed catalog");
    require(capacity->text() == QLocale().toString(qulonglong(3'108'864)) + QStringLiteral(" B"),
            "GIII FAT capacity after import");
    tree->clearSelection();
    find(QStringLiteral("Hello world.py"))->setSelected(true);
    app.processEvents();
    tree->itemDoubleClicked(find(QStringLiteral("Hello world.py")), 0);
    auto* program_window = window.findChild<QMainWindow*>(QStringLiteral("program-editor-window"));
    auto* source_text =
        program_window
            ? program_window->findChild<QPlainTextEdit*>(QStringLiteral("program-source"))
            : nullptr;
    require(program_window && program_window->isVisible() && source_text &&
                source_text->toPlainText() == QStringLiteral("print(6*7)\n"),
            "Open .py by double-click from guest storage");
    program_window->close();
    require(window.grab().save(QDir(output).filePath(QStringLiteral("storage.png"))),
            "Capture actual GIII storage manager");
    const auto check_export = [&](const QString& filename, const std::string& expected) {
        const auto target = QDir(output).filePath(filename);
        require(export_file->isEnabled(), "GIII export button enabled for long filename");
        bool picker_seen = false;
        QTimer save_picker;
        QObject::connect(&save_picker, &QTimer::timeout, &window, [&] {
            if (auto* dialog = qobject_cast<QFileDialog*>(QApplication::activeModalWidget())) {
                picker_seen = choose_target(dialog, target);
            }
        });
        save_picker.start(10);
        export_file->click();
        save_picker.stop();
        require(picker_seen, "GIII save picker selected a distinct destination");
        wait_for([&] { return refresh->isEnabled(); }, "GIII Qt native export completed");
        require(QFileInfo::exists(target), "GIII Qt native export created output");
        require(load_bytes(target, 1024) == std::vector<u8>(expected.begin(), expected.end()) &&
                    load_bytes(path, giii_sh4a_research.flash_bytes) == original,
                "GIII Qt export byte equality and unchanged input");
    };
    check_export(QStringLiteral("readback.py"), script);
    auto* mount = window.findChild<QAction*>(QStringLiteral("msc-mount"));
    require(mount && mount->isEnabled(), "GIII mount action available");
    const std::string updated = "print(7*8)\r\n";
    const auto stage = [&](bool apply) {
        QString vhd;
        bool edited = false;
        int confirmations = 0;
        bool retry = false, repaired = false;
        qint64 geometry_offset = -1;
        char original_byte = 0;
        QString error;
        QTimer host;
        QObject::connect(&host, &QTimer::timeout, &window, [&] {
            auto* modal = QApplication::activeModalWidget();
            if (auto* dialog = qobject_cast<QFileDialog*>(modal)) {
                error = QStringLiteral("Mount must not prompt for a staging filename");
                dialog->reject();
            } else if (auto* prompt = qobject_cast<QMessageBox*>(modal)) {
                if (prompt->icon() == QMessageBox::Question &&
                    prompt->text() == ui("Discard all changes to the mounted drive?")) {
                    const bool resume = ++confirmations == 1 && error.isEmpty() && !apply;
                    prompt->button(resume ? QMessageBox::No : QMessageBox::Yes)->click();
                    return;
                }
                if (prompt->objectName() == QStringLiteral("msc-retry")) {
                    if (apply && !retry && edited && geometry_offset >= 0) {
                        retry = true;
                        for (auto* button : prompt->buttons()) {
                            if (prompt->buttonRole(button) == QMessageBox::AcceptRole) {
                                button->click();
                                return;
                            }
                        }
                    }
                    error = prompt->text();
                    prompt->reject();
                    return;
                }
                if (prompt->icon() != QMessageBox::Information || window.observation().running ||
                    !prompt->windowTitle().startsWith(QFileInfo(path).completeBaseName() +
                                                      QStringLiteral(" (")) ||
                    refresh->isEnabled()) {
                    error = prompt->text();
                    prompt->reject();
                    return;
                }
                const auto location = prompt->property("staging-location").toString();
                if (edited && !apply) {
                    if (location != vhd || !QFileInfo::exists(vhd))
                        error = QStringLiteral("Cancelled discard must keep the mounted VHD");
                    prompt->close();
                    return;
                }
                if (retry && (location != vhd || !QFileInfo::exists(vhd) || repaired)) {
                    error = QStringLiteral("A retry must keep the same temporary VHD");
                    prompt->reject();
                    return;
                }
                vhd = location;
                QFile disk(vhd);
                const auto needle = QByteArray::fromStdString(script);
                const auto replacement = QByteArray::fromStdString(updated);
                if (disk.open(QIODevice::ReadWrite)) {
                    const auto bytes = disk.readAll();
                    if (retry) {
                        repaired = bytes.contains(replacement) && disk.seek(geometry_offset) &&
                                   disk.putChar(original_byte) && disk.flush();
                    } else {
                        const auto offset = bytes.indexOf(needle);
                        edited = offset >= 0 && bytes.lastIndexOf(needle) == offset &&
                                 needle.size() == replacement.size() && disk.seek(offset) &&
                                 disk.write(replacement) == replacement.size() && disk.flush();
                        if (apply && edited) {
                            // Also change the BPB sectors-per-track field. This
                            // leaves file chains intact but must fail writeback.
                            for (qsizetype i = 0; i + 512 < bytes.size(); i += 512) {
                                if ((u8(bytes[i]) == 0xeb || u8(bytes[i]) == 0xe9) &&
                                    bytes[i + 11] == 0 && bytes[i + 12] == 2) {
                                    geometry_offset = i + 24;
                                    original_byte = bytes[geometry_offset];
                                    edited = disk.seek(geometry_offset) &&
                                             disk.putChar(char(original_byte ^ 1)) && disk.flush();
                                    break;
                                }
                            }
                        }
                    }
                    disk.close();
                }
                if (!apply || (retry && !repaired)) {
                    if (!edited || retry)
                        error = QStringLiteral("Missing edited data in staged VHD");
                    QKeyEvent escape(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
                    QApplication::sendEvent(prompt, &escape);
                    return;
                }
                const auto role =
                    apply && edited ? QMessageBox::AcceptRole : QMessageBox::RejectRole;
                for (auto* button : prompt->buttons()) {
                    if (prompt->buttonRole(button) == role) {
                        button->click();
                        return;
                    }
                }
                prompt->reject();
            }
        });
        host.start(20);
        mount->trigger();
        host.stop();
        if (!error.isEmpty())
            throw Fault(error.toStdString());
        require(!vhd.isEmpty() && !QFileInfo::exists(vhd), "Temporary staging VHD removed");
        require(edited, "Unique GIII test payload edited on staging VHD");
        require(apply ? (retry && repaired) : confirmations == 2,
                "Mount supports returning from discard and correcting validation failures");
        require(!window.observation().running, "GIII paused state preserved after mount");
    };
    const auto before = QDir(output).filePath(QStringLiteral("before.e98state"));
    const auto after = QDir(output).filePath(QStringLiteral("discard.e98state"));
    window.save_state_file(before);
    stage(false);
    window.save_state_file(after);
    require(load_bytes(before, 16 * 1024 * 1024) == load_bytes(after, 16 * 1024 * 1024),
            "Discarding a modified staging VHD preserves exact guest state");
    stage(true);
    if (refresh->isEnabled())
        refresh->click();
    wait_for([&] { return refresh->isEnabled() && find(QStringLiteral("Hello world.py")); },
             "GIII catalog available after applying mount");
    tree->clearSelection();
    find(QStringLiteral("Hello world.py"))->setSelected(true);
    check_export(QStringLiteral("mounted.py"), updated);
    tree->itemDoubleClicked(find(QStringLiteral("Hello world.py")), 0);
    program_window = window.findChild<QMainWindow*>(QStringLiteral("program-editor-window"));
    require(program_window && program_window->isVisible(), "Reopen script after mounting");
    source_text = program_window->findChild<QPlainTextEdit*>(QStringLiteral("program-source"));
    require(source_text && source_text->toPlainText() == "print(7*8)\n",
            "Editor reloads current storage");
    source_text->setPlainText("print(4*5)\n");
    program_window->findChild<QAction*>(QStringLiteral("program-save"))->trigger();
    require(!program_window->isWindowModified() && program_window->close(),
            "Save directly to calculator");
    if (refresh->isEnabled())
        refresh->click();
    wait_for([&] { return refresh->isEnabled() && find(QStringLiteral("Hello world.py")); },
             "Catalog available after editing");
    tree->clearSelection();
    find(QStringLiteral("Hello world.py"))->setSelected(true);
    check_export(QStringLiteral("edited.py"), "print(4*5)\r\n");
    require(window.observation().cpu.exceptions == 0 && window.observation().cpu.illegal == 0,
            "GIII Qt native storage CPU state");
    window.save_state_file(QDir(output).filePath(QStringLiteral("storage.e98state")));
    std::cout << "PASS native GIII Qt storage catalog, FAT capacity, long-name import/export, VHD "
                 "discard and commit\n";
    window.close();
    return 0;
}

int self_test(QApplication& app, const QString& private_rom = {}) {
    require(set_ui_language(QStringLiteral("zh_CN"), false) &&
                localized_error("storage operation cancelled") ==
                    QStringLiteral("存储操作已取消") &&
                localized_error("SD edit cancelled") == QStringLiteral("存储操作已取消"),
            "Storage cancellation uses the active UI catalog");
    require(set_ui_language(QStringLiteral("en"), false), "Restore self-test language");
    // Native taskbar geometry may differ from the Qt screen work area.
    const QRect screen_area(1920, 0, 1920, 1080);
    require(fullscreen_overlap_margins(screen_area, QRect(1920, 1020, 1920, 60), 1.5) ==
                    QMargins(0, 0, 0, 40) &&
                fullscreen_overlap_margins(screen_area, QRect(1920, 0, 48, 1080), 1.0) ==
                    QMargins(48, 0, 0, 0) &&
                fullscreen_overlap_margins(screen_area, QRect(0, 1040, 1920, 40), 1.0).isNull() &&
                fullscreen_overlap_margins(screen_area, QRect(2300, 300, 900, 400), 1.0).isNull(),
            "Native taskbar overlap, DPI and multimonitor geometry");
    {
        QMainWindow shell;
        shell.setCentralWidget(new QWidget(&shell));
        shell.statusBar()->showMessage(QStringLiteral("Status"));
        shell.showFullScreen();
        configure_desktop_window(shell);
        // A native WM acknowledges fullscreen asynchronously; capture the
        // settled client geometry, not the pre-fullscreen configure event.
        QElapsedTimer fullscreen_wait;
        fullscreen_wait.start();
        while (shell.windowHandle()->geometry() != shell.screen()->geometry() &&
               fullscreen_wait.elapsed() < 2000) {
            QEventLoop events;
            QTimer::singleShot(20, &events, &QEventLoop::quit);
            events.exec();
        }
        const auto native = shell.windowHandle()->geometry();
        require(native == shell.screen()->geometry(), "Native fullscreen geometry settled");
        shell.setContentsMargins(0, 0, 0, 48);
        shell.layout()->activate();
        app.processEvents();
        require(shell.isFullScreen() && shell.windowHandle()->geometry() == native &&
                    shell.contentsRect().contains(shell.statusBar()->geometry()),
                "Taskbar-safe margin keeps status bar visible without resizing fullscreen");
        require(has_desktop_icons(shell), "Native taskbar window and executable icons");
        shell.close();
    }
    for (const int size : {16, 20, 24, 28, 32, 40, 48, 56, 64, 80, 96, 128, 256})
        require(app.windowIcon().availableSizes().contains(QSize(size, size)),
                "Native application icon resolution missing");
    std::unique_ptr<Machine> machine;
    if (private_rom.isEmpty()) {
        for (bool cancel : {false, true}) {
            QStatusBar progress;
            bool completed = false;
            bool succeeded = false;
            QEventLoop loop;
            auto* task = new BackgroundTask(
                &progress, "Test", {},
                [](const auto& report) {
                    report(1, 2);
                    report(2, 2);
                },
                [&](bool cancelled, const QString& error) {
                    completed = true;
                    succeeded = error.isEmpty() && cancelled == cancel;
                    loop.quit();
                });
            if (cancel)
                task->findChild<QToolButton*>("background-cancel")->click();
            QTimer::singleShot(2000, &loop, &QEventLoop::quit);
            loop.exec();
            require(completed && succeeded,
                    "Background task completion and last-minute cancellation");
        }
        require(sd_image_name("test.img", true) == "test.vhd" &&
                    sd_image_name("demo.IMG", true) == "demo.vhd" &&
                    sd_image_name("name.VHD", false) == "name.img" &&
                    sd_image_name("raw", false) == "raw.img" &&
                    sd_image_name("data.bin", false) == "data.img",
                "SD format determines final suffix");
        self_test_report("Preference and layout migration tests");
        preference_test();
        self_test_report("Debugger tests");
        debug_workspace_test(app);
        self_test_report("Automatic skin tests");
        auto_skin_test();
        self_test_report("GIII desktop tests");
        giii_desktop_test(app);
        self_test_report("Language tests");
        language_test(app);
        self_test_report("Serial window tests");
        serial_window_test(app);
        self_test_report("ROM wizard and About tests");
        rom_wizard_test();
        self_test_report("Main workbench tests");
        CalculatorWindow welcome(std::unique_ptr<Machine>{}, {}, true);
        welcome.show();
        app.processEvents();
        require(has_desktop_icons(welcome), "Taskbar icon on the main calculator window");
        const auto welcome_capture = qEnvironmentVariable("EMU98_QT_TEST_WELCOME_CAPTURE");
        if (!welcome_capture.isEmpty())
            require(welcome.grab().save(welcome_capture), "Capture welcome workspace");
        welcome.close();
        std::vector<u8> rom(gii_sh4a.flash_bytes, 0xff);
        std::copy_n("CASIOWIN", 8, rom.begin() + 0x10000);
        rom[0] = 0xaf;
        rom[1] = 0xfe;
        rom[2] = 0;
        rom[3] = 9;
        machine = std::make_unique<Machine>(rom);
        auto card = make_sd_image(16u * 1024 * 1024);
        const auto le16 = [&](std::size_t offset) {
            return u32(card[offset]) | u32(card[offset + 1]) << 8;
        };
        const auto start = le16(454) | le16(456) << 16;
        const auto boot = std::size_t(start) * 512;
        const auto root =
            (std::size_t(start) + le16(boot + 14) + card[boot + 16] * le16(boot + 22)) * 512;
        std::copy_n("VIEW    TXT", 11, card.begin() + std::ptrdiff_t(root));
        card[root + 11] = 0x20;
        card[root + 26] = 2;
        card[root + 28] = 5;
        for (unsigned table = 0; table < card[boot + 16]; ++table) {
            const auto fat = (std::size_t(start) + le16(boot + 14) + table * le16(boot + 22)) * 512;
            card[fat + 4] = card[fat + 5] = 0xff;
        }
        const auto payload = root + ((le16(boot + 17) * 32 + 511) / 512) * 512;
        std::copy_n("HELLO", 5, card.begin() + std::ptrdiff_t(payload));
        machine->configure_sd(card, false);
    } else {
        machine = open_image(private_rom);
        require(sha256(machine->flash_image()) ==
                    "d1b3380c6b6df5952646df3e96861dd76f361e8eea36a16d5c2a0c5465cdd9ac",
                "wrong private regression ROM");
    }
    CalculatorWindow window(std::move(machine), private_rom, true);
    window.show();
    app.processEvents();
    if (private_rom.isEmpty()) {
        window.test_machine([](Machine& m) {
            m.write(0xb4000000, 1, 4);
            m.write(0xb4010000, 1, 0xc0);
            m.write(0xb4010000, 1, 0);
            m.write(0xb4000000, 1, 7);
            m.write(0xb4010000, 1, 0x80);
        });
        window.refresh();
        require(window.rendered().pixel(0, 0) == qRgb(22, 30, 22) &&
                    window.rendered().pixel(1, 0) == qRgb(211, 220, 196),
                "LCD pixel conversion failed");
        skin_test(window);
        app.processEvents();
        auto* button = window.findChild<QPushButton*>(QStringLiteral("key-EXE"));
        require(button != nullptr, "EXE button absent");
        button->click();
        window.advance(1);
        window.test_machine([](Machine& m) {
            require(m.read(0xa44b0000, 2) == (1u << 10), "button did not reach guest key matrix");
            m.key("", "release-all");
            require(m.read(0xa44b0000, 2) == 0, "key release failed");
        });
        // Key event travels through the actual window event handler.
        QKeyEvent press(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
        QApplication::sendEvent(&window, &press);
        QKeyEvent release(QEvent::KeyRelease, Qt::Key_Return, Qt::NoModifier);
        QApplication::sendEvent(&window, &release);
        window.advance(6'000'000);
        require(window.observation().cpu.illegal == 0, "synthetic GUI run failed");
        // The GUI event loop must continue delivering events while the owner thread runs.
        const auto cycles = window.observation().cpu.cycles;
        window.set_running(true);
        QEventLoop events;
        QTimer::singleShot(100, &events, &QEventLoop::quit);
        events.exec();
        window.set_running(false);
        require(window.observation().cpu.cycles > cycles && !window.observation().running,
                "Background execution and GUI event delivery");
        const auto stopped = window.observation().cpu.cycles;
        QTimer::singleShot(40, &events, &QEventLoop::quit);
        events.exec();
        require(window.observation().cpu.cycles == stopped, "GUI pause barrier");
        auto* storage = window.findChild<QAction*>(QStringLiteral("storage-action"));
        require(storage, "Storage action");
        // Each async operation owns its deadline. A successful early return
        // must not leave a pending quit on the next operation's event loop.
        const auto wait_storage = [](const QPushButton* refresh, const char* message) {
            require(refresh, "Storage refresh control");
            if (!refresh->isEnabled()) {
                QEventLoop loop;
                QTimer poll;
                QObject::connect(&poll, &QTimer::timeout, &loop, [&] {
                    if (refresh->isEnabled())
                        loop.quit();
                });
                poll.start(10);
                QTimer::singleShot(30'000, &loop, &QEventLoop::quit);
                loop.exec();
            }
            require(refresh->isEnabled(), message);
        };
        storage->trigger();
        auto* code_dock = window.findChild<QDockWidget*>(QStringLiteral("disassembly-dock"));
        require(code_dock, "Disassembly dock");
        code_dock->show();
        code_dock
            ->raise(); // A disabled dock can still emit visibilityChanged during a transaction.
        auto* dock = window.findChild<QDockWidget*>(QStringLiteral("storage-dock"));
        require(dock && dock->isVisible(), "Non-modal storage panel");
        auto* filter = dock->findChild<QLineEdit*>(QStringLiteral("storage-filter"));
        auto* tree = dock->findChild<QTreeWidget*>(QStringLiteral("storage-tree"));
        auto* refresh = dock->findChild<QPushButton*>(QStringLiteral("storage-refresh"));
        auto* catalog_status = dock->findChild<QLabel*>(QStringLiteral("storage-status"));
        wait_storage(refresh, "Read-only SD catalog completed");
        require(filter && tree && filter->isEnabled(),
                "SD catalog remains usable when internal storage fails");
        const bool catalog_refused =
            catalog_status && !catalog_status->text().isEmpty() && tree->topLevelItemCount() == 1 &&
            tree->topLevelItem(0)->data(0, Qt::UserRole + 1).toString() == QStringLiteral("@sd") &&
            tree->topLevelItem(0)->childCount() == 1 &&
            tree->topLevelItem(0)->child(0)->text(0) == QStringLiteral("VIEW.TXT");
        require(catalog_refused, "Independent SD read-only catalog after internal refusal");
        require(catalog_status->isHidden() &&
                    window.statusBar()->currentMessage() == catalog_status->text().simplified(),
                "Docked storage uses the main status bar");
        dock->setFloating(true);
        require(catalog_status->isVisible(), "Floating storage carries its own message");
        dock->setFloating(false);
        require(catalog_status->isHidden(), "Docking hides duplicate storage status");
        tree->topLevelItem(0)->setExpanded(true);
        tree->topLevelItem(0)->child(0)->setSelected(true);
        app.processEvents();
        auto* capacity_title = dock->findChild<QLabel*>(QStringLiteral("storage-capacity-title"));
        auto* capacity_chart = dock->findChild<QWidget*>(QStringLiteral("storage-capacity-chart"));
        auto* capacity_panel = dock->findChild<QWidget*>(QStringLiteral("storage-capacity-panel"));
        require(capacity_title && capacity_title->text() == ui("SD card") && capacity_chart &&
                    capacity_chart->isVisible() && capacity_panel &&
                    !capacity_panel->findChild<QProgressBar*>(),
                "Static SD usage panel follows file selection");
        for (const auto* language : {"zh_CN", "en"}) {
            require(set_ui_language(QString::fromLatin1(language), false),
                    "Switch storage language");
            app.processEvents();
            const auto* volume = tree->topLevelItem(0);
            require(volume && volume->text(0) == ui("SD card (%1)").arg(ui("Read-only")) &&
                        volume->isExpanded() && volume->childCount() == 1 &&
                        volume->child(0)->isSelected() &&
                        volume->child(0)->text(1) == ui("%1 bytes").arg(5) &&
                        capacity_title->text() == ui("SD card"),
                    "Storage selection, sizes and titles follow live language changes");
        }
        const auto chart_before = capacity_chart->grab().toImage();
        auto chart_palette = capacity_chart->palette();
        chart_palette.setColor(QPalette::Active, QPalette::Highlight, Qt::red);
        chart_palette.setColor(QPalette::Inactive, QPalette::Highlight, Qt::transparent);
        chart_palette.setCurrentColorGroup(QPalette::Inactive);
        capacity_chart->setPalette(chart_palette);
        require(capacity_chart->grab().toImage() == chart_before,
                "Capacity ring does not use an inactive selection highlight");
        const auto storage_capture = qEnvironmentVariable("EMU98_QT_TEST_STORAGE_CAPTURE");
        if (!storage_capture.isEmpty())
            require(dock->grab().save(storage_capture), "Capture storage properties");
        tree->clearSelection();
        require(capacity_panel->isHidden(), "No stale internal capacity after deselecting SD");
        tree->topLevelItem(0)->setSelected(true);
        require(capacity_chart->isVisible() && capacity_title->text() == ui("SD card"),
                "SD root capacity");
        tree->clearSelection();
        tree->topLevelItem(0)->child(0)->setSelected(true);
        require(!dock->findChild<QAction*>(QStringLiteral("storage-delete"))->isEnabled() &&
                    !dock->findChild<QAction*>(QStringLiteral("storage-rename"))->isEnabled() &&
                    dock->findChild<QPushButton*>(QStringLiteral("storage-export"))->isEnabled(),
                "SD files have independent export without internal flash editing");
        const QTemporaryDir sd_output;
        require(sd_output.isValid(), "SD export directory");
        sd_image_drop_test(window, sd_output);
        const auto output = sd_output.filePath(QStringLiteral("VIEW.TXT"));
        auto* export_button = dock->findChild<QPushButton*>(QStringLiteral("storage-export"));
        const bool native_dialogs = QApplication::testAttribute(Qt::AA_DontUseNativeDialogs);
        QApplication::setAttribute(Qt::AA_DontUseNativeDialogs, true);
        self_test_report("SD export and replacement");
        const auto export_to_path = [&] {
            QTimer picker_timer;
            QObject::connect(&picker_timer, &QTimer::timeout, &events, [&] {
                if (auto* picker = qobject_cast<QFileDialog*>(QApplication::activeModalWidget())) {
                    picker->selectFile(output);
                    // QFileDialog::accept may synchronously enter a nested overwrite
                    // prompt. The running picker timer cannot reenter itself.
                    if (QFileInfo::exists(output))
                        QTimer::singleShot(0, picker, [] {
                            if (auto* prompt =
                                    qobject_cast<QMessageBox*>(QApplication::activeModalWidget()))
                                if (auto* confirm = prompt->button(QMessageBox::Yes))
                                    confirm->click();
                        });
                    static_cast<QDialog*>(picker)->accept();
                } else if (auto* prompt =
                               qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) {
                    if (auto* confirm = prompt->button(QMessageBox::Yes))
                        confirm->click();
                    else
                        prompt->reject();
                } else if (auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget()))
                    dialog->reject();
            });
            picker_timer.start(5);
            export_button->click();
            picker_timer.stop();
            auto* progress = window.findChild<QDialog*>(QStringLiteral("sd-operation-progress"));
            require(progress && progress->isVisible() &&
                        progress->windowModality() == Qt::WindowModal &&
                        progress->findChild<QProgressBar*>(),
                    "SD export shows a modal progress dialog");
            wait_storage(refresh, "SD export completion");
        };
        export_to_path();
        QFile exported(output);
        require(exported.open(QIODevice::ReadOnly) && exported.readAll() == "HELLO",
                "SD export through actual storage panel");
        exported.close();
        require(exported.open(QIODevice::WriteOnly | QIODevice::Truncate) &&
                    exported.write("KEEP") == 4 && exported.flush(),
                "Prepare distinct existing export destination");
        exported.close();
        export_to_path();
        require(exported.open(QIODevice::ReadOnly) && exported.readAll() == "HELLO",
                "SD export replaces the file after confirmation");
        exported.close();
        QApplication::setAttribute(Qt::AA_DontUseNativeDialogs, native_dialogs);
        // A second, writable card tests the real SD edit actions independently
        // from the read-only fixture and the unavailable synthetic internal filesystem.
        {
            std::vector<u8> edit_rom(gii_sh4a.flash_bytes, 0xff);
            std::copy_n("CASIOWIN", 8, edit_rom.begin() + 0x10000);
            // A sleeping guest with no USB stack still refuses internal storage.
            // Avoid spinning through a full cold-boot timeout on every SD refresh.
            edit_rom[0] = 0;
            edit_rom[1] = 0x1b; // SLEEP
            edit_rom[2] = 0xaf;
            edit_rom[3] = 0xfd; // BRA back to SLEEP
            edit_rom[4] = 0;
            edit_rom[5] = 9; // NOP
            sd_open_mode_test(edit_rom, sd_output);
            auto editable_machine = std::make_unique<Machine>(edit_rom);
            editable_machine->configure_sd(make_sd_image(16u * 1024 * 1024), true);
            CalculatorWindow editable_window(std::move(editable_machine), {}, true);
            editable_window.show();
            editable_window.set_running(false);
            const bool native = QApplication::testAttribute(Qt::AA_DontUseNativeDialogs);
            QApplication::setAttribute(Qt::AA_DontUseNativeDialogs, true);
            auto* edit_dock =
                editable_window.findChild<QDockWidget*>(QStringLiteral("storage-dock"));
            auto* edit_tree = edit_dock->findChild<QTreeWidget*>(QStringLiteral("storage-tree"));
            auto* edit_refresh =
                edit_dock->findChild<QPushButton*>(QStringLiteral("storage-refresh"));
            auto* edit_import =
                edit_dock->findChild<QPushButton*>(QStringLiteral("storage-import"));
            auto* edit_rename = edit_dock->findChild<QAction*>(QStringLiteral("storage-rename"));
            auto* edit_delete = edit_dock->findChild<QAction*>(QStringLiteral("storage-delete"));
            const auto wait_edit = [&] {
                wait_storage(edit_refresh, "Writable SD operation completed");
            };
            editable_window.findChild<QAction*>(QStringLiteral("storage-action"))->trigger();
            wait_edit();
            auto root_sd = [&]() {
                for (int i = 0; i < edit_tree->topLevelItemCount(); ++i)
                    if (edit_tree->topLevelItem(i)->data(0, Qt::UserRole + 1).toString() ==
                        QStringLiteral("@sd"))
                        return edit_tree->topLevelItem(i);
                return static_cast<QTreeWidgetItem*>(nullptr);
            };
            auto* sd_root = root_sd();
            require(sd_root && sd_root->childCount() == 0 &&
                        sd_root->text(0) == ui("SD card (%1)").arg(ui("Temporary")),
                    "Empty writable SD root distinguishes an in-memory card");
            sd_root->setSelected(true);
            require(edit_import->isEnabled() && !edit_delete->isEnabled(),
                    "Writable SD root actions");
            const auto input_path = sd_output.filePath(QStringLiteral("EDIT.TXT"));
            QFile input_file(input_path);
            require(input_file.open(QIODevice::WriteOnly) && input_file.write("EDIT", 4) == 4,
                    "Writable SD source fixture");
            input_file.close();
            QTimer dialogs;
            QElapsedTimer dialog_deadline;
            bool dialog_timeout = false;
            dialogs.setInterval(15);
            QObject::connect(&dialogs, &QTimer::timeout, &editable_window, [&] {
                auto* active = QApplication::activeModalWidget();
                if (dialog_deadline.elapsed() > 5000) {
                    dialog_timeout = true;
                    if (auto* dialog = qobject_cast<QDialog*>(active))
                        dialog->reject();
                    return;
                }
                if (auto* picker = qobject_cast<QFileDialog*>(active)) {
                    // ExistingFiles uses asynchronous directory enumeration. Enter
                    // the full filename rather than repeatedly resetting selection.
                    if (auto* edit =
                            picker->findChild<QLineEdit*>(QStringLiteral("fileNameEdit"))) {
                        if (edit->text() != input_path)
                            edit->setText(input_path);
                        static_cast<QDialog*>(picker)->accept();
                    }
                } else if (auto* picker_copy = qobject_cast<QDialog*>(active);
                           picker_copy &&
                           picker_copy->objectName() == QStringLiteral("import-conflicts")) {
                    if (auto* duplicate =
                            picker_copy->findChild<QPushButton*>(QStringLiteral("conflict-copy")))
                        duplicate->click();
                    else
                        picker_copy->reject();
                } else if (auto* prompt =
                               qobject_cast<QInputDialog*>(QApplication::activeModalWidget())) {
                    prompt->setTextValue(QStringLiteral("A/B"));
                    auto* warning = prompt->findChild<QAction*>(QStringLiteral("input-warning"));
                    auto* line = prompt->findChild<QLineEdit*>();
                    auto* submit =
                        prompt->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok);
                    auto* balloon = prompt->findChild<QLabel*>("input-balloon");
                    require(
                        !submit->isEnabled() && line && !line->hasAcceptableInput() && warning &&
                            warning->isVisible() && !warning->toolTip().isEmpty() && balloon &&
                            balloon->isVisible() &&
                            !balloon->geometry().intersects(
                                QRect(submit->mapToGlobal(QPoint()), submit->size())),
                        "Invalid input stays editable and its warning leaves the buttons visible");
                    prompt->setTextValue(QStringLiteral("Renamed file.txt"));
                    require(submit->isEnabled() && line->hasAcceptableInput() &&
                                !warning->isVisible() && !balloon->isVisible(),
                            "Valid name clears warning");
                    prompt->accept();
                } else if (auto* message =
                               qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) {
                    if (auto* yes = message->button(QMessageBox::Yes))
                        yes->click();
                    else
                        message->reject();
                }
            });
            const auto run_dialog_action = [&](auto action) {
                dialog_timeout = false;
                dialog_deadline.restart();
                dialogs.start();
                action();
                dialogs.stop();
                require(!dialog_timeout, "SD edit modal did not accept the fixture");
                auto* progress =
                    editable_window.findChild<QDialog*>(QStringLiteral("sd-operation-progress"));
                require(progress && progress->isVisible() &&
                            progress->windowModality() == Qt::WindowModal &&
                            progress->findChild<QProgressBar*>() &&
                            !progress->findChild<QDialogButtonBox*>() &&
                            progress->windowFlags().testFlag(Qt::WindowCloseButtonHint),
                        "SD edit shows close-to-cancel modal progress");
                wait_edit();
            };
            edit_tree->clearSelection();
            auto* direct_sd_import =
                editable_window.findChild<QAction*>(QStringLiteral("sd-import-files"));
            require(direct_sd_import && direct_sd_import->isEnabled(), "Direct SD import action");
            run_dialog_action([&] { direct_sd_import->trigger(); });
            sd_root = root_sd();
            require(sd_root && sd_root->childCount() == 1 &&
                        sd_root->child(0)->text(0) == QStringLiteral("EDIT.TXT"),
                    "Qt writable SD import");
            edit_tree->clearSelection();
            sd_root->child(0)->setSelected(true);
            require(edit_rename->isEnabled() && edit_delete->isEnabled(),
                    "Writable SD rename/delete actions");
            run_dialog_action([&] { edit_rename->trigger(); });
            sd_root = root_sd();
            require(sd_root && sd_root->childCount() == 1 &&
                        sd_root->child(0)->text(0) == QStringLiteral("Renamed file.txt"),
                    "Qt writable SD rename");
            editable_window.test_machine([](Machine& m) {
                const std::array<std::u16string, 1> guest{u"Renamed file.txt"};
                std::vector<u8> bytes;
                stream_sd_file(*m.sd(), guest, 4, [&](std::span<const u8> chunk) {
                    bytes.insert(bytes.end(), chunk.begin(), chunk.end());
                });
                require(bytes == std::vector<u8>({'E', 'D', 'I', 'T'}), "Qt renamed SD payload");
            });
            edit_tree->clearSelection();
            sd_root->child(0)->setSelected(true);
            run_dialog_action([&] { edit_delete->trigger(); });
            sd_root = root_sd();
            require(sd_root && sd_root->childCount() == 0, "Qt writable SD delete");
            // Put a directory and a file into the card, then use real viewport
            // drag events on the folder and its file. Selection deliberately
            // stays on the SD root, so a selection-based import would fail.
            editable_window.test_session([](Session& session) {
                const std::array<SdEditRequest, 2> entries{
                    {{SdEdit::create_directory, {u"TARGET"}, {}, {}, std::nullopt},
                     {SdEdit::import_file, {u"TARGET", u"EXIST.TXT"}, {}, {9}, std::nullopt}}};
                session.edit_sd(entries);
            });
            edit_refresh->click();
            wait_edit();
            sd_root = root_sd();
            require(sd_root && sd_root->childCount() == 1 &&
                        sd_root->child(0)->text(0) == QStringLiteral("TARGET"),
                    "SD target folder fixture");
            sd_root->setExpanded(true);
            auto* destination = sd_root->child(0);
            destination->setExpanded(false);
            edit_tree->clearSelection();
            sd_root->setSelected(true);
            QApplication::processEvents();
            // Move a real Qt drag event between two targets without dropping.
            // Native hover and status follow the pointer without disturbing
            // the existing selection.
            QMimeData hover_mime;
            hover_mime.setUrls({QUrl::fromLocalFile(input_path)});
            // A narrow dock can scroll its entire page. Bring the tree into
            // view before sending pointer events to its rows.
            if (auto* scroll =
                    edit_dock->findChild<QScrollArea*>(QStringLiteral("storage-dock-scroll")))
                scroll->ensureWidgetVisible(edit_tree, 0, 0);
            edit_tree->scrollToItem(sd_root);
            QApplication::processEvents();
            const auto root_point = edit_tree->visualItemRect(sd_root).center();
            const auto folder_point = edit_tree->visualItemRect(destination).center();
            const auto* drop_status =
                edit_dock->findChild<QLabel*>(QStringLiteral("storage-status"));
            require(drop_status, "Storage drop status label");
            const auto old_status = drop_status->text();
            QDragEnterEvent hover_enter(root_point, Qt::CopyAction, &hover_mime, Qt::LeftButton,
                                        Qt::NoModifier);
            QApplication::sendEvent(edit_tree->viewport(), &hover_enter);
            if (!(hover_enter.isAccepted() && sd_root->isSelected() &&
                  hover_enter.answerRect().size() == QSize(1, 1)))
                std::cerr << "Root drag: accepted=" << hover_enter.isAccepted()
                          << " selected=" << sd_root->isSelected()
                          << " answer=" << hover_enter.answerRect().width() << "x"
                          << hover_enter.answerRect().height() << " point=" << root_point.x() << ","
                          << root_point.y() << " status=" << drop_status->text().toStdString()
                          << " current="
                          << (edit_tree->currentItem()
                                  ? edit_tree->currentItem()->text(0).toStdString()
                                  : "none")
                          << '\n';
            require(hover_enter.isAccepted() && sd_root->isSelected() &&
                        hover_enter.answerRect().size() == QSize(1, 1),
                    "Root drag feedback");
            const auto folder_row = edit_tree->visualItemRect(destination);
            const auto before_hover = edit_tree->viewport()->grab(folder_row).toImage();
            QDragMoveEvent hover_move(folder_point, Qt::CopyAction, &hover_mime, Qt::LeftButton,
                                      Qt::NoModifier);
            QApplication::sendEvent(edit_tree->viewport(), &hover_move);
            require(hover_move.isAccepted() && !destination->isSelected() &&
                        sd_root->isSelected() &&
                        drop_status->text().contains(QStringLiteral("/TARGET")) &&
                        hover_move.answerRect().size() == QSize(1, 1),
                    "Drag motion identifies exact SD folder without changing selection");
            require(edit_tree->viewport()->grab(folder_row).toImage() != before_hover,
                    "Drop target is visibly painted, independent of selection");
            QElapsedTimer expand_time;
            expand_time.start();
            while (!destination->isExpanded() && expand_time.elapsed() < 2500)
                QApplication::processEvents(QEventLoop::AllEvents, 20);
            require(destination->isExpanded(), "Hovering a closed SD folder expands it");
            QDragLeaveEvent hover_leave;
            QApplication::sendEvent(edit_tree->viewport(), &hover_leave);
            require(sd_root->isSelected() && !destination->isSelected() &&
                        drop_status->text() == old_status,
                    "Drag leave restores original selection");
            const auto send_drop = [&](QTreeWidgetItem* row, const QString& source) {
                const auto point = edit_tree->visualItemRect(row).center();
                QMimeData mime;
                mime.setUrls({QUrl::fromLocalFile(source)});
                QDragEnterEvent enter_file(point, Qt::CopyAction, &mime, Qt::LeftButton,
                                           Qt::NoModifier);
                QApplication::sendEvent(edit_tree->viewport(), &enter_file);
                require(enter_file.isAccepted() && enter_file.dropAction() == Qt::CopyAction,
                        "Storage tree accepts a copy onto a concrete row");
                QDropEvent drop_file(QPointF(point), Qt::CopyAction, &mime, Qt::LeftButton,
                                     Qt::NoModifier);
                run_dialog_action(
                    [&] { QApplication::sendEvent(edit_tree->viewport(), &drop_file); });
                require(drop_file.isAccepted() && QFileInfo::exists(source),
                        "SD drag-and-drop retains host file");
            };
            send_drop(destination, input_path);
            const auto second_path = sd_output.filePath(QStringLiteral("SECOND.TXT"));
            write_resource(second_path, QByteArray("NEXT"));
            sd_root = root_sd();
            destination = sd_root->child(0);
            sd_root->setExpanded(true);
            destination->setExpanded(true);
            QApplication::processEvents();
            require(destination->childCount() == 2, "Folder receives dropped file, not root");
            send_drop(destination->child(0), second_path);
            editable_window.test_machine([](Machine& m) {
                const std::array<std::u16string, 2> path{u"TARGET", u"SECOND.TXT"};
                std::vector<u8> bytes;
                stream_sd_file(*m.sd(), path, 4, [&](std::span<const u8> chunk) {
                    bytes.insert(bytes.end(), chunk.begin(), chunk.end());
                });
                require(bytes == std::vector<u8>({'N', 'E', 'X', 'T'}),
                        "Drop onto a file imports into its parent directory");
            });
            // A direct file and an explicit parent directory should visit
            // every child exactly once, including those hidden by filtering.
            edit_tree->clearSelection();
            destination = root_sd()->child(0);
            destination->child(0)->setSelected(true);
            require(edit_import->toolTip() ==
                        ui("Import into %1").arg(ui("SD card") + QStringLiteral("/TARGET")),
                    "Import uses the selected SD file's parent");
            destination->child(1)->setSelected(true);
            auto* batch_export =
                edit_dock->findChild<QPushButton*>(QStringLiteral("storage-export"));
            require(batch_export && batch_export->isEnabled(), "SD file multi-selection exports");
            edit_tree->clearSelection();
            destination->setSelected(true);
            destination->child(0)->setSelected(true);
            destination->child(1)->setHidden(true);
            require(batch_export->isEnabled(), "SD directory exports");
            const QTemporaryDir batch;
            require(batch.isValid(), "SD batch destination");
            QTimer batch_picker;
            bool batch_picked = false;
            dialog_deadline.restart();
            QObject::connect(&batch_picker, &QTimer::timeout, &events, [&] {
                if (auto* picker = qobject_cast<QFileDialog*>(QApplication::activeModalWidget())) {
                    if (dialog_deadline.elapsed() > 5000) {
                        batch_picked = false;
                        picker->reject();
                        return;
                    }
                    // Select the directory itself. selectFile() can leave the
                    // parent selected until the directory model has loaded.
                    picker->setDirectory(batch.path());
                    if (auto* field = picker->findChild<QLineEdit*>(QStringLiteral("fileNameEdit")))
                        field->setText(batch.path());
                    const auto paths = picker->selectedFiles();
                    batch_picked = paths.size() == 1 && QDir(paths.front()) == QDir(batch.path());
                    if (batch_picked)
                        static_cast<QDialog*>(picker)->accept();
                }
            });
            batch_picker.start(15);
            batch_export->click();
            batch_picker.stop();
            require(batch_picked, "Select the SD export destination");
            wait_edit();
            const auto exports = QDir(batch.path()).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
            if (exports.size() != 1) {
                self_test_report(drop_status->text().toUtf8());
                std::cerr << "SD export into " << batch.path().toStdString() << ": "
                          << drop_status->text().toStdString() << '\n';
            }
            require(exports.size() == 1, "One batch directory");
            const QDir exported_sd(batch.filePath(exports.front() + QStringLiteral("/TARGET")));
            QFile first_export(exported_sd.filePath(QStringLiteral("EDIT.TXT")));
            QFile next_export(exported_sd.filePath(QStringLiteral("SECOND.TXT")));
            require(first_export.open(QIODevice::ReadOnly) && first_export.readAll() == "EDIT" &&
                        next_export.open(QIODevice::ReadOnly) && next_export.readAll() == "NEXT" &&
                        exported_sd.entryList(QDir::Files).size() == 3,
                    "SD directory export preserves contents and paths");
            destination->child(1)->setHidden(false);
            auto* copy_sd = edit_dock->findChild<QAction*>(QStringLiteral("storage-copy"));
            auto* paste_sd = edit_dock->findChild<QAction*>(QStringLiteral("storage-paste"));
            edit_tree->clearSelection();
            sd_root = root_sd();
            destination = sd_root->child(0);
            destination->setSelected(true);
            destination->child(0)->setSelected(true);
            require(copy_sd && copy_sd->isEnabled(), "A folder and child can be copied together");
            copy_sd->trigger();
            edit_tree->clearSelection();
            destination->setSelected(true);
            require(paste_sd && paste_sd->isEnabled(), "Folder copy is pasteable");
            run_dialog_action([&] { paste_sd->trigger(); });
            sd_root = root_sd();
            require(sd_root->childCount() == 2 && sd_root->child(0)->childCount() == 3 &&
                        sd_root->child(1)->childCount() == 3,
                    "Create copies makes a sibling and visits each descendant once");
            editable_window.test_session([](Session& session) {
                const std::array<SdEditRequest, 8> removals{
                    {{SdEdit::remove, {u"TARGET (2)", u"EXIST.TXT"}, {}, {}, 1},
                     {SdEdit::remove, {u"TARGET (2)", u"EDIT.TXT"}, {}, {}, 4},
                     {SdEdit::remove, {u"TARGET (2)", u"SECOND.TXT"}, {}, {}, 4},
                     {SdEdit::remove, {u"TARGET (2)"}, {}, {}, std::nullopt},
                     {SdEdit::remove, {u"TARGET", u"EXIST.TXT"}, {}, {}, 1},
                     {SdEdit::remove, {u"TARGET", u"EDIT.TXT"}, {}, {}, 4},
                     {SdEdit::remove, {u"TARGET", u"SECOND.TXT"}, {}, {}, 4},
                     {SdEdit::remove, {u"TARGET"}, {}, {}, std::nullopt}}};
                session.edit_sd(removals);
            });
            edit_refresh->click();
            wait_edit();
            require(root_sd()->childCount() == 0, "Targeted drop fixture cleanup");
            auto* auto_refresh =
                edit_dock->findChild<QCheckBox*>(QStringLiteral("storage-auto-refresh"));
            require(auto_refresh && auto_refresh->isChecked(), "Event-driven refresh defaults on");
            auto_refresh->setChecked(false);
            const auto* stale =
                edit_dock->findChild<QWidget*>(QStringLiteral("storage-stale-banner"));
            editable_window.test_session([](Session& session) {
                const std::array<SdEditRequest, 1> files{
                    {{SdEdit::import_file, {u"EVENT.TXT"}, {}, {1, 2, 3}, std::nullopt}}};
                session.edit_sd(files);
            });
            QEventLoop update_loop;
            QTimer::singleShot(150, &update_loop, &QEventLoop::quit);
            update_loop.exec();
            require(root_sd()->childCount() == 0 && edit_refresh->isEnabled() && stale &&
                        !stale->isHidden() &&
                        edit_refresh->toolTip() ==
                            ui("Storage has changed. Refresh to see the latest files."),
                    "Disabled auto refresh warns without reading a changed medium");
            edit_refresh->click();
            wait_edit();
            require(root_sd()->childCount() == 1 && edit_refresh->toolTip() == ui("Refresh") &&
                        stale->isHidden(),
                    "Manual refresh clears the stale catalog indicator");
            editable_window.test_session([](Session& session) {
                const std::array<SdEditRequest, 1> files{
                    {{SdEdit::rename, {u"EVENT.TXT"}, u"UPDATED.TXT", {}, 3}}};
                session.edit_sd(files);
            });
            auto_refresh->setChecked(true);
            QTimer update_probe;
            QObject::connect(&update_probe, &QTimer::timeout, &update_loop, [&] {
                if (edit_refresh->isEnabled() && root_sd()->childCount() == 1 &&
                    root_sd()->child(0)->text(0) == QStringLiteral("UPDATED.TXT"))
                    update_loop.quit();
            });
            update_probe.start(20);
            QTimer::singleShot(6000, &update_loop, &QEventLoop::quit);
            update_loop.exec();
            require(root_sd()->childCount() == 1 && edit_refresh->toolTip() == ui("Refresh") &&
                        root_sd()->child(0)->text(0) == QStringLiteral("UPDATED.TXT"),
                    "Re-enabling auto refresh consumes a pending media change");

            QApplication::setAttribute(Qt::AA_DontUseNativeDialogs, native);
            editable_window.close();
        }
        tree->clearSelection();
        // Exercise local filtering with fixture items, not a forged guest catalog.
        auto* root = new QTreeWidgetItem(tree, {QStringLiteral("Storage")});
        auto* folder = new QTreeWidgetItem(root, {QStringLiteral("DATA")});
        folder->setData(0, Qt::UserRole + 1, QStringLiteral("/DATA"));
        auto* one = new QTreeWidgetItem(folder, {QStringLiteral("ONE.G1L")});
        one->setData(0, Qt::UserRole + 1, QStringLiteral("/DATA/ONE.G1L"));
        auto* two = new QTreeWidgetItem(root, {QStringLiteral("TWO.G1A")});
        two->setData(0, Qt::UserRole + 1, QStringLiteral("/TWO.G1A"));
        filter->setText(QStringLiteral("one.g1l"));
        require(!root->isHidden() && !folder->isHidden() && !one->isHidden() && two->isHidden() &&
                    folder->isExpanded(),
                "Case-insensitive storage filtering reveals matching file and parent");
        filter->setText(QStringLiteral("data"));
        require(!one->isHidden() && two->isHidden(), "Filter by directory path");
        filter->clear();
        require(!one->isHidden() && !two->isHidden(), "Clearing filter restores all rows");
        one->setData(0, Qt::UserRole, qulonglong(0));
        two->setData(0, Qt::UserRole, qulonglong(1));
        folder->setSelected(true);
        one->setSelected(true);
        two->setSelected(true);
        require(selected_storage_rows(*tree, 2) == std::vector<std::size_t>{0, 1},
                "Folder and direct selection do not duplicate file rows");
        filter->setText(QStringLiteral("data"));
        require(selected_storage_rows(*tree, 2) == std::vector<std::size_t>{0},
                "Hidden selection is excluded from export");
        tree->clearSelection();
        root->setSelected(true);
        require(selected_storage_rows(*tree, 2) == std::vector<std::size_t>{0, 1},
                "An explicit root selection includes hidden descendants");
        filter->clear();
        tree->clear();
        const std::array<UsbEntry, 1> implicit{{{"DATA", "ONE.G1L", 777}}};
        render_storage_tree(*tree, implicit);
        tree->topLevelItem(0)->child(0)->setSelected(true);
        require(storage_import_directory(*tree, implicit) == std::string("DATA"),
                "A legacy directory with no empty marker is a valid drop target");
        // The GII fixture intentionally has no writable flash catalogue. The
        // tree must still track a drag across an unavailable branch and into
        // main memory, without changing the existing selection.
        auto* gii_main = new QTreeWidgetItem(tree, {ui("Main memory")});
        gii_main->setData(0, Qt::UserRole + 1, QStringLiteral("@ram"));
        new QTreeWidgetItem(gii_main, {QStringLiteral("PROGRAM")});
        auto* branch = tree->topLevelItem(0)->child(0);
        tree->scrollToItem(gii_main);
        app.processEvents();
        const auto drag_point = tree->visualItemRect(branch).center();
        const auto target = tree->visualItemRect(gii_main);
        const auto initial_row = tree->viewport()->grab(target).toImage();
        QMimeData gii_file;
        gii_file.setUrls({QUrl::fromLocalFile(QCoreApplication::applicationFilePath())});
        QDragEnterEvent enter_branch(drag_point, Qt::CopyAction, &gii_file, Qt::LeftButton,
                                     Qt::NoModifier);
        QApplication::sendEvent(tree->viewport(), &enter_branch);
        QDragMoveEvent into_main(target.center(), Qt::CopyAction, &gii_file, Qt::LeftButton,
                                 Qt::NoModifier);
        QApplication::sendEvent(tree->viewport(), &into_main);
        require(enter_branch.isAccepted() && into_main.isAccepted() && branch->isSelected() &&
                    !gii_main->isSelected() &&
                    tree->viewport()->grab(target).toImage() != initial_row,
                "GII main memory native drag highlight after an unavailable branch");
        QTimer::singleShot(950, &events, &QEventLoop::quit);
        events.exec();
        require(gii_main->isExpanded() && branch->isSelected(), "GII main memory drag expansion");
        QDragLeaveEvent leave_gii;
        QApplication::sendEvent(tree->viewport(), &leave_gii);
        tree->clear();
        const std::array<UsbEntry, 3> entries{
            {{"EMPTY", "", 0}, {"DATA", "", 0}, {"DATA", "ONE.G1L", 777}}};
        render_storage_tree(*tree, entries);
        root = tree->topLevelItem(0);
        require(root && root->childCount() == 2, "Directory markers render as folders");
        auto* empty = root->child(0);
        auto* data_folder = root->child(1);
        require(empty->text(0) == QStringLiteral("EMPTY") && empty->childCount() == 0 &&
                    data_folder->childCount() == 1,
                "Empty folder retained; no blank file rows");
        empty->setSelected(true);
        require(storage_import_directory(*tree, entries) == std::string("EMPTY"),
                "Empty directory is a valid import destination");
        const auto empty_rename = storage_rename_selection(*tree, entries);
        require(empty_rename && empty_rename->edit == StorageEdit::rename_directory &&
                    empty_rename->paths == std::vector<std::string>{"EMPTY"},
                "Empty directory can be renamed");
        const auto directory_edit = storage_delete_selection(*tree, entries);
        require(directory_edit && directory_edit->edit == StorageEdit::delete_empty_directory &&
                    directory_edit->paths == std::vector<std::string>{"EMPTY"},
                "Only an empty folder is a directory delete target");
        tree->clearSelection();
        data_folder->setSelected(true);
        require(!storage_delete_selection(*tree, entries), "Recursive deletion is disabled");
        const auto folder_rename = storage_rename_selection(*tree, entries);
        require(folder_rename && folder_rename->edit == StorageEdit::rename_directory &&
                    folder_rename->paths == std::vector<std::string>{"DATA"},
                "Nonempty directory is a single rename target");
        empty->setSelected(true);
        require(!storage_rename_selection(*tree, entries) &&
                    !storage_import_directory(*tree, entries),
                "Ambiguous destination and rename are refused");
        tree->clearSelection();
        auto* file = data_folder->child(0);
        file->setSelected(true);
        require(storage_import_directory(*tree, entries) == std::string("DATA"),
                "Selected file imports to parent directory");
        const auto file_rename = storage_rename_selection(*tree, entries);
        require(file_rename && file_rename->edit == StorageEdit::rename_file &&
                    file_rename->paths == std::vector<std::string>{"DATA/ONE.G1L"},
                "Rename identifies exactly the selected file");
        const auto file_edit = storage_delete_selection(*tree, entries);
        require(file_edit && file_edit->edit == StorageEdit::delete_files &&
                    file_edit->paths == std::vector<std::string>{"DATA/ONE.G1L"},
                "Delete uses explicitly selected files only");
        filter->setText(QStringLiteral("empty"));
        require(file->isSelected() && file->isHidden() && tree->selectedItems().isEmpty(),
                "Qt hides selected items without clearing the selection");
        require(!storage_delete_selection(*tree, entries) &&
                    !storage_rename_selection(*tree, entries) &&
                    !storage_import_directory(*tree, entries),
                "Hidden files cannot be deleted, renamed or selected as import targets");
        empty->setSelected(true);
        require(!storage_delete_selection(*tree, entries) &&
                    !storage_rename_selection(*tree, entries) &&
                    !storage_import_directory(*tree, entries),
                "Mixed hidden and visible selections refuse storage writes");
        tree->clearSelection();
        empty->setSelected(true);
        require(storage_import_directory(*tree, entries) == std::string("EMPTY"),
                "Explicit visible selection restores directory import");
        tree->clearSelection();
        require(storage_import_directory(*tree, entries) == std::string{},
                "Only a genuinely empty selection chooses the root");
        filter->clear();
        tree->clear();
        dock->hide();
        require(catalog_refused && window.observation().cpu.cycles == stopped,
                "Asynchronous storage refusal and session preservation");
        const auto before_ui = window.test_machine([](Machine& m) { return m.status_json(); });
        const auto raw_ui = window.observation().lcd;
        for (const auto& language : ui_languages) {
            const auto code = QString::fromLatin1(language.code);
            require(set_ui_language(code, false), "Live language selection");
            app.processEvents();
            const auto* menu = window.findChild<QMenu*>(QStringLiteral("view-menu"));
            require(menu && menu->title() == ui("&View"), "Live menu translation");
            for (const auto generation : skin_generations) {
                auto* group = window.findChild<QMenu*>(QStringLiteral("skin-generation-") +
                                                       QString::number(int(generation)));
                require(group && group->title() == skin_generation_label(generation),
                        "Live skin series translation");
            }
            const auto* memory_button =
                window.findChild<QPushButton*>(QStringLiteral("memory-read"));
            require(memory_button && memory_button->text() == ui("Read"), "Live dock translation");
        }
        require(set_ui_language(QStringLiteral("en"), false), "Restore English");
        app.processEvents();
        self_test_report("Independent LCD and keypad layout tests");
        window.set_split_display(true);
        app.processEvents();
        auto* lcd = window.findChild<QDockWidget*>(QStringLiteral("lcd-dock"));
        auto* keypad = window.findChild<QDockWidget*>(QStringLiteral("keypad-dock"));
        require(lcd && lcd->isVisible() && keypad && keypad->isVisible() &&
                    keypad->findChild<QPushButton*>(QStringLiteral("key-EXE")),
                "Independent LCD and keypad docks");
        require(window.dockWidgetArea(lcd) == Qt::LeftDockWidgetArea &&
                    window.dockWidgetArea(keypad) == Qt::LeftDockWidgetArea &&
                    lcd->geometry().bottom() < keypad->geometry().top() &&
                    lcd->geometry().left() == keypad->geometry().left() &&
                    lcd->geometry().width() == keypad->geometry().width(),
                "Default split workspace stacks LCD above keypad in one column");
        auto* keypad_scroll = keypad->findChild<QScrollArea*>(QStringLiteral("calculator-scroll"));
        require(keypad_scroll && keypad->height() > lcd->height(),
                "Default split reserves more space for the keypad");
        for (const auto* key : {"F1", "F6", "0", "EXE"}) {
            auto* keypad_button =
                keypad->findChild<QPushButton*>(QStringLiteral("key-") + QString::fromLatin1(key));
            require(keypad_button && keypad_button->isVisible() &&
                        keypad_scroll->viewport()->rect().contains(
                            QRect(keypad_button->mapTo(keypad_scroll->viewport(), QPoint(0, 0)),
                                  keypad_button->size())),
                    "Default split workspace shows the full keypad");
        }
        const auto split_capture = qEnvironmentVariable("EMU98_QT_TEST_SPLIT_CAPTURE");
        if (!split_capture.isEmpty())
            require(window.grab().save(split_capture), "Capture default separated workspace");
        keypad->setFloating(true);
        app.processEvents();
        require(keypad->isFloating() && keypad->isVisible(), "Keypad can float independently");
        keypad->setFloating(false);
        window.addDockWidget(Qt::RightDockWidgetArea, keypad);
        app.processEvents();
        require(window.dockWidgetArea(keypad) == Qt::RightDockWidgetArea,
                "Keypad can be rearranged");
        lcd->setFloating(true);
        app.processEvents();
        require(lcd->isFloating() && lcd->isVisible(), "LCD can float independently");
        lcd->setFloating(false);
        window.addDockWidget(Qt::LeftDockWidgetArea, lcd);
        app.processEvents();
        require(window.dockWidgetArea(lcd) == Qt::LeftDockWidgetArea && lcd->isVisible(),
                "LCD can be rearranged");
        const auto* exe = window.findChild<QPushButton*>(QStringLiteral("key-EXE"));
        require(exe && exe->isVisible(), "Separate keypad stays interactive");
        lcd->close();
        app.processEvents();
        require(
            lcd->isHidden() && keypad->isHidden() &&
                !keypad->findChild<QPushButton*>(QStringLiteral("key-EXE")) &&
                window.findChild<QScrollArea*>(QStringLiteral("calculator-scroll"))->isVisible() &&
                window.observation().lcd == raw_ui &&
                window.test_machine([](Machine& m) { return m.status_json(); }) == before_ui,
            "UI language and layout preserve guest state");
        // A new split after arbitrary docking must reestablish one vertical column.
        window.set_split_display(true);
        app.processEvents();
        require(window.dockWidgetArea(lcd) == Qt::LeftDockWidgetArea &&
                    window.dockWidgetArea(keypad) == Qt::LeftDockWidgetArea &&
                    lcd->geometry().bottom() < keypad->geometry().top() &&
                    lcd->geometry().left() == keypad->geometry().left(),
                "Re-entering split restores the vertical column");
        auto* lcd_rotation = window.findChild<QMenu*>(QStringLiteral("lcd-rotation-menu"));
        auto* keypad_rotation = window.findChild<QMenu*>(QStringLiteral("keypad-rotation-menu"));
        require(lcd_rotation && keypad_rotation && lcd_rotation->isEnabled() &&
                    keypad_rotation->isEnabled(),
                "Independent rotation menus are enabled only when separated");
        for (int angle : {90, 180, 270, 0}) {
            window.set_rotation(1, angle);
            window.set_rotation(2, angle);
            app.processEvents();
            require(window.observation().lcd == raw_ui &&
                        keypad->findChild<QPushButton*>(QStringLiteral("key-EXE"))->isVisible(),
                    "Rotated independent LCD and keypad preserve guest pixels and input controls");
        }
        window.set_split_display(false);
        require(!lcd_rotation->isEnabled() && !keypad_rotation->isEnabled(),
                "Joined calculator disables individual rotation menus");
        for (int angle : {90, 180, 270, 0}) {
            window.set_rotation(0, angle);
            app.processEvents();
            require(window.observation().lcd == raw_ui,
                    "Whole calculator rotation preserves guest pixels");
        }
        const auto surveying = default_host_bindings(true);
        require(valid_host_bindings(surveying) && surveying.size() == 41 &&
                    surveying.contains("SIDE_EXE") && surveying.contains("ANS") &&
                    !surveying.contains("VARS"),
                "FD10 hardware key set");
        QKeyEvent side_down(QEvent::KeyPress, Qt::Key_PageDown, Qt::NoModifier);
        require(host_key(surveying, side_down) == "SIDE_DOWN", "FD10 distinct side key");
        auto* shortcut_menu = window.findChild<QMenu*>("hotkey-menu");
        require(shortcut_menu && resource_files("hotkey", true).size() == 3,
                "Shortcut profiles belong to View");
        const auto old_skin = window.current_skin_path();
        for (const auto& [id, path] :
             std::array{std::pair{"fx-9860", default_skin_path},
                        std::pair{"fx-9860-slim", "builtin:variant/9860-slim"},
                        std::pair{"fx-fd10", "builtin:variant/fd10-pro"}}) {
            const bool fd = QString::fromLatin1(id) == "fx-fd10";
            window.select_skin(QString::fromLatin1(path));
            shortcut_menu->aboutToShow();
            require(!shortcut_menu->actions().empty() &&
                        shortcut_menu->actions().first()->isChecked() &&
                        shortcut_menu->actions().first()->data().toString() ==
                            QStringLiteral("data:built-in/hotkey/%1.e98hotkey").arg(id),
                    "Shortcut menu filtered by physical layout");
            bool good = false;
            QTimer::singleShot(0, &window, [&] {
                if (auto* manager = qobject_cast<QDialog*>(QApplication::activeModalWidget())) {
                    auto* table = manager->findChild<QTableWidget*>("bindings-table");
                    auto* groups = manager->findChild<QTreeWidget*>("hotkey-manager-list");
                    good =
                        groups && groups->topLevelItemCount() == 3 && groups->currentItem() &&
                        groups->currentItem()->parent() &&
                        manager->objectName() == "hotkey-manager" && table &&
                        table->rowCount() ==
                            int(default_host_bindings(fd, QString::fromLatin1(id) == "fx-9860-slim")
                                    .size());
                    manager->reject();
                }
            });
            shortcut_menu->actions().last()->trigger();
            require(good, "Shortcut library lists just the current layout's keys");
        }
        window.select_skin(old_skin);
        auto bindings = default_host_bindings();
        require(valid_host_bindings(bindings), "Valid default host mappings");
        bindings["EXE"] = {QStringLiteral("A")};
        auto conflict = bindings;
        conflict["EXIT"] = {QStringLiteral("A")};
        require(!valid_host_bindings(conflict), "Reject duplicate host mappings");
        QKeyEvent mapped(QEvent::KeyPress, Qt::Key_A, Qt::NoModifier, QStringLiteral("a"));
        require(host_key(bindings, mapped) == "EXE", "Remapped key resolution");
        window.set_host_bindings(bindings);
        QApplication::sendEvent(&window, &mapped);
        window.test_machine([](Machine& m) {
            require(m.read(0xa44b0000, 2) == (1u << 10), "Remapped key reaches guest matrix");
        });
        QKeyEvent mapped_up(QEvent::KeyRelease, Qt::Key_A, Qt::NoModifier, QStringLiteral("a"));
        QApplication::sendEvent(&window, &mapped_up);
        window.set_host_bindings(default_host_bindings());
        // Simulate a child viewport owning focus, where Qt normally consumes arrows.
        auto* scroll = window.findChild<QScrollArea*>(QStringLiteral("calculator-scroll"));
        require(scroll, "Calculator viewport");
        for (const auto& [qt_key, guest] :
             std::array<std::pair<int, std::string_view>, 4>{{{Qt::Key_Up, "UP"},
                                                              {Qt::Key_Down, "DOWN"},
                                                              {Qt::Key_Left, "LEFT"},
                                                              {Qt::Key_Right, "RIGHT"}}}) {
            window.test_machine([](Machine& m) { m.key("", "release-all"); });
            QKeyEvent shortcut_override(QEvent::ShortcutOverride, qt_key, Qt::NoModifier);
            QApplication::sendEvent(scroll->viewport(), &shortcut_override);
            require(shortcut_override.isAccepted(), "Mapped arrow reserves shortcut");
            QKeyEvent key_down(QEvent::KeyPress, qt_key, Qt::NoModifier);
            QApplication::sendEvent(scroll->viewport(), &key_down);
            auto arrow_bindings = key_bindings(gii_sh4a.id);
            const auto it = std::ranges::find(arrow_bindings, guest, &KeyBinding::name);
            require(it != arrow_bindings.end(), "Arrow binding exists");
            const auto code = it->code;
            window.test_machine([&](Machine& m) {
                const unsigned col = code >> 4;
                const unsigned bit = 7u - (code & 15u) + (col % 2u) * 8u;
                require(m.read(0xa44b0000 + (col / 2u) * 2u, 2) == (1u << bit),
                        "Arrow on viewport reaches guest matrix");
            });
            QKeyEvent key_up(QEvent::KeyRelease, qt_key, Qt::NoModifier);
            QApplication::sendEvent(scroll->viewport(), &key_up);
            window.advance(3'000'000);
        }
        window.test_machine([](Machine& m) { m.key("", "release-all"); });
        // Exercise the real preferences dialog and each page without mutating user settings.
        auto* pref = window.findChild<QAction*>(QStringLiteral("preferences-action"));
        require(pref && !pref->icon().isNull(), "Preferences toolbar action");
        const auto capture_directory = qEnvironmentVariable("EMU98_QT_TEST_PREFERENCES_DIRECTORY");
        const auto pref_language = active_language();
        if (!capture_directory.isEmpty())
            require(set_ui_language("zh_CN", false), "Capture localized preferences");
        std::exception_ptr pref_error;
        bool inspected = false;
        QString staged_keys;
        const auto stage_shortcuts = [&](QDialog* dialog, QComboBox* shortcuts, QPushButton* manage,
                                         bool capture) {
            const int before = shortcuts->count();
            bool opened = false;
            QTimer::singleShot(0, dialog, [&] {
                auto* manager = qobject_cast<QDialog*>(QApplication::activeModalWidget());
                if (!manager || manager == dialog)
                    return;
                auto* create = manager->findChild<QPushButton*>("hotkey-manager-new");
                auto* buttons = manager->findChild<QDialogButtonBox*>();
                if (create && buttons && manager->objectName() == "hotkey-manager" &&
                    manager->findChild<QTableWidget*>("bindings-table")) {
                    opened = !capture || capture_directory.isEmpty() ||
                             manager->grab().save(QDir(capture_directory).filePath("hotkeys.png"));
                    QTimer::singleShot(0, manager, [] {
                        if (auto* input =
                                qobject_cast<QInputDialog*>(QApplication::activeModalWidget())) {
                            input->setTextValue("Staged keys");
                            input->accept();
                        }
                    });
                    create->click();
                    buttons->button(QDialogButtonBox::Ok)->click();
                } else {
                    manager->reject();
                }
            });
            manage->click();
            return opened && shortcuts->count() == before + 1 &&
                   shortcuts->currentText() == "Staged keys";
        };
        QTimer::singleShot(0, &window, [&] {
            auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
            try {
                require(dialog && dialog->objectName() == QStringLiteral("preferences-dialog"),
                        "Unified preferences dialog");
                auto* nav = dialog->findChild<QListWidget*>("preferences-navigation");
                require(nav && nav->count() == 4 &&
                            !dialog->windowTitle().endsWith(QChar(0x2026)) &&
                            !dialog->windowTitle().endsWith(QStringLiteral("...")) &&
                            !dialog->findChild<QTableWidget*>("bindings-table"),
                        "All preferences pages");
                const auto available = dialog->screen()->availableGeometry().size() - QSize(40, 64);
                const auto minimum = QSize(740, 480).boundedTo(available);
                require(dialog->minimumWidth() >= minimum.width() &&
                            dialog->minimumHeight() >= minimum.height(),
                        "Preferences minimum fits the desktop");
                for (const char* button_id :
                     {"preferences-manage-layouts", "preferences-manage-skins",
                      "preferences-manage-lcd", "preferences-manage-hotkeys",
                      "manage-editor-casio-basic", "manage-editor-lua",
                      "manage-editor-casio-python"}) {
                    auto* manager_button = dialog->findChild<QPushButton*>(button_id);
                    require(manager_button && manager_button->text().isEmpty() &&
                                !manager_button->icon().isNull() &&
                                !manager_button->toolTip().isEmpty() &&
                                !manager_button->accessibleName().isEmpty(),
                            "Icon-only manager button with accessible name");
                }
                int keyboard_rows = 0;
                for (const auto* box : dialog->findChildren<QComboBox*>()) {
                    const auto id = box->property("keyboardLayout").toString();
                    if (!id.isEmpty()) {
                        require(box->count() && !box->accessibleName().isEmpty(),
                                "Named keyboard layout and its shortcut sets");
                        ++keyboard_rows;
                    }
                }
                require(keyboard_rows == 3,
                        "Independent shortcut settings for all keyboard layouts");
                auto* scheme = dialog->findChild<QComboBox*>("preferences-lcd-colors");
                auto* skin = dialog->findChild<QComboBox*>("preferences-skin");
                require(scheme && !scheme->itemIcon(scheme->currentIndex()).isNull() && skin &&
                            !skin->itemIcon(skin->currentIndex()).isNull() &&
                            !skin->currentData(Qt::UserRole + 1).toString().isEmpty(),
                        "LCD swatches and illustrated skin series");
                auto* kind = dialog->findChild<QComboBox*>("battery-type");
                auto* speed = dialog->findChild<QComboBox*>("preferences-speed");
                require(nav->item(1)->text() == ui("Emulation") &&
                            nav->item(2)->text() == ui("View") &&
                            dialog->findChild<QWidget*>("scaling-section") &&
                            dialog->findChild<QComboBox*>("preferences-layout") && kind && speed &&
                            dialog->findChild<QCheckBox*>("preferences-auto-refresh") &&
                            dialog->findChild<QCheckBox*>("disable-script-keys") &&
                            dialog->findChild<QLineEdit*>("editor-external-executable") &&
                            dialog->findChild<QLineEdit*>("editor-external-arguments") &&
                            dialog->findChild<QComboBox*>("preferences-lcd-colors") &&
                            dialog->findChild<QComboBox*>("preferences-skin"),
                        "Menu and toolbar choices in preferences");
                auto* auto_save = dialog->findChild<QCheckBox*>("preferences-autosave");
                auto* minutes = dialog->findChild<QSpinBox*>("preferences-autosave-minutes");
                auto* keep = dialog->findChild<QSpinBox*>("preferences-autosave-keep");
                require(auto_save && minutes && keep && !auto_save->isChecked() &&
                            !minutes->isEnabled() && !keep->isEnabled(),
                        "Autosave is opt-in");
                auto_save->click();
                require(minutes->isEnabled() && keep->isEnabled() &&
                            dialog->findChild<QCheckBox*>("preferences-portable") &&
                            dialog->findChild<QSpinBox*>("preferences-gif-skip") &&
                            dialog->findChild<QComboBox*>("preferences-theme") &&
                            dialog->findChild<QCheckBox*>("preferences-pause-inactive") &&
                            dialog->findChild<QPushButton*>("preferences-script-limits"),
                        "Autosave, portable settings, GIF, theme, pause and Lua controls");
                auto_save->click();
                auto* fps = dialog->findChild<QComboBox*>("preferences-gif-fps");
                auto* scale = dialog->findChild<QSpinBox*>("preferences-gif-scale");
                auto* shortcuts = dialog->findChild<QComboBox*>("preferences-hotkeys");
                auto* manage = dialog->findChild<QPushButton*>("preferences-manage-hotkeys");
                require(nav->item(3)->text() == ui("Editor") && fps && scale && shortcuts &&
                            manage && manage->isEnabled(),
                        "Recording and shortcut pages");
                for (int i = 0; i < nav->count(); ++i) {
                    nav->setCurrentRow(i);
                    QApplication::processEvents();
                    require(nav->currentRow() == i, "Preference navigation");
                    require(!nav->item(i)->icon().isNull(), "Preferences sidebar icons");
                    require(fps->isVisible() == (i == 0) && scale->isVisible() == (i == 0),
                            "GIF output settings under General");
                    require(shortcuts->isVisible() == (i == 2) && manage->isVisible() == (i == 2),
                            "Shortcut selector and manager are together in View");
                    auto* order = dialog->findChild<QListWidget*>("status-order");
                    require(order && order->isVisible() == (i == 2), "Status order in View");
                    require(kind->isVisible() == (i == 1) && speed->isVisible() == (i == 1),
                            "Power and speed under Emulation");
                    if (i == 2) {
                        require(shortcuts->height() == manage->height(),
                                "Shortcut manager matches the choice height");
                        auto* split = dialog->findChild<QCheckBox*>("preferences-split");
                        auto* lcd_angle = dialog->findChild<QComboBox*>("preferences-rotation-1");
                        auto* key_angle = dialog->findChild<QComboBox*>("preferences-rotation-2");
                        require(split && lcd_angle && key_angle, "Separate rotation controls");
                        const auto previous = split->isChecked();
                        split->setChecked(true);
                        QApplication::processEvents();
                        require(lcd_angle->isVisible() && key_angle->isVisible() &&
                                    lcd_angle->y() == key_angle->y(),
                                "LCD and keypad rotations share one row");
                        split->setChecked(previous);
                        QApplication::processEvents();
                    }
                    auto* filter_picker = dialog->findChild<QComboBox*>("pixel-scaling");
                    require(filter_picker && filter_picker->count() == 7, "Scaling algorithm list");
                    for (int column = 0; column < 3; ++column) {
                        auto* screen_sample = dialog->findChild<QWidget*>(
                            QStringLiteral("scaling-lcd-%1").arg(column));
                        auto* glyph_sample = dialog->findChild<QWidget*>(
                            QStringLiteral("scaling-glyphs-%1").arg(column));
                        require(screen_sample && glyph_sample &&
                                    screen_sample->isVisible() == (i == 2) &&
                                    glyph_sample->isVisible() == (i == 2) &&
                                    screen_sample->size() ==
                                        QSize(128, 64) * (1.0 + column * 0.5) &&
                                    glyph_sample->size() == QSize(60, 8) * (1.0 + column * 0.5),
                                "Matching LCD and glyph magnifications under View");
                    }
                    if (i == 2 && available.width() >= 900 && available.height() >= 600) {
                        auto* section = dialog->findChild<QWidget*>("scaling-section");
                        auto* viewport = section->parentWidget()->parentWidget();
                        require(viewport->rect().contains(
                                    QRect(section->mapTo(viewport, QPoint()), section->size())),
                                "Scaling section fits the initial Preferences size");
                    }
                    if (i == 2) {
                        require(skin->width() == scheme->width() &&
                                    !window.findChild<QLabel*>("status-cycles") &&
                                    window.findChild<QLabel*>("status-serial") &&
                                    order->count() >= 13,
                                "Aligned calculator choices and expanded status fields");
                        auto* skin_button =
                            dialog->findChild<QPushButton*>("preferences-manage-skins");
                        auto* lcd_button =
                            dialog->findChild<QPushButton*>("preferences-manage-lcd");
                        require(skin_button->size() == lcd_button->size() &&
                                    scheme->height() == lcd_button->height() &&
                                    skin_button->x() == lcd_button->x() &&
                                    qAbs(skin_button->geometry().center().y() -
                                         skin->geometry().center().y()) <= 1,
                                "Aligned manager icons at both row heights");
                        auto* glyphs = dialog->findChild<QWidget*>("scaling-glyphs-1");
                        const auto saved = pixels::filter();
                        filter_picker->setCurrentIndex(int(pixels::Filter::nearest));
                        const auto raw = glyphs->grab().toImage();
                        filter_picker->setCurrentIndex(int(pixels::Filter::scale2x));
                        require(raw != glyphs->grab().toImage() && pixels::filter() == saved,
                                "Staged glyph filter preview");
                        filter_picker->setCurrentIndex(int(saved));
                    }
                    if (i == 3) {
                        auto* path = dialog->findChild<QLineEdit*>("editor-external-executable");
                        auto* browse = dialog->findChild<QPushButton*>("editor-external-browse");
                        auto* row = dialog->findChild<QDialogButtonBox*>();
                        const auto saved = path->text();
                        path->setText(QStringLiteral("nonexistent-emu98-editor-command"));
                        require(path->isVisible() && browse && browse->height() == path->height() &&
                                    row && !row->button(QDialogButtonBox::Ok)->isEnabled(),
                                "Unavailable external editor cannot be applied");
                        path->setText(QCoreApplication::applicationFilePath());
                        require(row->button(QDialogButtonBox::Ok)->isEnabled(),
                                "Executable editor command is accepted");
                        path->setText(saved);
                    }
                    if (order->isVisible() && order->count()) {
                        auto* item = order->item(0);
                        auto* field =
                            window.findChild<QLabel*>(item->data(Qt::UserRole).toString());
                        const auto state = item->checkState();
                        const bool visible = field && !field->isHidden();
                        item->setCheckState(state == Qt::Checked ? Qt::Unchecked : Qt::Checked);
                        require(field && !field->isHidden() == visible,
                                "Status edits are staged until confirmation");
                        item->setCheckState(state);
                    }
                    if (!capture_directory.isEmpty())
                        require(
                            dialog->grab().save(
                                QDir(capture_directory).filePath(QStringLiteral("%1.png").arg(i))),
                            "Capture preferences page");
                    if (i == 2) {
                        require(stage_shortcuts(dialog, shortcuts, manage, true),
                                "Shortcut manager refreshes the selected set in Preferences");
                        staged_keys = resource_path(shortcuts->currentData().toString());
                    }
                    if (i == 1) {
                        auto* curve = dialog->findChild<QWidget*>("battery-curve");
                        const int original = kind->currentIndex();
                        kind->setCurrentIndex(Battery::nimh);
                        QApplication::processEvents();
                        require(curve && curve->isVisible(), "Battery curve in Emulation");
                        if (!capture_directory.isEmpty())
                            require(dialog->grab().save(
                                        QDir(capture_directory).filePath("battery.png")),
                                    "Capture battery preview");
                        kind->setCurrentIndex(original);
                    }
                }
                const auto initial_skin = window.current_skin_path();
                const auto open_manager = [&](const QString& button_id, const QString& expected) {
                    bool opened = false;
                    QTimer::singleShot(0, dialog, [&] {
                        auto* manager = qobject_cast<QDialog*>(QApplication::activeModalWidget());
                        if (manager && manager != dialog) {
                            opened = manager->objectName() == expected;
                            manager->reject();
                        }
                    });
                    dialog->findChild<QPushButton*>(button_id)->click();
                    require(opened, "Open the resource manager from Preferences");
                };
                nav->setCurrentRow(1);
                open_manager("preferences-script-limits", "script-limits");
                nav->setCurrentRow(2);
                open_manager("preferences-manage-layouts", "layout-manager");
                open_manager("preferences-manage-skins", "skin-manager");
                open_manager("preferences-manage-lcd", "lcd-palette-dialog");
                require(window.current_skin_path() == initial_skin,
                        "Closing resource managers leaves the active skin unchanged");
                inspected = true;
            } catch (...) {
                pref_error = std::current_exception();
            }
            if (dialog)
                dialog->reject();
        });
        pref->trigger();
        if (!capture_directory.isEmpty())
            require(set_ui_language(pref_language, false), "Restore preferences language");
        if (pref_error)
            std::rethrow_exception(pref_error);
        require(inspected && !staged_keys.isEmpty() && !QFileInfo::exists(staged_keys),
                "Cancelling Preferences discards staged shortcut edits");
        CalculatorWindow offline_keys(std::unique_ptr<Machine>{}, {}, true);
        auto* offline_pref = offline_keys.findChild<QAction*>("preferences-action");
        require(offline_pref && offline_pref->isEnabled(), "Preferences without ROM");
        QString accepted_keys;
        QTimer::singleShot(0, &offline_keys, [&] {
            auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
            if (!dialog)
                return;
            auto* nav = dialog->findChild<QListWidget*>("preferences-navigation");
            auto* choices = dialog->findChild<QComboBox*>("preferences-hotkeys");
            auto* manage = dialog->findChild<QPushButton*>("preferences-manage-hotkeys");
            auto* buttons = dialog->findChild<QDialogButtonBox*>();
            if (nav && choices && manage && manage->isEnabled() && buttons) {
                nav->setCurrentRow(2);
                if (stage_shortcuts(dialog, choices, manage, false)) {
                    accepted_keys = choices->currentData().toString();
                    if (accepted_keys.startsWith("data:user/hotkey/") &&
                        !QFileInfo::exists(resource_path(accepted_keys))) {
                        buttons->button(QDialogButtonBox::Ok)->click();
                        return;
                    }
                    accepted_keys.clear();
                }
            }
            dialog->reject();
        });
        offline_pref->trigger();
        auto* offline_menu = offline_keys.findChild<QMenu*>("hotkey-menu");
        require(offline_menu && !accepted_keys.isEmpty(), "Create a shortcut profile without ROM");
        offline_menu->aboutToShow();
        require(std::ranges::any_of(offline_menu->actions(),
                                    [&](QAction* action) {
                                        return action->data().toString() == accepted_keys &&
                                               action->isChecked();
                                    }) &&
                    QFile::remove(resource_path(accepted_keys)),
                "Confirming Preferences saves and activates the new shortcuts without ROM");
    } else {
        window.advance(40'000'000);
        require(sha256(window.observation().lcd) ==
                    "1b22de68af3abd7b9efad88ed68104c18c0eeff2db06aeb63495e5318e4c1133",
                "GUI native menu mismatch");
        // The RDSTAR 2.05 fixture has an SD socket, even with no card inserted.
        require(window.current_skin_path() == QString::fromLatin1(sd_skin_path),
                "Reference ROM matches the fx-9860GII SD skin");
        bool matched = false;
        auto* info = window.findChild<QAction*>(QStringLiteral("rom-information"));
        require(info && info->isEnabled(), "Native ROM information action");
        QTimer::singleShot(0, [&] {
            if (auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget())) {
                const auto* id = dialog->findChild<QLabel*>(QStringLiteral("rom-hardware-id"));
                const auto* suggested =
                    dialog->findChild<QLabel*>(QStringLiteral("rom-suggested-skin"));
                matched = id && id->text() == QStringLiteral("Gy363000") && suggested &&
                          suggested->text().contains(QStringLiteral("fx-9860GII SD")) &&
                          !suggested->text().contains(QStringLiteral(" - "));
                const auto capture = qEnvironmentVariable("EMU98_QT_TEST_NATIVE_ROM_INFO_CAPTURE");
                if (!capture.isEmpty())
                    matched = dialog->grab().save(capture) && matched;
                dialog->reject();
            }
        });
        info->trigger();
        require(matched, "Reference ROM exposes the SD model");
        // Opt-in local captures using the actual owner's booted LCD. No ROM
        // content or these images are required by public synthetic CI.
        if (!qEnvironmentVariable("EMU98_QT_TEST_SKIN_DIRECTORY").isEmpty())
            skin_test(window);
        for (const auto* key : {"EXE", "2", "+", "3", "EXE"}) {
            auto* button =
                window.findChild<QPushButton*>(QStringLiteral("key-") + QString::fromLatin1(key));
            require(button != nullptr, "native GUI button missing");
            button->click();
            window.advance(12'000'000);
        }
        require(sha256(window.observation().lcd) ==
                    "7e8f86f0e8727b107f12d44c5b40e8313344c2166618db06ced7e6b53d0b9998",
                "GUI native calculation mismatch");
    }
    const auto displayed = window.observation().lcd;
    for (int y = 0; y < 64; ++y)
        for (int x = 0; x < 128; ++x)
            require(window.rendered().pixel(x, y) ==
                        ((displayed[y * 16 + x / 8] & (128u >> (x % 8))) ? qRgb(22, 30, 22)
                                                                         : qRgb(211, 220, 196)),
                    "GUI frame mismatch");
    window.set_running(false);
    const QTemporaryDir state_dir;
    require(state_dir.isValid(), "Temporary state directory");
    const auto path = state_dir.filePath(QStringLiteral("qt regression.e98state"));
    // Shadow MMIO access counters are observational telemetry, explicitly
    // outside the guest snapshot. Compare every other reported state field.
    const auto snapshot_status = [](Machine& m) {
        auto status = QJsonDocument::fromJson(QByteArray::fromStdString(m.status_json())).object();
        status.remove(QStringLiteral("shadow_mmio"));
        return status;
    };
    const auto before = window.test_machine(snapshot_status);
    const auto frame = window.observation().lcd;
    window.save_state_file(path);
    window.save_state_file(path);
    require(QFileInfo(path).size() > 0, "Replace an existing snapshot");
    window.advance(100);
    window.load_state_file(path);
    require(window.test_machine(snapshot_status) == before && window.test_machine([](Machine& m) {
        return m.shadow_mmio().empty();
    }) && window.observation().lcd == frame,
            "GUI state round trip");
    window.advance(100);
    QMimeData local_state;
    local_state.setUrls({QUrl::fromLocalFile(path)});
    QDragEnterEvent enter(QPoint(10, 10), Qt::CopyAction, &local_state, Qt::LeftButton,
                          Qt::NoModifier);
    QApplication::sendEvent(&window, &enter);
    require(enter.isAccepted() && enter.dropAction() == Qt::CopyAction, "Accept state drop");
    QDropEvent drop(QPointF(10, 10), Qt::CopyAction, &local_state, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(&window, &drop);
    require(drop.isAccepted() && window.test_machine(snapshot_status) == before &&
                window.test_machine([](Machine& m) { return m.shadow_mmio().empty(); }),
            "Dropped snapshot restored");
    QDragEnterEvent move_only(QPoint(10, 10), Qt::MoveAction, &local_state, Qt::LeftButton,
                              Qt::NoModifier);
    QApplication::sendEvent(&window, &move_only);
    require(!move_only.isAccepted(), "Refuse move-only file drop");
    QMimeData remote;
    remote.setUrls({QUrl(QStringLiteral("https://example.invalid/state.e98state"))});
    QDragEnterEvent remote_enter(QPoint(10, 10), Qt::CopyAction, &remote, Qt::LeftButton,
                                 Qt::NoModifier);
    QApplication::sendEvent(&window, &remote_enter);
    require(!remote_enter.isAccepted(), "Refuse remote file drop");
    if (private_rom.isEmpty()) {
        self_test_report("Developer workspace layout tests");
        window.developer_layout();
        app.processEvents();
        for (const auto* name : {"registers-dock", "disassembly-dock", "memory-dock",
                                 "breakpoints-dock", "watchpoints-dock"}) {
            auto* panel = window.findChild<QDockWidget*>(QString::fromLatin1(name));
            require(panel && !panel->isHidden(), "Developer workspace essential dock");
        }
        require(window.findChild<QDockWidget*>(QStringLiteral("debug-timers-dock"))->isHidden(),
                "Specialist tools are available without cluttering the default workspace");
        auto* scroll = window.findChild<QScrollArea*>(QStringLiteral("calculator-scroll"));
        require(scroll, "Calculator viewport");
        const auto geometry_capture = qEnvironmentVariable("EMU98_QT_TEST_DEVELOPER_CAPTURE");
        if (!geometry_capture.isEmpty())
            require(window.grab().save(geometry_capture), "Capture developer workspace");
        const auto screen_size = window.screen()->availableGeometry().size();
        self_test_report(
            QStringLiteral("Developer workspace: screen %1x%2, window %3x%4, keypad viewport %5x%6")
                .arg(screen_size.width())
                .arg(screen_size.height())
                .arg(window.width())
                .arg(window.height())
                .arg(scroll->viewport()->width())
                .arg(scroll->viewport()->height())
                .toUtf8());
        auto* storage_panel = window.findChild<QDockWidget*>(QStringLiteral("storage-dock"));
        auto* registers_panel = window.findChild<QDockWidget*>(QStringLiteral("registers-dock"));
        auto* disassembly_panel =
            window.findChild<QDockWidget*>(QStringLiteral("disassembly-dock"));
        require(storage_panel && registers_panel && disassembly_panel, "Developer workspace docks");
        const QSize work_area = screen_size - (window.frameGeometry().size() - window.size());
        require(window.dockWidgetArea(registers_panel) == Qt::RightDockWidgetArea &&
                    window.dockWidgetArea(disassembly_panel) == Qt::RightDockWidgetArea,
                "Developer workspace debugger column");
        require(storage_panel->isHidden() == (work_area.width() < 1320),
                "Storage only occupies a separate column on wide desktops");
        if (work_area.height() >= 620) {
            require(!window.tabifiedDockWidgets(registers_panel).contains(disassembly_panel) &&
                        disassembly_panel->geometry().bottom() < registers_panel->geometry().top(),
                    "Code above data in the developer workspace");
        } else {
            require(window.tabifiedDockWidgets(registers_panel).contains(disassembly_panel),
                    "Very short desktops use a single debugger group");
        }
        for (const auto* key : {"F1", "F6", "0", "EXE"}) {
            auto* button =
                window.findChild<QPushButton*>(QStringLiteral("key-") + QString::fromLatin1(key));
            require(button && button->isVisible() &&
                        scroll->viewport()->rect().contains(
                            QRect(button->mapTo(scroll->viewport(), QPoint(0, 0)), button->size())),
                    "Default developer workspace must show the full keypad");
        }
        auto* address = window.findChild<QLineEdit*>(QStringLiteral("memory-address"));
        auto* count = window.findChild<QSpinBox*>(QStringLiteral("memory-count"));
        auto* read = window.findChild<QPushButton*>(QStringLiteral("memory-read"));
        auto* memory = window.findChild<QPlainTextEdit*>(QStringLiteral("memory-view"));
        require(address && count && read && memory, "Memory inspector widgets");
        // On wide displays the storage dock becomes visible with the debugger.
        // A pending automatic catalog read temporarily disables inspection.
        // Let the real asynchronous operation finish before exercising its controls.
        QEventLoop developer_ready;
        QTimer developer_probe;
        QObject::connect(&developer_probe, &QTimer::timeout, &developer_ready, [&] {
            if (read->isEnabled())
                developer_ready.quit();
        });
        developer_probe.start(20);
        QTimer::singleShot(10000, &developer_ready, &QEventLoop::quit);
        developer_ready.exec();
        require(read->isEnabled(), "Developer workspace storage refresh finished");
        if (work_area.width() >= 1320) {
            const int joined_width = scroll->viewport()->width();
            const int joined_right = registers_panel->width();
            const int joined_left = storage_panel->width();
            window.set_split_display(true);
            app.processEvents();
            auto* lcd = window.findChild<QDockWidget*>(QStringLiteral("lcd-dock"));
            auto* keypad = window.findChild<QDockWidget*>(QStringLiteral("keypad-dock"));
            require(lcd && keypad && lcd->isVisible() && keypad->isVisible(),
                    "Split developer calculator docks");
            require(storage_panel->geometry().right() < lcd->geometry().left() &&
                        lcd->geometry().right() < registers_panel->geometry().left() &&
                        lcd->geometry().bottom() < keypad->geometry().top() &&
                        lcd->geometry().left() == keypad->geometry().left(),
                    "Wide split developer workspace: storage, calculator, debugger columns");
            window.set_split_display(false);
            app.processEvents();
            self_test_report(
                QStringLiteral("Join widths: left %1 -> %2; center %3 -> %4; right %5 -> %6")
                    .arg(joined_left)
                    .arg(storage_panel->width())
                    .arg(joined_width)
                    .arg(scroll->viewport()->width())
                    .arg(joined_right)
                    .arg(registers_panel->width())
                    .toUtf8());
            require(scroll->viewport()->width() >= joined_width - 32 &&
                        registers_panel->width() >= joined_right - 32 &&
                        storage_panel->width() >= joined_left - 32,
                    "Joining split calculator restores center and side column widths");
        }
        window.showFullScreen();
        app.processEvents();
        const auto fullscreen_size = window.size();
        QObject state_scope;
        bool left_fullscreen = false;
        QObject::connect(window.windowHandle(), &QWindow::windowStateChanged, &state_scope,
                         [&](Qt::WindowState state) {
                             left_fullscreen = left_fullscreen || state != Qt::WindowFullScreen;
                         });
        for (int pass = 0; pass < 2; ++pass) {
            window.calculator_layout();
            app.processEvents();
            window.developer_layout();
            app.processEvents();
            const auto* status = window.statusBar();
            const auto screen_bounds = window.screen()->geometry();
            const auto client_bounds = window.windowHandle()->geometry();
            const QRect status_bounds(status->mapToGlobal(QPoint{}), status->size());
            require(window.isFullScreen() && window.size() == fullscreen_size && !left_fullscreen &&
                        client_bounds == screen_bounds && client_bounds.contains(status_bounds) &&
                        status->isVisible(),
                    "Fullscreen layout retains complete visible status bar");
        }
        window.calculator_layout();
        app.processEvents();
        window.showNormal();
        window.showMaximized();
        {
            QEventLoop resize_events;
            QTimer::singleShot(100, &resize_events, &QEventLoop::quit);
            resize_events.exec();
        }
        // Stress the layout transaction: these two docks belong to one tab
        // group. Their temporary stacked minimum height must never resize
        // the maximized client beyond the work area.
        auto* break_panel = window.findChild<QDockWidget*>(QStringLiteral("breakpoints-dock"));
        auto* watch_panel = window.findChild<QDockWidget*>(QStringLiteral("watchpoints-dock"));
        require(break_panel && watch_panel, "Debugger tab panels");
        // Reproduce the reported Windows failure independently of host fonts:
        // a wide debugger form (e.g. a long conditional breakpoint) must be
        // scrollable without enlarging the maximized main window.
        auto* debug_scroll = qobject_cast<QScrollArea*>(disassembly_panel->widget());
        require(debug_scroll && debug_scroll->widget(), "Scrollable disassembly controls");
        auto* debug_content = debug_scroll->widget();
        const QSize debug_minimum = debug_content->minimumSize();
        debug_content->setMinimumWidth(window.windowHandle()->width() + 100);
        const auto break_minimum = break_panel->widget()->minimumSize();
        const auto watch_minimum = watch_panel->widget()->minimumSize();
        const int tab_height = window.windowHandle()->height() * 2 / 5;
        break_panel->widget()->setMinimumHeight(std::max(break_minimum.height(), tab_height));
        watch_panel->widget()->setMinimumHeight(std::max(watch_minimum.height(), tab_height));
        window.developer_layout();
        {
            QEventLoop resize_events;
            QTimer::singleShot(100, &resize_events, &QEventLoop::quit);
            resize_events.exec();
        }
        const auto client = QRect(window.mapToGlobal(QPoint(0, 0)), window.size());
        const auto bounds = window.screen()->availableGeometry();
        const auto native = window.windowHandle()->geometry();
        const auto outer_frame = window.frameGeometry();
        const auto minimum = window.minimumSize();
        const auto hint = window.minimumSizeHint();
        const auto geometry_report =
            QStringLiteral("Maximized: available %1,%2 %3x%4; client %5,%6 %7x%8; "
                           "native %9,%10 %11x%12; frame %13,%14 %15x%16; "
                           "minimum %17x%18; hint %19x%20; state %21")
                .arg(bounds.x())
                .arg(bounds.y())
                .arg(bounds.width())
                .arg(bounds.height())
                .arg(client.x())
                .arg(client.y())
                .arg(client.width())
                .arg(client.height())
                .arg(native.x())
                .arg(native.y())
                .arg(native.width())
                .arg(native.height())
                .arg(outer_frame.x())
                .arg(outer_frame.y())
                .arg(outer_frame.width())
                .arg(outer_frame.height())
                .arg(minimum.width())
                .arg(minimum.height())
                .arg(hint.width())
                .arg(hint.height())
                .arg(int(window.windowState()));
        self_test_report(geometry_report.toUtf8());
        const bool fits = window.isMaximized() && bounds.contains(client) &&
                          bounds.contains(native) && client.size() == native.size();
        if (!fits)
            std::cerr << geometry_report.toStdString() << '\n';
        require(fits, "Maximized layout respects the desktop work area");
        require(debug_scroll->horizontalScrollBar()->maximum() > 0,
                "Wide debugger controls remain accessible via horizontal scrolling");
        debug_content->setMinimumSize(debug_minimum);
        break_panel->widget()->setMinimumSize(break_minimum);
        watch_panel->widget()->setMinimumSize(watch_minimum);
        window.showNormal();
        window.developer_layout();
        app.processEvents();
        address->setText(QStringLiteral("A0000000"));
        count->setValue(16);
        const auto state = window.test_machine([](Machine& m) { return m.status_json(); });
        read->click();
        require(memory->toPlainText().contains(QStringLiteral("AF FE 00 09")), "Memory contents");
        require(window.test_machine([](Machine& m) { return m.status_json(); }) == state,
                "Read-only memory inspection");
        address->setText(QStringLiteral("A44B0000"));
        read->click();
        require(memory->toPlainText().contains(QStringLiteral("refused")), "Reject MMIO peek");
        address->setText(QStringLiteral("A0000000"));
        read->click();
        auto* watch = window.findChild<QPushButton*>(QStringLiteral("watch-add"));
        auto* watch_list = window.findChild<QComboBox*>(QStringLiteral("watch-list"));
        auto* watch_clear = window.findChild<QPushButton*>(QStringLiteral("watch-clear"));
        require(watch && watch_list && watch_clear, "Data breakpoint controls");
        count->setValue(1);
        address->setText(QStringLiteral("88001001"));
        watch->click();
        require(watch_list->count() == 1 &&
                    window.observation().watchpoints ==
                        std::vector<Watchpoint>{{0x88001001, 1, WatchAccess::access}},
                "GUI adds exact data breakpoint range");
        watch_clear->click();
        require(watch_list->count() == 0 && window.observation().watchpoints.empty(),
                "GUI clears data breakpoints");
        address->setText(QStringLiteral("A0000000"));
        count->setValue(16);
        auto* disasm_address = window.findChild<QLineEdit*>(QStringLiteral("disassembly-address"));
        auto* disasm_go = window.findChild<QPushButton*>(QStringLiteral("disassembly-go"));
        auto* disasm = window.findChild<QPlainTextEdit*>(QStringLiteral("disassembly-view"));
        auto* follow = window.findChild<QPushButton*>("disassembly-follow-pc");
        require(disasm_address && disasm_go && disasm && follow && follow->isChecked(),
                "Disassembler widgets");
        disasm_address->selectAll();
        disasm_address->insert("A00");
        disassembly_panel->visibilityChanged(true);
        require(disasm_address->text() == "A00", "PC refresh preserves a partial address");
        QKeyEvent abandon(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
        QApplication::sendEvent(disasm_address, &abandon);
        require(follow->isChecked() && disasm_address->text().size() == 8 &&
                    disasm_address->text().toUInt(nullptr, 16) == window.observation().cpu.pc,
                "Escape restores the current PC");
        disasm_address->setText(QStringLiteral("A0000000"));
        disassembly_panel->show();
        disassembly_panel->raise();
        disasm_address->setFocus();
        QApplication::processEvents();
        QKeyEvent enter_address(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
        QApplication::sendEvent(disasm_address, &enter_address);
        require(window.test_machine(
                    [](Machine& m) { return (m.read(0xa44b0000, 2) & (1u << 10)) == 0; }),
                "Enter in the disassembly address must not press EXE");
        disasm_address->clearFocus();
        disasm_go->click();
        require(disasm->toPlainText().contains(QStringLiteral("bra 0xa0000000")),
                "Disassembly output");
        require(window.test_machine([](Machine& m) { return m.status_json(); }) == state,
                "Disassembler is observational");
        auto* bp = window.findChild<QLineEdit*>(QStringLiteral("breakpoint-address"));
        auto* set = window.findChild<QPushButton*>(QStringLiteral("breakpoint-set"));
        auto* step = window.findChild<QAction*>(QStringLiteral("step-action"));
        require(bp && set && step, "Debugger widgets");
        bp->setText(QString::number(window.observation().cpu.pc, 16));
        set->click();
        const auto initial_bp = window.observation().cpu.pc;
        bp->setText(QStringLiteral("A0000010"));
        set->click();
        auto* breakpoints = window.findChild<QComboBox*>(QStringLiteral("breakpoint-list"));
        require(breakpoints && breakpoints->count() == 2, "Multiple GUI breakpoints");
        const auto cycles = window.observation().cpu.cycles;
        window.advance(100);
        require(window.observation().cpu.cycles == cycles, "GUI breakpoint stop");
        step->trigger();
        require(window.observation().cpu.cycles > cycles, "GUI step through breakpoint");
        require(window.observation().breakpoints.size() == 2, "Step preserves breakpoint set");
        breakpoints->setCurrentIndex(breakpoints->findData(quint32(0xa0000010)));
        auto* remove = window.findChild<QPushButton*>(QStringLiteral("breakpoint-remove"));
        require(remove, "Breakpoint removal widget");
        remove->click();
        require(window.observation().breakpoints == std::vector<u32>{initial_bp},
                "Remove breakpoint");
        auto* condition = window.findChild<QLineEdit*>(QStringLiteral("breakpoint-condition"));
        require(condition, "Conditional breakpoint input");
        condition->setText(QStringLiteral("R0 == 5"));
        bp->setText(QStringLiteral("A0000010"));
        set->click();
        require(window.observation().conditional_breakpoints.size() == 1 &&
                    breakpoints->count() == 2,
                "GUI adds conditional breakpoint separately");
        const auto conditions = window.observation().conditional_breakpoints;
        auto* toggle_stop = window.findChild<QPushButton*>("debug-toggle-breakpoint");
        disasm_address->setText("A0000010");
        disasm_go->click();
        disasm->moveCursor(QTextCursor::Start);
        require(toggle_stop && disasm->toPlainText().contains("? A0000010"),
                "Disassembly distinguishes a conditional stop");
        toggle_stop->click();
        disasm_go->click();
        require(window.observation().conditional_breakpoints == conditions &&
                    disasm->toPlainText().contains("+ A0000010"),
                "An ordinary stop can coexist with the original condition");
        toggle_stop->click();
        disasm_go->click();
        require(window.observation().conditional_breakpoints == conditions &&
                    window.observation().breakpoints == std::vector<u32>{initial_bp} &&
                    disasm->toPlainText().contains("? A0000010"),
                "Toggling an ordinary stop twice preserves the condition");
        breakpoints->setCurrentIndex(breakpoints->findData(quint32(0xa0000010)));
        remove->click();
        require(window.observation().conditional_breakpoints.empty() &&
                    window.observation().breakpoints == std::vector<u32>{initial_bp},
                "GUI removes selected condition without changing ordinary breakpoints");
        condition->clear();
        window.select_lcd_palette(QStringLiteral("white"));
        require(window.rendered().pixel(0, 0) == qRgb(0, 0, 0), "White palette");
        const auto lcd_before = window.observation().lcd;
        const auto state_before = window.test_machine([](Machine& m) { return m.status_json(); });
        auto* backlight = window.findChild<QAction*>(QStringLiteral("backlight-action"));
        require(backlight, "Backlight action");
        backlight->trigger();
        require(window.lcd_palette_id() == QStringLiteral("white") && backlight->isChecked() &&
                    window.rendered().pixel(1, 0) ==
                        ((lcd_before[0] & 64) ? qRgb(0, 0, 0) : qRgb(165, 213, 250)),
                "Solid backlight without changing palette");
        require(window.observation().lcd == lcd_before &&
                    window.test_machine([](Machine& m) { return m.status_json(); }) == state_before,
                "LCD palette does not modify guest");
        backlight->trigger();
        require(window.lcd_palette_id() == QStringLiteral("white") && !backlight->isChecked(),
                "Restore unlit colors");
        auto* shift = window.findChild<QPushButton*>(QStringLiteral("key-SHIFT"));
        auto* optn = window.findChild<QPushButton*>(QStringLiteral("key-OPTN"));
        require(shift && optn, "Physical light shortcut");
        shift->click();
        optn->click();
        require(window.lcd_palette_id() == QStringLiteral("white") && backlight->isChecked(),
                "SHIFT OPTN toggles light");
        shift->click();
        optn->click();
        require(window.lcd_palette_id() == QStringLiteral("white") && !backlight->isChecked(),
                "SHIFT OPTN turns light off");
        for (const auto host_key : {Qt::Key_F7, Qt::Key_F9}) {
            QKeyEvent down(QEvent::KeyPress, host_key, Qt::NoModifier);
            QApplication::sendEvent(&window, &down);
            QKeyEvent up(QEvent::KeyRelease, host_key, Qt::NoModifier);
            QApplication::sendEvent(&window, &up);
        }
        require(window.lcd_palette_id() == QStringLiteral("white") && backlight->isChecked(),
                "Host F7 F9 backlight");
        backlight->trigger();
        window.select_lcd_palette(QStringLiteral("green"));
        window.test_machine([](Machine& m) { m.key("", "release-all"); });
        window.test_machine([](Machine& m) {
            for (unsigned y = 0; y < 64; ++y) {
                m.write(0xb4000000, 1, 4);
                m.write(0xb4010000, 1, 0xc0u | y);
                m.write(0xb4010000, 1, 0);
                m.write(0xb4000000, 1, 7);
                for (unsigned byte = 0; byte < 16; ++byte)
                    m.write(0xb4010000, 1, 0xff);
            }
        });
        window.refresh();
        const auto full_frame = window.observation().lcd;
        require(std::ranges::all_of(full_frame, [](u8 v) { return v == 0xff; }),
                "Calibrated LCD test pattern covers all 8192 guest pixels");
        const auto previous_skin = window.current_skin_path();
        window.set_split_display(false);
        window.set_rotation(0, 0);
        // Skin replacement can leave hidden widgets pending deferred deletion.
        const auto visible_lcd = [&](const char* name) {
            const auto widgets = window.findChildren<QWidget*>(QString::fromLatin1(name));
            const auto visible =
                std::ranges::find_if(widgets, [](QWidget* w) { return w->isVisible(); });
            require(visible != widgets.end(), name);
            return *visible;
        };
        const auto ink_bounds = [](const QImage& image, QRgb foreground) {
            QRect result;
            for (int y = 0; y < image.height(); ++y)
                for (int x = 0; x < image.width(); ++x)
                    if (image.pixel(x, y) == foreground)
                        result |= QRect(x, y, 1, 1);
            return result;
        };
        for (const auto* id :
             {"9860", "fx9860gii", "9750-sh4", "7400-sh4", "graph35e", "graph25e", "9860-slim"}) {
            const auto skin_ref = QStringLiteral("builtin:variant/") + QString::fromLatin1(id);
            const auto skin = load_skin(skin_ref);
            window.select_skin(skin_ref);
            window.select_lcd_palette(QStringLiteral("skin"));
            for (const int angle : {0, 90, 180, 270}) {
                window.set_rotation(0, angle);
                app.processEvents();
                auto* lcd = visible_lcd("faceplate-lcd");
                const auto image = lcd->grab().toImage().convertToFormat(QImage::Format_RGB32);
                const auto ink = ink_bounds(image, paused_pixel(skin.lcd_on));
                const auto logical = angle % 180 ? image.size().transposed() : image.size();
                const auto& glass = skin.display_bounds;
                const auto& active = skin.display_active_bounds;
                const qreal sx = qreal(logical.width()) / glass.width();
                const qreal sy = qreal(logical.height()) / glass.height();
                const QRectF area((active.x() - glass.x()) * sx, (active.y() - glass.y()) * sy,
                                  active.width() * sx, active.height() * sy);
                const auto raster = QSizeF(128, 64).scaled(area.size(), Qt::KeepAspectRatio);
                const QRectF expected(
                    area.center() - QPointF(raster.width() / 2, raster.height() / 2), raster);
                QTransform transform;
                transform.translate(image.width() / 2.0, image.height() / 2.0);
                transform.rotate(angle);
                transform.translate(-logical.width() / 2.0, -logical.height() / 2.0);
                const auto mapped_rect = transform.mapRect(expected);
                require(ink.isValid() && std::abs(ink.x() - mapped_rect.x()) <= 2 &&
                            std::abs(ink.y() - mapped_rect.y()) <= 2 &&
                            std::abs(ink.width() - mapped_rect.width()) <= 2 &&
                            std::abs(ink.height() - mapped_rect.height()) <= 2 &&
                            image.pixel(0, 0) == paused_pixel(skin.lcd_off),
                        "Actual LCD pixels and inactive glass follow calibrated geometry");
                require(window.observation().lcd == full_frame,
                        "Appearance and rotation preserve raw LCD bytes");
            }
        }
        window.set_rotation(0, 0);
        window.set_split_display(true);
        auto* lcd_dock = window.findChild<QDockWidget*>(QStringLiteral("lcd-dock"));
        require(lcd_dock, "Detached LCD dock for geometry test");
        // Reinstall a skin while split and check the current, visible LCD,
        // not the old dock widget waiting for deferred deletion.
        for (const auto* id : {"fx9860gii", "graph25e"}) {
            window.select_skin(QStringLiteral("builtin:variant/") + QString::fromLatin1(id));
            for (const int angle : {0, 90, 180, 270}) {
                window.set_rotation(1, angle);
                app.processEvents();
                auto* lcd = visible_lcd("detached-lcd");
                require(lcd_dock->widget() == lcd, "Current detached LCD is visible");
                const auto detached = lcd->grab().toImage().convertToFormat(QImage::Format_RGB32);
                const auto detached_ink =
                    ink_bounds(detached, paused_pixel(window.rendered().pixel(0, 0)));
                const auto native_size = angle % 180 ? QSize(64, 128) : QSize(128, 64);
                const auto expected = native_size.scaled(detached.size(), Qt::KeepAspectRatio);
                require(std::abs(detached_ink.width() - expected.width()) <= 2 &&
                            std::abs(detached_ink.height() - expected.height()) <= 2,
                        "Detached LCD fits its full area without physical housing margins");
                require(window.observation().lcd == full_frame,
                        "Skin replacement and detached rotation preserve raw LCD bytes");
            }
        }
        window.set_rotation(1, 0);
        window.set_split_display(false);
        window.select_skin(previous_skin);
        window.select_lcd_palette(QStringLiteral("green"));
        self_test_report("PASS calibrated LCD pixels, rotation and detached geometry");
        // Draw a synthetic graph through the emulated LCD controller for faceplate captures.
        // The CI capture is intentionally synthetic, never a proprietary OS screen.
        window.test_machine([](Machine& m) {
            for (unsigned y = 0; y < 64; ++y) {
                m.write(0xb4000000, 1, 4);
                m.write(0xb4010000, 1, 0xc0u | y);
                m.write(0xb4010000, 1, 0);
                m.write(0xb4000000, 1, 7);
                for (unsigned byte = 0; byte < 16; ++byte) {
                    u8 value = 0;
                    for (unsigned bit = 0; bit < 8; ++bit) {
                        const int x = int(8 * byte + bit);
                        const int py = int(y);
                        const int dx = x - 64;
                        const int curve = 48 - dx * dx / 96;
                        const bool axes = py == 48 || x == 64;
                        const bool tick = (x % 16 == 0 && py >= 47 && py <= 49) ||
                                          (py % 8 == 0 && x >= 63 && x <= 65);
                        if (axes || tick || py == curve)
                            value = u8(value | (128u >> bit));
                    }
                    m.write(0xb4010000, 1, value);
                }
            }
        });
        window.refresh();
        app.processEvents();
        const auto capture = qEnvironmentVariable("EMU98_QT_TEST_CAPTURE");
        if (!capture.isEmpty())
            require(window.grab().save(capture), "Capture tested workbench");
        const auto face_capture = qEnvironmentVariable("EMU98_QT_TEST_FACE_CAPTURE");
        if (!face_capture.isEmpty()) {
            auto* face = window.findChild<QWidget*>(QStringLiteral("calculator-body"));
            require(face && face->grab().save(face_capture), "Capture tested calculator faceplate");
        }
        const auto sd_capture = qEnvironmentVariable("EMU98_QT_TEST_SD_FACE_CAPTURE");
        if (!sd_capture.isEmpty()) {
            const auto sd_lcd = window.observation().lcd;
            window.select_skin(QString::fromLatin1(sd_skin_path));
            app.processEvents();
            auto* face = window.findChild<QWidget*>(QStringLiteral("calculator-body"));
            require(face && face->grab().save(sd_capture), "Capture tested SD faceplate");
            require(window.observation().lcd == sd_lcd, "SD capture preserves LCD");
        }
        const auto light_capture = qEnvironmentVariable("EMU98_QT_TEST_BACKLIGHT_CAPTURE");
        if (!light_capture.isEmpty()) {
            window.select_skin(QString::fromLatin1(sd_skin_path));
            auto* light = window.findChild<QAction*>(QStringLiteral("backlight-action"));
            if (!light->isChecked())
                light->trigger();
            app.processEvents();
            auto* face = window.findChild<QWidget*>(QStringLiteral("calculator-body"));
            require(face && face->grab().save(light_capture), "Capture simulated backlight");
        }
    }
    window.close();
    app.processEvents();
    self_test_report("PASS Qt frontend self-test");
    std::cout << "Qt frontend self-test passed\n";
    return 0;
}
} // namespace

#ifdef Q_OS_WIN
extern "C" __declspec(dllexport) int emu98_entry(int argc, char** argv, const wchar_t* runtime) {
    if (runtime)
        QCoreApplication::setLibraryPaths({QString::fromWCharArray(runtime)});
#else
int main(int argc, char** argv) {
#endif
    if (argc == 2 && QString::fromLocal8Bit(argv[1]) == QStringLiteral("--lsp")) {
        QCoreApplication language_app(argc, argv);
        return emu98::desktop::serve_language_requests();
    }
    QApplication app(argc, argv);
    emu98::desktop::install_window_titles();
    QCoreApplication::setOrganizationName(QStringLiteral("Emu98"));
    QCoreApplication::setApplicationName(QStringLiteral("Emu98"));
    QCoreApplication::setApplicationVersion(QStringLiteral(EMU98_VERSION));
    QIcon icon;
    for (const int size : {16, 32, 64, 128})
        icon.addFile(QStringLiteral(":/icons/emu98-%1.png").arg(size), QSize(size, size));
    for (const int size : {20, 24, 28, 40, 48, 56, 80, 96, 256}) {
        const int source = size < 32 ? 32 : size < 64 ? 64 : 128;
        const QPixmap pixmap(QStringLiteral(":/icons/emu98-%1.png").arg(source));
        icon.addPixmap(pixmap.scaled(size, size, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    }
    app.setWindowIcon(icon);
    try {
        const auto args = app.arguments();
        const bool test = args.contains(QStringLiteral("--self-test")) ||
                          args.contains(QStringLiteral("--self-test-rom")) ||
                          args.contains(QStringLiteral("--self-test-basic-rom")) ||
                          args.contains(QStringLiteral("--self-test-python-rom")) ||
                          args.contains(QStringLiteral("--self-test-giii")) ||
                          args.contains(QStringLiteral("--self-test-giii-storage")) ||
                          args.contains(QStringLiteral("--validate-skin")) ||
                          args.contains(QStringLiteral("--self-test-exam-led"));
        if (test)
            self_test_report("Qt platform: " + QApplication::platformName().toUtf8());
        if (!test && !args.contains(QStringLiteral("--version"))) {
            // Restore before reading any window, history or appearance settings.
            initialize_preferences();
            (void)apply_pending_personalization();
            apply_saved_theme();
            (void)load_display_preferences();
            migrate_workspace_resources();
        }
        const auto language = test ? QStringLiteral("en") : preferred_language();
        if (!set_ui_language(language, false))
            throw Fault("Unable to load UI catalog");
        if (args.size() == 2 && args[1] == "--version") {
            std::cout << "Emu98 " EMU98_VERSION "\n";
            return 0;
        }
        if (args.size() == 3 && args[1] == "--validate-skin") {
            const auto skin = load_skin(args[2]);
            std::vector<u8> rom(gii_sh4a.flash_bytes, 0xff);
            std::copy_n("CASIOWIN", 8, rom.begin() + 0x10000);
            rom[0] = 0xaf;
            rom[1] = 0xfe;
            rom[2] = 0;
            rom[3] = 9;
            CalculatorWindow window(std::make_unique<Machine>(rom), {}, true);
            window.select_skin(args[2]);
            window.show();
            app.processEvents();
            auto* face = window.findChild<QWidget*>(QStringLiteral("calculator-body"));
            require(face, "Packaged faceplate missing");
            for (const auto& group : skin.groups)
                for (const auto& key : group.keys) {
                    auto* button = window.findChild<QPushButton*>(QStringLiteral("key-") + key.key);
                    require(button && button->isVisible() &&
                                face->rect().contains(button->geometry()),
                            "Packaged key is missing or outside faceplate");
                }
            window.set_split_display(true);
            app.processEvents();
            auto* dock = window.findChild<QDockWidget*>(QStringLiteral("lcd-dock"));
            require(dock && dock->isVisible(), "Packaged skin split LCD missing");
            window.close();
            return 0;
        }
        if (args.size() == 4 && args[1] == "--self-test-exam-led") {
            auto machine = open_image(args[2]);
            require(machine->board == BoardVariant::graph35e,
                    "Expected Graph35+E archive composition");
            CalculatorWindow window(std::move(machine), {}, true);
            window.show();
            app.processEvents();
            window.test_machine([](Machine& m) { m.enable_gpio_keys(); });
            window.advance(60'000'000);
            require(window.current_skin_path() == QStringLiteral("builtin:variant/graph35e"),
                    "Native exam board automatically selects skin");
            const auto tap = [&](const char* key) {
                window.test_machine([&](Machine& m) { m.key(key); });
                window.advance(8'000'000);
            };
            tap("SHIFT");
            const auto standby = window.test_machine([](Machine& m) {
                m.key_matrix(0, 0, true);
                m.run(100'000);
                m.key_matrix(0, 0, false);
                for (unsigned i = 0; i < 10'000; ++i) {
                    m.run(1000);
                    if (m.cpu.sleeping && (m.read(0xa4150020, 4) & 0x20))
                        return true;
                }
                return false;
            });
            require(standby, "Native standby reached");
            window.test_machine([](Machine& m) {
                m.key("COS", "down");
                m.key("7", "down");
                m.key("AC/ON", "down");
                m.run(12'000'000);
                m.key("", "release-all");
                m.run(3'000'000);
            });
            tap("F1");
            tap("F2");
            tap("EXIT");
            auto* face = window.findChild<QWidget*>(QStringLiteral("calculator-body"));
            require(face, "Exam faceplate present");
            const auto capture = [&](const QString& name) {
                window.refresh();
                app.processEvents();
                require(face->grab().save(QDir(args[3]).filePath(name)),
                        "Capture actual LED frame");
            };
            unsigned pulses = 0;
            unsigned last = 0;
            for (unsigned i = 0; i < 900; ++i) {
                window.test_machine([](Machine& m) { m.run(300'000); });
                const auto level = unsigned(window.observation().exam_led_level);
                if (level != last) {
                    if (level) {
                        ++pulses;
                        capture(QStringLiteral("exam-led-on-%1.png").arg(pulses));
                    } else {
                        capture(QStringLiteral("exam-led-off-%1.png").arg(pulses));
                    }
                    last = level;
                }
            }
            require(pulses >= 4 && window.observation().cpu.exceptions == 0 &&
                        window.observation().cpu.illegal == 0,
                    "Native LED pulse and CPU regression");
            std::cout << "PASS Qt native exam lamp: " << pulses << " pulses\n";
            window.close();
            return 0;
        }
        if (args.size() == 4 && args[1] == "--self-test-giii-storage")
            return giii_native_storage_test(app, args[2], QFileInfo(args[3]).absoluteFilePath());
        if (args.size() == 4 && args[1] == "--self-test-giii")
            return giii_native_desktop_test(app, args[2], args[3]);
        if (args.size() == 2 && args[1] == "--self-test")
            return self_test(app);
        if (args.size() == 3 && args[1] == "--self-test-rom")
            return self_test(app, args[2]);
        if (args.size() == 3 && args[1] == "--self-test-basic-rom")
            return basic_ui_test(app, args[2]);
        if (args.size() == 3 && args[1] == "--self-test-python-rom")
            return python_ui_test(app, args[2]);
        if (args.size() > 2)
            throw Fault("Usage: emu98-qt [owned-flash.bin]");
        initialize_desktop_shell();
        QString source = args.size() == 2 ? args[1] : QString{};
        std::unique_ptr<Machine> machine;
        if (!source.isEmpty()) {
            machine = open_image(source);
        } else {
            const AppSettings settings;
            if (settings.value(QStringLiteral("startup/reopen"), true).toBool()) {
                source = settings.value(QStringLiteral("startup/last-rom")).toString();
                try {
                    if (!source.isEmpty())
                        machine = open_image(source);
                } catch (const std::exception&) {
                    // A missing or incompatible recent backup must not prevent startup.
                    source.clear();
                }
            }
        }
        auto* window = new CalculatorWindow(std::move(machine), source);
        window->setAttribute(Qt::WA_DeleteOnClose);
        window->show();
        if (!source.isEmpty())
            window->set_running(true);
        return app.exec();
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        self_test_report(QByteArray("Exception: ") + e.what());
        if (!app.arguments().contains("--self-test") &&
            !app.arguments().contains("--self-test-rom") &&
            !app.arguments().contains("--self-test-basic-rom") &&
            !app.arguments().contains("--self-test-python-rom") &&
            !app.arguments().contains("--self-test-giii") &&
            !app.arguments().contains("--self-test-giii-storage") &&
            !app.arguments().contains("--validate-skin") &&
            !app.arguments().contains("--self-test-exam-led"))
            QMessageBox::critical(nullptr, "Emu98", localized_error(e.what()));
        return 1;
    }
}
