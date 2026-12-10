#include "skin.hpp"
#include "skin_bundle.hpp"
#include "emu98/keymap.hpp"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>

#include <array>
#include <utility>

namespace emu98::desktop {
namespace {
constexpr qsizetype max_skin_bytes = 64 * 1024;
void require(bool valid, const char* message) {
    if (!valid)
        throw Fault(message);
}
QString string_field(const QJsonObject& object, const char* field, qsizetype maximum) {
    const auto value = object.value(QString::fromLatin1(field));
    require(value.isString(), "Skin field must be a string");
    const auto result = value.toString();
    require(!result.isEmpty() && result.size() <= maximum, "Invalid skin string length");
    for (const auto ch : result)
        require(ch.isPrint(), "Skin strings must be printable");
    return result;
}
int integer_field(const QJsonObject& object, const char* field, int minimum, int maximum) {
    const auto value = object.value(QString::fromLatin1(field));
    const auto number = value.toInt(-1);
    require(value.isDouble() && value.toDouble() == double(number) && number >= minimum &&
                number <= maximum,
            "Invalid skin grid coordinate or dimension");
    return number;
}
QString color_field(const QJsonObject& object, const char* field) {
    const auto value = string_field(object, field, 7);
    require(value.size() == 7 && value[0] == QLatin1Char('#'), "Expected a #RRGGBB skin color");
    for (qsizetype i = 1; i < value.size(); ++i) {
        const auto ch = value[i];
        require((ch >= QLatin1Char('0') && ch <= QLatin1Char('9')) ||
                    (ch >= QLatin1Char('A') && ch <= QLatin1Char('F')) ||
                    (ch >= QLatin1Char('a') && ch <= QLatin1Char('f')),
                "Invalid skin color");
    }
    return value;
}
QString from_view(std::string_view text) {
    return QString::fromLatin1(text.data(), qsizetype(text.size()));
}
} // namespace

SkinDefinition parse_skin_json(const QByteArray& bytes, bool image_layout) {
    require(!bytes.isEmpty() && bytes.size() <= max_skin_bytes, "Invalid skin file size");
    QJsonParseError error;
    const auto document = QJsonDocument::fromJson(bytes, &error);
    require(error.error == QJsonParseError::NoError && document.isObject(), "Invalid skin JSON");
    const auto root = document.object();
    const int version = integer_field(root, "version", image_layout ? 4 : 1, image_layout ? 4 : 3);
    SkinDefinition skin;
    skin.physical = version >= 2;
    skin.refined = version >= 3;
    skin.display_bounds = skin.refined ? refined_lcd : face_lcd;
    skin.model = QStringLiteral("fx-9860GII");
    if (skin.refined) {
        skin.model = string_field(root, "model", 24);
        require(image_layout || skin.model == QStringLiteral("fx-9860GII") ||
                    skin.model == QStringLiteral("fx-9860GII SD"),
                "Unknown GII faceplate variant");
    }
    if (image_layout) {
        skin.canvas = QSize(integer_field(root, "width", 128, 2048),
                            integer_field(root, "height", 128, 2048));
        skin.keypad_top = integer_field(root, "keypad_top", 0, skin.canvas.height() - 20);
        const auto lcd = root.value(QStringLiteral("lcd")).toArray();
        require(lcd.size() == 4, "Invalid image LCD rectangle");
        std::array<int, 4> values{};
        for (qsizetype i = 0; i < lcd.size(); ++i) {
            const auto item = lcd.at(i);
            const int value = item.toInt(-1);
            require(item.isDouble() && item.toDouble() == double(value) && value >= 0 &&
                        value <= 2048,
                    "Invalid image LCD coordinate");
            values[std::size_t(i)] = value;
        }
        skin.display_bounds = QRect(values[0], values[1], values[2], values[3]);
        require(values[2] >= 128 && values[3] >= 64 && values[2] == 2 * values[3] &&
                    QRect(QPoint(0, 0), skin.canvas).contains(skin.display_bounds) &&
                    skin.display_bounds.bottom() < skin.keypad_top,
                "Image LCD must fit above keypad at 2:1 aspect ratio");
    }
    skin.name = string_field(root, "name", 64);
    skin.profile = string_field(root, "profile", 128);
    const auto bindings = key_bindings(skin.profile.toStdString());
    QSet<QString> remaining;
    for (const auto& binding : bindings)
        remaining.insert(from_view(binding.name));

    require(root.value(QStringLiteral("palette")).isObject(), "Skin palette missing");
    const auto palette = root.value(QStringLiteral("palette")).toObject();
    // Only validated color tokens may be interpolated into this fixed stylesheet.
    skin.stylesheet = QStringLiteral(R"qss(
        QFrame#calculator-body { background: @body@; border: 1px solid @edge@; border-radius: 15px; }
        QPushButton { color: @text@; background: @key@; border: 1px solid @edge@;
                      border-radius: 5px; padding: 5px; min-height: 23px; }
        QPushButton:hover { background: @hover@; }
        QPushButton:pressed { background: @pressed@; }
        QPushButton[keyRole="number"] { color: @number_text@; background: @number@; }
        QPushButton[keyRole="number"]:pressed { background: @number_pressed@; }
        QPushButton[keyRole="shift"] { color: @shift_text@; }
        QPushButton[keyRole="alpha"] { color: @alpha_text@; }
        QPushButton[keyRole="power"] { background: @power@; }
        QPushButton[keyRole="execute"] { background: @execute@; }
        QPushButton[keyRole="soft"] { background: @soft@; }
    )qss");
    constexpr std::array tokens{
        "body",   "edge",           "text",       "key",        "hover", "pressed", "number_text",
        "number", "number_pressed", "shift_text", "alpha_text", "power", "execute", "soft"};
    for (const auto* token : tokens)
        skin.stylesheet.replace(QStringLiteral("@%1@").arg(QString::fromLatin1(token)),
                                color_field(palette, token));
    skin.lcd_on = QColor(color_field(palette, "lcd_on")).rgb();
    skin.lcd_off = QColor(color_field(palette, "lcd_off")).rgb();
    skin.lcd_frame = QColor(color_field(palette, "lcd_frame")).rgb();
    require(skin.lcd_on != skin.lcd_off, "LCD colors must differ");

    if (skin.physical) {
        skin.shell = QColor(color_field(palette, "body"));
        skin.edge = QColor(color_field(palette, "edge"));
        skin.panel = QColor(color_field(palette, "panel"));
        skin.panel_ink = QColor(color_field(palette, "panel_ink"));
        skin.replay = QColor(color_field(palette, "replay"));
        skin.shift_ink = QColor(color_field(palette, "shift_ink"));
        skin.alpha_ink = QColor(color_field(palette, "alpha_ink"));
        skin.lower_shift_ink = QColor(color_field(palette, "lower_shift_ink"));
        skin.lower_alpha_ink = QColor(color_field(palette, "lower_alpha_ink"));
        skin.side_rail = skin.refined ? QColor(color_field(palette, "side_rail")) : skin.edge;
    }
    const auto groups = root.value(QStringLiteral("groups")).toArray();
    require(!groups.isEmpty() && groups.size() <= 8, "Invalid skin group count");
    skin.groups.reserve(std::size_t(groups.size()));
    int total_rows = 0;
    std::vector<QRect> occupied;
    QSet<QString> roles{QStringLiteral("function"), QStringLiteral("soft"),
                        QStringLiteral("number"),   QStringLiteral("shift"),
                        QStringLiteral("alpha"),    QStringLiteral("power"),
                        QStringLiteral("execute")};
    if (skin.physical)
        roles.insert(QStringLiteral("replay"));
    for (const auto& value : groups) {
        require(value.isObject(), "Skin group must be an object");
        const auto object = value.toObject();
        SkinGroup group;
        group.rows = integer_field(object, "rows", 1, 8);
        group.columns = integer_field(object, "columns", 1, 8);
        total_rows += group.rows;
        require(total_rows <= 12, "Skin exceeds keypad height limit");
        const auto keys = object.value(QStringLiteral("keys")).toArray();
        require(!keys.isEmpty() && keys.size() <= group.rows * group.columns,
                "Invalid skin key count");
        group.keys.reserve(std::size_t(keys.size()));
        QSet<int> used;
        for (const auto& item : keys) {
            require(item.isObject(), "Skin key must be an object");
            const auto key = item.toObject();
            SkinKey entry;
            entry.key = string_field(key, "key", 16);
            entry.label = string_field(key, "label", 12);
            entry.role = string_field(key, "role", 16);
            entry.row = integer_field(key, "row", 0, group.rows - 1);
            entry.column = integer_field(key, "column", 0, group.columns - 1);
            if (key.contains(QStringLiteral("legend")))
                entry.legend = string_field(key, "legend", 32);
            require(remaining.remove(entry.key), "Unknown or duplicate physical key in skin");
            require(roles.contains(entry.role), "Unknown skin key role");
            if (skin.physical) {
                const auto coordinates = key.value(QStringLiteral("rect")).toArray();
                require(coordinates.size() == 4, "Skin key needs four physical coordinates");
                std::array<int, 4> values{};
                for (qsizetype i = 0; i < coordinates.size(); ++i) {
                    const auto coordinate = coordinates.at(i);
                    const int number = coordinate.toInt(-1);
                    require(coordinate.isDouble() && coordinate.toDouble() == double(number) &&
                                number >= 0 && number <= (image_layout ? 2048 : face_height),
                            "Invalid physical key coordinate");
                    values[std::size_t(i)] = number;
                }
                entry.bounds = QRect(values[0], values[1], values[2], values[3]);
                const auto keypad = image_layout ? QRect(0, skin.keypad_top, skin.canvas.width(),
                                                         skin.canvas.height() - skin.keypad_top)
                                                 : (skin.refined ? QRect(38, 252, 244, 363)
                                                                 : QRect(16, 252, 288, 393));
                require(values[2] >= 20 && values[3] >= 18 && keypad.contains(entry.bounds),
                        "Physical key outside keypad");
                for (const auto& bounds : occupied)
                    require(!bounds.intersects(entry.bounds), "Overlapping physical skin keys");
                occupied.push_back(entry.bounds);
                if (key.contains(QStringLiteral("shift_legend")))
                    entry.shift_legend = string_field(key, "shift_legend", 16);
                if (key.contains(QStringLiteral("alpha_legend")))
                    entry.alpha_legend = string_field(key, "alpha_legend", 8);
                const bool direction =
                    entry.key == QStringLiteral("UP") || entry.key == QStringLiteral("DOWN") ||
                    entry.key == QStringLiteral("LEFT") || entry.key == QStringLiteral("RIGHT");
                require(direction == (entry.role == QStringLiteral("replay")),
                        "Replay role must match the directional keys");
                const auto pad = skin.refined ? refined_replay : face_replay;
                require(image_layout || (direction ? pad.contains(entry.bounds)
                                                   : !pad.intersects(entry.bounds)),
                        "Invalid replay pad geometry");
                const auto* fill = "key";
                const auto* ink = "text";
                if (entry.role == QStringLiteral("number")) {
                    fill = "number";
                    ink = "number_text";
                } else if (entry.role == QStringLiteral("shift")) {
                    fill = "shift_key";
                } else if (entry.role == QStringLiteral("alpha")) {
                    fill = "alpha_key";
                } else if (entry.role == QStringLiteral("soft")) {
                    fill = "soft";
                    ink = skin.refined ? "soft_ink" : "number_text";
                } else if (entry.role == QStringLiteral("power")) {
                    fill = "power";
                    ink = "number_text";
                } else if (entry.role == QStringLiteral("execute")) {
                    fill = "execute";
                    ink = "number_text";
                } else if (direction) {
                    fill = "replay";
                    ink = "replay_ink";
                }
                entry.fill = QColor(color_field(palette, fill));
                entry.ink = QColor(color_field(palette, ink));
            }
            const int cell = entry.row * group.columns + entry.column;
            require(!used.contains(cell), "Overlapping skin keys");
            used.insert(cell);
            group.keys.push_back(std::move(entry));
        }
        skin.groups.push_back(std::move(group));
    }
    require(remaining.isEmpty(), "Skin must contain every physical key");
    return skin;
}

SkinDefinition parse_skin(const QByteArray& bytes) {
    if (bytes.startsWith("PK\003\004"))
        return parse_skin_bundle(bytes);
    return parse_skin_json(bytes);
}

SkinDefinition load_skin(const QString& path) {
    // Original vector geometry shared by the visually matching GII/Graph 75
    // series; these are appearance-only presets, never CPU model switches.
    if (path.startsWith(QStringLiteral("builtin:variant/"))) {
        struct Variant {
            const char* id;
            const char* name;
            const char* model;
            const char* marking;
            bool sd;
        };
        constexpr Variant variants[] = {
            {"gii-sh3", "fx-9860GII 'SH3'", "fx-9860GII", "USB POWER GRAPHIC", false},
            {"gii-sd-sh3", "fx-9860GII SD 'SH3'", "fx-9860GII SD", "USB POWER GRAPHIC", true},
            {"graph75-sh3", "Graph 75 'SH3'", "GRAPH 75", "GRAPHIQUE USB", false},
            {"graph75-sh4", "Graph 75 'SH4'", "GRAPH 75", "GRAPHIQUE USB", false},
            {"graph75plus", "Graph 75+", "GRAPH 75+", "GRAPHIQUE USB 2", false},
            {"graph75pluse", "Graph 75+E", "GRAPH 75+E", "MODE EXAMEN", false},
        };
        const auto id = path.mid(16);
        for (const auto& variant : variants) {
            if (id == QString::fromLatin1(variant.id)) {
                auto result = load_skin(QString::fromLatin1(variant.sd ? sd_skin_path : default_skin_path));
                result.name = QString::fromLatin1(variant.name);
                result.model = QString::fromLatin1(variant.model);
                result.display_marking = QString::fromLatin1(variant.marking);
                return result;
            }
        }
        throw Fault("Unknown built-in appearance variant");
    }
    QFile file(path);
    require(file.open(QIODevice::ReadOnly) && file.size() > 0 && file.size() <= max_bundle_bytes,
            "Cannot read skin file");
    const auto bytes = file.read(max_bundle_bytes + 1);
    require(file.atEnd() && bytes.size() == file.size(), "Incomplete skin read");
    auto result = parse_skin(bytes);
    if (path == QString::fromLatin1(default_skin_path) || path == QString::fromLatin1(sd_skin_path))
        result.name += QStringLiteral(" 'SH4'");
    return result;
}
} // namespace emu98::desktop
