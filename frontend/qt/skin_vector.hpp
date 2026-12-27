#pragma once
#include "skin.hpp"
#include "emu98/keymap.hpp"
#include "emu98/r61524.hpp"
#include <QRegularExpression>
#include <QSet>
#include <QXmlStreamReader>
#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace emu98::desktop {
// Version 5 stores resolved geometry and colors, not a model-specific lookup.
// Legacy template-only v5 definitions retain the shared housing primitives.
inline SkinDefinition parse_vector_skin(const QByteArray& xml, bool svg = false) {
    const auto check = [](bool valid, const char* error) {
        if (!valid)
            throw Fault(error);
    };
    check(xml.size() <= 64 * 1024 && !xml.contains('\0') && !xml.contains("<!DOCTYPE") &&
              !xml.contains("<!ENTITY"),
          "Invalid vector skin XML");
    QXmlStreamReader reader(xml);
    const auto attr = [&](const char* field) {
        return reader.attributes().value(QString::fromLatin1(field)).toString();
    };
    const auto str = [&](const char* field, int limit, bool optional = false) {
        const auto value = attr(field);
        check((optional || !value.isEmpty()) && value.size() <= limit &&
                  std::all_of(value.begin(), value.end(), [](QChar ch) { return ch.isPrint(); }),
              "Invalid vector skin text");
        return value;
    };
    const auto integer = [&](const char* field, int low, int high) {
        bool ok = false;
        const auto value = attr(field).toInt(&ok);
        check(ok && value >= low && value <= high, "Invalid vector skin coordinate");
        return value;
    };
    const auto flag = [&](const char* field) {
        const auto value = attr(field);
        check(value == QStringLiteral("true") || value == QStringLiteral("false"),
              "Invalid vector skin flag");
        return value == QStringLiteral("true");
    };
    const auto color = [&](const char* field, bool optional = false) {
        const auto value = attr(field);
        if (optional && value.isEmpty())
            return QColor{};
        static const QRegularExpression pattern(QStringLiteral("\\A#[0-9a-fA-F]{6}\\z"));
        check(pattern.match(value).hasMatch(), "Invalid vector skin color");
        return QColor(value);
    };
    // Bounded absolute-coordinate path language; no external resources.
    const auto path = [&](const char* field, const QRectF& bounds) {
        const auto value = attr(field);
        QPainterPath outline;
        if (value.isEmpty())
            return outline;
        check(value.size() <= 4096, "Vector outline too long");
        const auto tokens = value.split(QLatin1Char(' '), Qt::SkipEmptyParts);
        qsizetype cursor = 0;
        const auto coordinate = [&] {
            check(cursor < tokens.size(), "Incomplete vector outline");
            bool ok = false;
            const qreal n = tokens.at(cursor++).toDouble(&ok);
            check(ok && std::isfinite(n) && n >= -2048 && n <= 4096,
                  "Invalid vector outline coordinate");
            return n;
        };
        const auto point = [&] {
            const auto x = coordinate();
            const auto y = coordinate();
            return QPointF(x, y);
        };
        check(!tokens.isEmpty() && tokens.front() == QStringLiteral("M"),
              "Vector outline must start with M");
        bool closed = false;
        while (cursor < tokens.size()) {
            const auto& command = tokens.at(cursor++);
            check(!closed, "Vector outline must have one closed contour");
            if (command == QStringLiteral("M")) {
                check(outline.elementCount() == 0, "Unexpected move in outline");
                outline.moveTo(point());
            } else if (command == QStringLiteral("L")) {
                outline.lineTo(point());
            } else if (command == QStringLiteral("Q")) {
                const auto control = point();
                outline.quadTo(control, point());
            } else if (command == QStringLiteral("C")) {
                const auto first = point();
                const auto second = point();
                outline.cubicTo(first, second, point());
            } else if (command == QStringLiteral("Z")) {
                outline.closeSubpath();
                closed = true;
            } else {
                throw Fault("Unknown vector outline command");
            }
        }
        check(closed && !outline.isEmpty() && bounds.contains(outline.boundingRect()),
              "Vector outline outside its bounds or not closed");
        return outline;
    };
    const auto rectangle = [&] {
        return QRect(integer("x", 0, 2048), integer("y", 0, 2048), integer("w", 1, 2048),
                     integer("h", 1, 2048));
    };
    const auto element = [&](const char* name) {
        check(reader.readNextStartElement() && reader.name() == QString::fromLatin1(name),
              "Unexpected vector skin element");
    };
    const auto empty = [&] {
        check(!reader.readNextStartElement(), "Expected empty skin element");
    };
    element("skin");
    check(attr("version") == QStringLiteral("5") &&
              attr("renderer") == (svg ? QStringLiteral("svg") : QStringLiteral("vector")),
          "Invalid vector skin version or renderer");
    SkinDefinition skin;
    skin.physical = true;
    skin.refined = true;
    skin.shared_keymap = true;
    skin.name = str("name", 64);
    skin.profile = str("profile", 128);
    skin.color_lcd =
        skin.profile != "fx-fd10-pro" && find_profile(skin.profile.toStdString()).color_lcd;
    const bool modern = is_cg100_family(skin.profile.toStdString());
    skin.keyboard_layout = str("keyboard-layout", 32, skin.color_lcd);
    // Early CG packages predate explicit keyboard metadata.
    if (skin.color_lcd && skin.keyboard_layout.isEmpty())
        skin.keyboard_layout = modern ? "fx-cg100" : "fx-9860";
    // CG100-family and surveying keyboards have their own logical key sets.
    check(modern ? skin.keyboard_layout == "fx-cg100"
          : skin.profile == "fx-fd10-pro"
              ? skin.keyboard_layout == "fx-fd10"
              : (skin.keyboard_layout == "fx-9860" || skin.keyboard_layout == "fx-9860-slim"),
          "The keyboard layout does not match the skin keys.");
    skin.model = str("model", 48);
    const auto generation = attr("generation");
    check(generation == QStringLiteral("SH3") || generation == QStringLiteral("SH4A") ||
              generation == QStringLiteral("GIII"),
          "Invalid skin generation");
    skin.generation = skin.color_lcd                         ? SkinGeneration::cg
                      : generation == QStringLiteral("SH3")  ? SkinGeneration::sh3
                      : generation == QStringLiteral("GIII") ? SkinGeneration::giii
                                                             : SkinGeneration::sh4a;
    skin.menu_model = str("menu-model", 64);
    if (skin.generation == SkinGeneration::sh3 &&
        (skin.menu_model == QStringLiteral("fx-9860G") ||
         skin.menu_model == QStringLiteral("fx-9860G SD") ||
         skin.menu_model == QStringLiteral("fx-9860G Slim") ||
         skin.menu_model == QStringLiteral("fx-9860G AU") ||
         skin.menu_model.startsWith(QStringLiteral("Graph 85"))))
        skin.generation = SkinGeneration::classic;
    skin.menu_finish = str("finish", 48, true);
    skin.display_marking = str("display-marking", 64, true);
    skin.bottom_marking = str("bottom-marking", 64, true);
    skin.exam = flag("exam");
    skin.exam_top = flag("exam-top");
    check(!skin.exam_top || skin.exam, "Top exam marking requires an exam indicator");
    const auto housing = attr("housing");
    const std::array templates{std::pair{QStringLiteral("gii"), QSize(320, 656)},
                               std::pair{QStringLiteral("classic"), QSize(326, 656)},
                               std::pair{QStringLiteral("compact"), QSize(320, 662)},
                               std::pair{QStringLiteral("slim"), QSize(400, 504)},
                               std::pair{QStringLiteral("custom"), QSize{}}};
    const auto shape = std::ranges::find_if(
        templates, [&](const auto& candidate) { return candidate.first == housing; });
    check(shape != templates.end() && (svg || shape->first != QStringLiteral("custom")),
          "Unknown vector housing primitive");
    skin.housing = static_cast<HousingStyle>(std::distance(templates.begin(), shape));
    skin.canvas = QSize(integer("width", 128, 2048), integer("height", 128, 2048));
    check(svg || skin.canvas == shape->second, "Canvas must match the vector housing primitive");
    skin.keypad_top = integer("keypad-top", 1, skin.canvas.height() - 20);
    const QRect canvas(QPoint(0, 0), skin.canvas);
    skin.face_outline = path("face-path", QRectF(canvas));
    check(svg || skin.face_outline.isEmpty() || skin.housing == HousingStyle::compact,
          "Face path requires compact housing");
    const QRect keypad(0, skin.keypad_top, skin.canvas.width(),
                       skin.canvas.height() - skin.keypad_top);
    element("lcd");
    skin.display_bounds = rectangle();
    check(canvas.contains(skin.display_bounds) && skin.display_bounds.width() >= 128 &&
              skin.display_bounds.height() >= 64 && skin.display_bounds.bottom() < skin.keypad_top,
          "LCD must fit above the keypad");
    const std::array active_fields{"active-x", "active-y", "active-w", "active-h"};
    if (std::ranges::any_of(active_fields, [&](const char* field) {
            return reader.attributes().hasAttribute(QString::fromLatin1(field));
        })) {
        skin.display_active_bounds =
            QRect(integer("active-x", 0, 2048), integer("active-y", 0, 2048),
                  integer("active-w", 128, 2048), integer("active-h", 64, 2048));
        const auto width = skin.display_active_bounds.width();
        const auto height = skin.display_active_bounds.height();
        // Allow one logical pixel of rounding for a color panel. Mono skin
        // geometry retains its original exact 2:1 validation.
        const bool aspect =
            skin.color_lcd ? std::abs(width * int(R61524::height) - height * int(R61524::width)) <=
                                 int(R61524::width)
                           : width == 2 * height;
        check(skin.display_bounds.contains(skin.display_active_bounds) && aspect,
              "Active LCD area must match the native display aspect inside the glass");
    }
    skin.lcd_on = color("on").rgb();
    skin.lcd_off = color("off").rgb();
    skin.lcd_frame = color("frame").rgb();
    check(skin.lcd_on != skin.lcd_off, "LCD colors must differ");
    empty();
    if (svg && skin.exam) {
        element("exam-led");
        skin.exam_led_bounds = rectangle();
        skin.exam_led_edge = color("edge");
        check(canvas.contains(skin.exam_led_bounds) &&
                  skin.exam_led_bounds.bottom() < skin.keypad_top,
              "Exam LED must fit above the keypad");
        empty();
    }
    element("replay");
    skin.replay_bounds = rectangle();
    check(keypad.contains(skin.replay_bounds), "Replay geometry outside keypad");
    if (!svg && skin.housing == HousingStyle::slim)
        check(skin.replay_bounds == slim_replay,
              "Slim rocker primitive requires its original bounds");
    empty();
    element("colors");
    skin.shell = color("shell");
    skin.edge = color("edge");
    skin.panel = color("panel");
    skin.panel_ink = color("panel-ink");
    skin.replay = color("replay");
    skin.shift_ink = color("shift-ink");
    skin.alpha_ink = color("alpha-ink");
    skin.lower_shift_ink = color("lower-shift-ink");
    skin.lower_alpha_ink = color("lower-alpha-ink");
    skin.side_rail = color("side-rail");
    skin.hood = color("hood", true);
    skin.case_ink = color("case-ink", true);
    check(skin.housing != HousingStyle::classic || skin.hood.isValid(),
          "Classic housing needs a hood color");
    empty();
    QSet<QString> remaining;
    for (const auto& key : key_bindings(skin.profile.toStdString()))
        remaining.insert(QString::fromLatin1(key.name.data(), qsizetype(key.name.size())));
    const QSet<QString> roles{QStringLiteral("function"), QStringLiteral("soft"),
                              QStringLiteral("number"),   QStringLiteral("shift"),
                              QStringLiteral("alpha"),    QStringLiteral("power"),
                              QStringLiteral("execute"),  QStringLiteral("replay")};
    std::vector<QRect> occupied;
    int total_rows = 0;
    while (reader.readNextStartElement()) {
        check(reader.name() == QStringLiteral("group") && skin.groups.size() < 8,
              "Invalid vector skin group");
        SkinGroup group;
        group.rows = integer("rows", 1, 8);
        group.columns = integer("columns", 1, 8);
        total_rows += group.rows;
        check(total_rows <= 12, "Too many skin rows");
        QSet<int> cells;
        while (reader.readNextStartElement()) {
            check(reader.name() == QStringLiteral("key"), "Invalid vector skin key");
            SkinKey key;
            key.key = str("id", 16);
            key.label = str("label", 24);
            key.role = str("role", 16);
            key.legend = str("legend", 32, true);
            key.shift_legend = str("shift_legend", 32, true);
            key.alpha_legend = str("alpha_legend", 16, true);
            key.row = integer("row", 0, group.rows - 1);
            key.column = integer("column", 0, group.columns - 1);
            key.bounds = rectangle();
            key.fill = color("fill");
            key.ink = color("ink");
            const bool direction =
                key.key == QStringLiteral("UP") || key.key == QStringLiteral("DOWN") ||
                key.key == QStringLiteral("LEFT") || key.key == QStringLiteral("RIGHT");
            const auto paint = attr("paint");
            check(paint.isEmpty() || (svg && (paint == QStringLiteral("artwork") ||
                                              paint == QStringLiteral("standard"))),
                  "Invalid skin key paint mode");
            key.artwork_key = paint == QStringLiteral("artwork");
            check(skin.housing != HousingStyle::custom || key.artwork_key,
                  "Custom housing requires artwork-painted keys");
            key.cap_path = path("cap-path", QRectF(key.bounds));
            check(svg ||
                      (skin.housing == HousingStyle::slim && direction) == !key.cap_path.isEmpty(),
                  "Slim direction keys require an explicit cap path");
            const int cell = key.row * group.columns + key.column;
            check(
                remaining.remove(key.key) && roles.contains(key.role) && !cells.contains(cell) &&
                    direction == (key.role == QStringLiteral("replay")) &&
                    keypad.contains(key.bounds) && key.bounds.width() >= 12 &&
                    key.bounds.height() >= 12 &&
                    ((direction || (modern && key.key == QStringLiteral("OK")))
                         ? skin.replay_bounds.contains(key.bounds)
                         : (modern || !skin.replay_bounds.intersects(key.bounds))) &&
                    std::ranges::none_of(
                        occupied, [&](const QRect& other) { return other.intersects(key.bounds); }),
                "Invalid or overlapping vector skin key");
            cells.insert(cell);
            occupied.push_back(key.bounds);
            group.keys.push_back(std::move(key));
            empty();
        }
        check(!group.keys.empty(), "Empty vector skin key group");
        skin.groups.push_back(std::move(group));
    }
    while (!reader.atEnd())
        reader.readNext();
    check(!reader.hasError() && remaining.isEmpty(), "Incomplete or malformed vector skin");
    return skin;
}
} // namespace emu98::desktop
