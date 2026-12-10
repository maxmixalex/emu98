#include "skin.hpp"
#include "localization.hpp"
#include "skin_bundle.hpp"
#include "emu98/keymap.hpp"

#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSettings>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>

#include <algorithm>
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

namespace {
enum class Palette : std::uint8_t {
    silver,
    teal,
    navy,
    entry_pink,
    gii_pink,
    school,
    white,
    graph_white,
    exam_white,
    classic,
    classic_au,
    classic_sd,
    slim
};
struct Variant {
    BuiltinSkin info;
    const char* model;
    const char* marking;
    HousingStyle housing;
    Palette palette;
    bool sd;
    const char* bottom;
};
constexpr Variant variants[] = {
    {{"builtin:variant/7400-sh3", "fx-7400GII 'SH3'"},
     "fx-7400GII",
     "POWER GRAPHIC",
     HousingStyle::compact,
     Palette::teal,
     false,
     ""},
    {{"builtin:variant/9750-sh3", "fx-9750GII 'SH3'"},
     "fx-9750GII",
     "USB POWER GRAPHIC",
     HousingStyle::compact,
     Palette::navy,
     false,
     ""},
    {{"builtin:variant/9750-pink-sh3", "fx-9750GII 'SH3' (Pink)"},
     "fx-9750GII",
     "USB POWER GRAPHIC",
     HousingStyle::compact,
     Palette::entry_pink,
     false,
     ""},
    {{"builtin:variant/9750-school-sh3", "fx-9750GII 'SH3' (School Property)"},
     "fx-9750GII",
     "USB POWER GRAPHIC",
     HousingStyle::compact,
     Palette::school,
     false,
     "SCHOOL PROPERTY"},
    {{"builtin:variant/9750-white-sh3", "fx-9750GII 'SH3' (White)"},
     "fx-9750GII",
     "USB POWER GRAPHIC",
     HousingStyle::compact,
     Palette::white,
     false,
     ""},
    {{"builtin:variant/9860", "fx-9860G"},
     "fx-9860G",
     "USB POWER GRAPHIC",
     HousingStyle::classic,
     Palette::classic,
     false,
     ""},
    {{"builtin:variant/9860-au", "fx-9860G AU"},
     "fx-9860G AU",
     "USB POWER GRAPHIC",
     HousingStyle::classic,
     Palette::classic_au,
     false,
     ""},
    {{"builtin:variant/9860-auplus-sh3", "fx-9860G AU PLUS 'SH3'"},
     "fx-9860G AU PLUS",
     "USB POWER GRAPHIC",
     HousingStyle::gii,
     Palette::silver,
     false,
     ""},
    {{"builtin:variant/9860-sd", "fx-9860G SD"},
     "fx-9860G SD",
     "USB POWER GRAPHIC",
     HousingStyle::classic,
     Palette::classic_sd,
     true,
     ""},
    {{"builtin:variant/9860-slim", "fx-9860G Slim"},
     "fx-9860G Slim",
     "Graphing Calculator",
     HousingStyle::slim,
     Palette::slim,
     false,
     ""},
    {{"builtin:variant/gii-sh3", "fx-9860GII 'SH3'"},
     "fx-9860GII",
     "USB POWER GRAPHIC",
     HousingStyle::gii,
     Palette::silver,
     false,
     ""},
    {{"builtin:variant/gii-pink-sh3", "fx-9860GII 'SH3' (Pink)"},
     "fx-9860GII",
     "USB POWER GRAPHIC",
     HousingStyle::gii,
     Palette::gii_pink,
     false,
     ""},
    {{"builtin:variant/gii-sd-sh3", "fx-9860GII SD 'SH3'"},
     "fx-9860GII SD",
     "USB POWER GRAPHIC",
     HousingStyle::gii,
     Palette::silver,
     true,
     ""},
    {{"builtin:variant/graph25pro-sh3", "Graph 25+Pro 'SH3'"},
     "GRAPH 25+PRO",
     "GRAPHIQUE",
     HousingStyle::compact,
     Palette::teal,
     false,
     ""},
    {{"builtin:variant/graph35usb-sh3", "Graph 35+USB 'SH3'"},
     "GRAPH 35+",
     "GRAPHIQUE USB",
     HousingStyle::compact,
     Palette::graph_white,
     false,
     ""},
    {{"builtin:variant/graph75-sh3", "Graph 75 'SH3'"},
     "GRAPH 75",
     "GRAPHIQUE USB",
     HousingStyle::gii,
     Palette::silver,
     false,
     ""},
    {{"builtin:variant/graph85", "Graph 85"},
     "GRAPH 85",
     "GRAPHIQUE USB",
     HousingStyle::classic,
     Palette::classic,
     false,
     ""},
    {{"builtin:variant/graph85sd", "Graph 85SD"},
     "GRAPH 85 SD",
     "GRAPHIQUE USB",
     HousingStyle::classic,
     Palette::classic_sd,
     true,
     ""},
    {{"builtin:variant/graph95-sh3", "Graph 95 'SH3'"},
     "GRAPH 95",
     "GRAPHIQUE USB",
     HousingStyle::gii,
     Palette::silver,
     true,
     ""},
    {{"builtin:variant/7400-sh4", "fx-7400GII 'SH4'"},
     "fx-7400GII",
     "POWER GRAPHIC",
     HousingStyle::compact,
     Palette::teal,
     false,
     ""},
    {{"builtin:variant/9750-sh4", "fx-9750GII 'SH4'"},
     "fx-9750GII",
     "USB POWER GRAPHIC",
     HousingStyle::compact,
     Palette::navy,
     false,
     ""},
    {{"builtin:variant/9750-pink-sh4", "fx-9750GII 'SH4' (Pink)"},
     "fx-9750GII",
     "USB POWER GRAPHIC",
     HousingStyle::compact,
     Palette::entry_pink,
     false,
     ""},
    {{"builtin:variant/9750-school-sh4", "fx-9750GII 'SH4' (School Property)"},
     "fx-9750GII",
     "USB POWER GRAPHIC",
     HousingStyle::compact,
     Palette::school,
     false,
     "SCHOOL PROPERTY"},
    {{"builtin:variant/9750-white-sh4", "fx-9750GII 'SH4' (White)"},
     "fx-9750GII",
     "USB POWER GRAPHIC",
     HousingStyle::compact,
     Palette::white,
     false,
     ""},
    {{"builtin:variant/gii-pink-sh4", "fx-9860GII 'SH4' (Pink)"},
     "fx-9860GII",
     "USB POWER GRAPHIC 2",
     HousingStyle::gii,
     Palette::gii_pink,
     false,
     ""},
    {{"builtin:variant/graph25e", "Graph 25+E"},
     "GRAPH 25+E",
     "MODE EXAMEN",
     HousingStyle::compact,
     Palette::teal,
     false,
     ""},
    {{"builtin:variant/graph35e", "Graph 35+E"},
     "GRAPH 35+E",
     "MODE EXAMEN",
     HousingStyle::compact,
     Palette::exam_white,
     false,
     ""},
    {{"builtin:variant/graph35e-exam", "Graph 35+E \"Mode Exam\""},
     "GRAPH 35+E",
     "MODE EXAMEN",
     HousingStyle::compact,
     Palette::exam_white,
     false,
     ""},
    {{"builtin:variant/graph35usb-sh4", "Graph 35+USB 'SH4'"},
     "GRAPH 35+",
     "GRAPHIQUE USB",
     HousingStyle::compact,
     Palette::graph_white,
     false,
     ""},
    {{"builtin:variant/graph75-sh4", "Graph 75 'SH4'"},
     "GRAPH 75",
     "GRAPHIQUE USB 2",
     HousingStyle::gii,
     Palette::silver,
     false,
     ""},
    {{"builtin:variant/graph75plus", "Graph 75+"},
     "GRAPH 75+",
     "GRAPHIQUE USB 2",
     HousingStyle::gii,
     Palette::silver,
     false,
     ""},
    {{"builtin:variant/graph75pluse", "Graph 75+E"},
     "GRAPH 75+E",
     "MODE EXAMEN",
     HousingStyle::gii,
     Palette::silver,
     false,
     ""},
    {{"builtin:variant/graph95-sh4", "Graph 95 'SH4'"},
     "GRAPH 95",
     "GRAPHIQUE USB 2",
     HousingStyle::gii,
     Palette::silver,
     true,
     ""},
};

// The face, bezel, rails and keycap finishes are independent. In particular,
// the entry-level range does not have a GII-style dark upper keyboard insert.
struct Finish {
    const char* face;
    const char* rail;
    const char* bezel;
    const char* hood;
    const char* function;
    const char* number;
    const char* soft;
    const char* rocker;
    const char* power;
    const char* execute;
    const char* shift;
    const char* alpha;
};
Finish finish(Palette p) {
    switch (p) {
    case Palette::teal:
        return {"#058bab", "#d4d6d7", "#05647c", "#058bab", "#096d88", "#087992",
                "#c5c9ce", "#c2c6cc", "#a0a7ae", "#555ba3", "#c8a04c", "#c75229"};
    case Palette::navy:
        return {"#222d4e", "#c5c6cc", "#172138", "#222d4e", "#22304e", "#f1f0e9",
                "#b7b9be", "#b9bdc7", "#9da6b1", "#7885bb", "#c29c48", "#c4542f"};
    case Palette::entry_pink:
        return {"#cb4388", "#9b275f", "#95305d", "#cb4388", "#704453", "#f3e9e6",
                "#d1c8c7", "#e3d9d9", "#59609f", "#646cad", "#cfa348", "#a23861"};
    case Palette::gii_pink:
        return {"#be5576", "#8b3b59", "#28262d", "#be5576", "#343239", "#f0eae1",
                "#4c4b50", "#525257", "#b2b1ad", "#77a1be", "#423b3b", "#45383e"};
    case Palette::school:
        return {"#f2f0e9", "#e5b52b", "#c7c8c5", "#f2f0e9", "#30323a", "#353841",
                "#a9a9ad", "#969aa1", "#777e8d", "#536bb0", "#c5a13b", "#c75831"};
    case Palette::white:
        return {"#eeedeb", "#514365", "#bcbdbb", "#eeedeb", "#303039", "#303039",
                "#9b9ca3", "#8c8f9a", "#717780", "#5958a0", "#c3a044", "#c4532b"};
    case Palette::graph_white:
        return {"#eee9df", "#14849b", "#c5c2b9", "#eee9df", "#2b3039", "#292d35",
                "#a9a8a6", "#96989c", "#74777d", "#4969a4", "#c59c43", "#c8542c"};
    case Palette::exam_white:
        return {"#f0f0eb", "#287d91", "#c3c8c8", "#f0f0eb", "#32343b", "#33363e",
                "#a5a5aa", "#9699a0", "#737981", "#5055a3", "#c29d3c", "#c2572b"};
    case Palette::classic:
        return {"#24445b", "#15232f", "#16252d", "#d8d8d5", "#183246", "#1e394e",
                "#afb0b4", "#b0b9c4", "#9da5b0", "#315c91", "#c6a04c", "#c65554"};
    case Palette::classic_au:
        return {"#424c5b", "#283240", "#252b31", "#d8d8d5", "#272e38", "#29313d",
                "#afb0b4", "#b9bdc4", "#9da5b0", "#737db7", "#c6a04c", "#c65554"};
    case Palette::classic_sd:
        return {"#d2d4d7", "#252c4d", "#222a48", "#cdd0d4", "#29334c", "#2d3750",
                "#a8abb3", "#aeb4c2", "#999da7", "#52549a", "#c2a04a", "#c75d72"};
    case Palette::slim:
        return {"#c9cbd0", "#323557", "#9299a2", "#c9ccd1", "#263044", "#242e44",
                "#9fa4ad", "#a4a8ae", "#7f8795", "#535ba0", "#c4a24e", "#c35c65"};
    case Palette::silver:
        break;
    }
    throw Fault("Unknown faceplate finish");
}
QColor color(const char* value) {
    return QColor(QString::fromLatin1(value));
}
QColor contrasting_ink(const QColor& v) {
    return v.lightness() < 150 ? QColor(245, 245, 240) : QColor(32, 34, 38);
}
void recolor(SkinDefinition& s, Palette palette) {
    if (palette == Palette::silver)
        return;
    const auto f = finish(palette);
    s.shell = color(f.face);
    s.edge = color(f.rail).darker(140);
    s.panel = color(f.bezel);
    s.hood = color(f.hood);
    s.side_rail = color(f.rail);
    s.panel_ink = contrasting_ink(s.panel);
    s.replay = color(f.rocker);
    const auto legend_inks = [](const QColor& background) {
        if (background.lightness() < 135)
            return std::pair{QColor(231, 192, 108), QColor(238, 139, 150)};
        return std::pair{QColor(140, 102, 29), QColor(165, 64, 79)};
    };
    const auto upper = legend_inks(s.housing == HousingStyle::gii ? s.panel : s.shell);
    const auto lower = legend_inks(s.shell);
    s.shift_ink = upper.first;
    s.alpha_ink = upper.second;
    s.lower_shift_ink = lower.first;
    s.lower_alpha_ink = lower.second;
    s.lcd_frame = s.panel.darker(145).rgb();
    for (auto& group : s.groups) {
        for (auto& k : group.keys) {
            const auto role = k.role;
            const char* cap = f.function;
            if (role == QStringLiteral("number"))
                cap = f.number;
            else if (role == QStringLiteral("soft"))
                cap = f.soft;
            else if (role == QStringLiteral("replay"))
                cap = f.rocker;
            else if (role == QStringLiteral("shift"))
                cap = f.shift;
            else if (role == QStringLiteral("alpha"))
                cap = f.alpha;
            else if (role == QStringLiteral("power") || k.key == QStringLiteral("MENU"))
                cap = f.power;
            else if (role == QStringLiteral("execute"))
                cap = f.execute;
            k.fill = color(cap);
            k.ink = contrasting_ink(k.fill);
            if (role == QStringLiteral("soft") || role == QStringLiteral("power") ||
                role == QStringLiteral("execute") || role == QStringLiteral("shift") ||
                role == QStringLiteral("alpha") || k.key == QStringLiteral("MENU"))
                k.ink = QColor(250, 249, 246);
            if (role == QStringLiteral("replay"))
                k.ink = s.replay.lightness() < 135 ? QColor(210, 209, 205) : s.replay.darker(175);
            if (palette == Palette::gii_pink && role == QStringLiteral("shift"))
                k.ink = QColor(224, 182, 91);
            if (palette == Palette::gii_pink && role == QStringLiteral("alpha"))
                k.ink = QColor(230, 139, 151);
        }
    }
}
// Coordinate tables derived from frontal views of the three distinct case
// families. Do not rescale the GII key matrix: the physical row heights,
// key spacing, LCD pocket and rocker placement differ between housings.
void reshape(SkinDefinition& s) {
    if (s.housing == HousingStyle::gii)
        return;
    const auto position = [&](const char* id, QRect bounds) {
        for (auto& group : s.groups) {
            for (auto& k : group.keys) {
                if (k.key == QString::fromLatin1(id)) {
                    k.bounds = bounds;
                    return;
                }
            }
        }
        throw Fault("Unknown faceplate key");
    };
    const auto row = [&](int x, int y, int step, int w, int h,
                         std::initializer_list<const char*> names) {
        for (const auto* id : names) {
            position(id, {x, y, w, h});
            x += step;
        }
    };
    if (s.housing == HousingStyle::slim) {
        // 122-mm-wide clamshell, viewed with both halves in the same plane.
        // There is a full hinge, a separate raised LCD lid and a wider base.
        s.canvas = {400, 548};
        s.display_bounds = {68, 57, 264, 132};
        s.keypad_top = 289;
        s.replay_bounds = {21, 455, 109, 72};
        position("MENU", {17, 314, 38, 22});
        row(65, 314, 44, 38, 22, {"F1", "F2", "F3", "F4", "F5", "F6"});
        position("EXIT", {343, 314, 39, 22});
        row(17, 347, 36, 32, 22, {"XTT", "LOG", "LN", "SIN", "COS", "TAN", "FRAC", "FD", "(", ")"});
        row(17, 379, 40, 35, 26, {"SHIFT", "SQUARE", ",", "STORE"});
        row(184, 377, 40, 38, 29, {"7", "8", "9", "DEL", "AC/ON"});
        row(17, 414, 40, 35, 25, {"ALPHA", "^", "OPTN", "VARS"});
        row(184, 414, 40, 38, 29, {"4", "5", "6", "*", "/"});
        row(184, 451, 40, 38, 29, {"1", "2", "3", "+", "-"});
        row(184, 488, 40, 38, 29, {"0", ".", "EXP", "NEG", "EXE"});
        position("UP", {55, 455, 41, 21});
        position("LEFT", {21, 477, 33, 27});
        position("RIGHT", {97, 477, 33, 27});
        position("DOWN", {55, 505, 41, 22});
        return;
    }
    const bool classic = s.housing == HousingStyle::classic;
    if (classic) {
        s.canvas = {326, 662};
        s.display_bounds = {29, 65, 268, 134};
        s.keypad_top = 250;
        s.replay_bounds = {210, 300, 80, 71};
        row(35, 275, 42, 38, 21, {"F1", "F2", "F3", "F4", "F5", "F6"});
        row(34, 313, 42, 38, 21, {"SHIFT", "OPTN", "VARS", "MENU"});
        row(34, 348, 42, 38, 21, {"ALPHA", "SQUARE", "^", "EXIT"});
        row(34, 384, 42, 38, 24, {"XTT", "LOG", "LN", "SIN", "COS", "TAN"});
        row(34, 422, 42, 38, 24, {"FRAC", "FD", "(", ")", ",", "STORE"});
        row(35, 461, 50, 46, 30, {"7", "8", "9", "DEL", "AC/ON"});
        row(35, 503, 50, 46, 30, {"4", "5", "6", "*", "/"});
        row(35, 545, 50, 46, 30, {"1", "2", "3", "+", "-"});
        row(35, 587, 50, 46, 30, {"0", ".", "EXP", "NEG", "EXE"});
    } else {
        s.canvas = {320, 660};
        s.display_bounds = {43, 66, 234, 117};
        s.keypad_top = 235;
        s.replay_bounds = {205, 300, 79, 69};
        // Measured centres from the entry-level front view. The first four
        // scientific buttons end well before the standalone replay pad.
        row(39, 248, 42, 30, 34, {"F1", "F2", "F3", "F4", "F5", "F6"});
        row(34, 308, 42, 36, 23, {"SHIFT", "OPTN", "VARS", "MENU"});
        row(34, 344, 42, 36, 23, {"ALPHA", "SQUARE", "^", "EXIT"});
        row(34, 379, 42, 36, 24, {"XTT", "LOG", "LN", "SIN", "COS", "TAN"});
        row(34, 415, 42, 36, 24, {"FRAC", "FD", "(", ")", ",", "STORE"});
        row(34, 456, 50, 45, 30, {"7", "8", "9", "DEL", "AC/ON"});
        row(34, 498, 50, 45, 30, {"4", "5", "6", "*", "/"});
        row(34, 540, 50, 45, 30, {"1", "2", "3", "+", "-"});
        row(34, 582, 50, 45, 30, {"0", ".", "EXP", "NEG", "EXE"});
    }
    const auto pad = s.replay_bounds;
    const int middle = pad.x() + pad.width() / 2;
    position("UP", {middle - 16, pad.y() + 1, 32, 24});
    position("LEFT", {pad.x(), pad.y() + 25, middle - 16 - pad.x(), pad.height() - 50});
    position("RIGHT", {middle + 16, pad.y() + 25, pad.right() - middle - 15, pad.height() - 50});
    position("DOWN", {middle - 16, pad.bottom() - 23, 32, 24});
}
void printed_legends(SkinDefinition& s) {
    const bool french = s.model.startsWith(QStringLiteral("GRAPH"));
    const bool entry = s.housing == HousingStyle::compact;
    const bool entry_basic =
        s.model == QStringLiteral("fx-7400GII") || s.model.startsWith(QStringLiteral("GRAPH 25"));
    const bool french_35 = s.model.startsWith(QStringLiteral("GRAPH 35"));
    for (auto& group : s.groups) {
        for (auto& k : group.keys) {
            if (k.key == QStringLiteral("OPTN") && s.housing != HousingStyle::gii)
                k.shift_legend.clear();
            if (k.key == QStringLiteral("EXP") && french)
                k.label = QStringLiteral("×10ˣ");
            // The 7400/25+ entry models do not have the Mat secondary function.
            if (entry_basic && k.key == QStringLiteral("2"))
                k.shift_legend.clear();
            // French 35+ fascia uses a stacked fraction pictogram and the
            // French abbreviations Asn/Acs/Atn instead of sin^-1 etc.
            if (french_35 && k.key == QStringLiteral("FRAC"))
                k.label = QStringLiteral("□/□");
            if (french && entry) {
                if (k.key == QStringLiteral("SIN"))
                    k.shift_legend = QStringLiteral("Asn");
                else if (k.key == QStringLiteral("COS"))
                    k.shift_legend = QStringLiteral("Acs");
                else if (k.key == QStringLiteral("TAN"))
                    k.shift_legend = QStringLiteral("Atn");
            } else if (s.housing != HousingStyle::gii && k.key == QStringLiteral("DEL")) {
                k.alpha_legend.clear();
            }
        }
    }
}
} // namespace
std::span<const BuiltinSkin> builtin_skins() {
    static const auto catalog = [] {
        std::array<BuiltinSkin, std::size(variants) + 2> result{};
        result[0] = {default_skin_path, "fx-9860GII 'SH4'"};
        result[1] = {sd_skin_path, "fx-9860GII SD 'SH4'"};
        for (std::size_t i = 0; i < std::size(variants); ++i)
            result[i + 2] = variants[i].info;
        return result;
    }();
    return catalog;
}
namespace {
QString variant_path(const char* name) {
    return QStringLiteral("builtin:variant/") + QString::fromLatin1(name);
}
QString canonical_model(QString name) {
    name = name.toLower();
    name.remove(QRegularExpression(QStringLiteral("[^a-z0-9+]+")));
    return name;
}
QString filename_skin(const QString& source) {
    // Filename hints are useful for full dumps whose boot/OS IDs are shared.
    // Compare longest names first (e.g. Graph 75+E before Graph 75+), with
    // explicit cosmetics and CPU suffixes only if the filename contains them.
    const auto name = canonical_model(QFileInfo(source).completeBaseName());
    struct Alias {
        const char* model;
        const char* sh4;
        const char* sh3;
    };
    static constexpr Alias aliases[] = {
        {"fx9860giisd", sd_skin_path, "builtin:variant/gii-sd-sh3"},
        {"fx9860gauplus", "builtin:variant/9860-auplus-sh3", "builtin:variant/9860-auplus-sh3"},
        {"fx9860gslim", "builtin:variant/9860-slim", "builtin:variant/9860-slim"},
        {"fx9860gsd", "builtin:variant/9860-sd", "builtin:variant/9860-sd"},
        {"fx9860gau", "builtin:variant/9860-au", "builtin:variant/9860-au"},
        {"graph35+e", "builtin:variant/graph35e", "builtin:variant/graph35e"},
        {"graph35+usb", "builtin:variant/graph35usb-sh4", "builtin:variant/graph35usb-sh3"},
        {"graph25+pro", "builtin:variant/graph25pro-sh3", "builtin:variant/graph25pro-sh3"},
        {"graph25+e", "builtin:variant/graph25e", "builtin:variant/graph25e"},
        {"graph75+e", "builtin:variant/graph75pluse", "builtin:variant/graph75pluse"},
        {"graph75+", "builtin:variant/graph75plus", "builtin:variant/graph75plus"},
        {"graph85sd", "builtin:variant/graph85sd", "builtin:variant/graph85sd"},
        {"graph95", "builtin:variant/graph95-sh4", "builtin:variant/graph95-sh3"},
        {"graph85", "builtin:variant/graph85", "builtin:variant/graph85"},
        {"graph75", "builtin:variant/graph75-sh4", "builtin:variant/graph75-sh3"},
        {"fx7400gii", "builtin:variant/7400-sh4", "builtin:variant/7400-sh3"},
        {"fx9750gii", "builtin:variant/9750-sh4", "builtin:variant/9750-sh3"},
        {"fx9860gii", default_skin_path, "builtin:variant/gii-sh3"},
        {"fx9860g", "builtin:variant/9860", "builtin:variant/9860"},
    };
    const bool sh3 = name.contains(QStringLiteral("sh3"));
    for (const auto& alias : aliases) {
        if (!name.contains(QString::fromLatin1(alias.model)))
            continue;
        if (std::string_view(alias.model) == "fx9750gii") {
            QString special = QStringLiteral("builtin:variant/9750-");
            if (name.contains(QStringLiteral("schoolproperty")))
                special += QStringLiteral("school-");
            else if (name.contains(QStringLiteral("pink")))
                special += QStringLiteral("pink-");
            else if (name.contains(QStringLiteral("white")))
                special += QStringLiteral("white-");
            else
                return QString::fromLatin1(sh3 ? alias.sh3 : alias.sh4);
            return special + (sh3 ? QStringLiteral("sh3") : QStringLiteral("sh4"));
        }
        if (std::string_view(alias.model) == "fx9860gii" && name.contains(QStringLiteral("pink")))
            return variant_path(sh3 ? "gii-pink-sh3" : "gii-pink-sh4");
        if (std::string_view(alias.model) == "graph35+e" &&
            (name.contains(QStringLiteral("modeexam")) ||
             name.contains(QStringLiteral("modeexamen"))))
            return variant_path("graph35e-exam");
        return QString::fromLatin1(sh3 ? alias.sh3 : alias.sh4);
    }
    return {};
}
} // namespace
namespace {
bool acquired_family_valid(std::string_view id) {
    return id == "Gy362007" || id == "Gy36200F" || id == "Gy363007" || id == "Gy36300F";
}
bool digest_valid(std::string_view digest) {
    return digest.size() == 64 && std::ranges::all_of(digest, [](char c) {
               return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
           });
}
QString family_settings_key(std::string_view digest) {
    return QStringLiteral("skins/acquired/") +
           QString::fromLatin1(digest.data(), qsizetype(digest.size()));
}
} // namespace
void remember_acquired_rom_family(std::string_view digest, std::string_view family) {
    if (digest_valid(digest) && acquired_family_valid(family)) {
        QSettings settings;
        settings.setValue(family_settings_key(digest),
                          QString::fromLatin1(family.data(), qsizetype(family.size())));
    }
}
std::string acquired_rom_family(std::string_view digest) {
    if (!digest_valid(digest))
        return {};
    const QSettings settings;
    auto family = settings.value(family_settings_key(digest)).toString().toStdString();
    return acquired_family_valid(family) ? family : std::string{};
}
SkinMatch match_rom_skin(const RomIdentity& identity, const QString& source,
                         std::string_view acquired_family) {
    const bool acquired = acquired_family_valid(acquired_family);
    const std::string_view os =
        acquired ? acquired_family : std::string_view(identity.os_hardware_id);
    const auto evidence =
        acquired ? SkinMatchEvidence::acquired_family : SkinMatchEvidence::device_family;
    const bool french = identity.region == RomRegion::france;
    const bool australian = identity.region == RomRegion::australia;
    const auto choose = [](const char* path, SkinMatchEvidence basis) {
        return SkinMatch{QString::fromLatin1(path), basis};
    };
    // Device-mode records, when present in immutable firmware, take precedence
    // over filename guesses. These still identify a family, not colour or SD.
    if (os == "Gy362006" || os == "Gy362007" || os == "Gy36200F") {
        if (os == "Gy36200F")
            return {variant_path("graph35e"), evidence};
        const bool old = os.ends_with("006");
        return {variant_path(french ? (old ? "graph35usb-sh3" : "graph35usb-sh4")
                                    : (old ? "9750-sh3" : "9750-sh4")),
                evidence};
    }
    if (os == "Gy363006" || os == "Gy363007" || os == "Gy36300F") {
        if (os == "Gy36300F")
            return {variant_path("graph75pluse"), evidence};
        const bool old = os.ends_with("006");
        if (french)
            return {variant_path(old ? "graph75-sh3" : "graph75-sh4"), evidence};
        if (australian && old)
            return {variant_path("9860-auplus-sh3"), evidence};
        return choose(old ? "builtin:variant/gii-sh3" : default_skin_path, evidence);
    }
    // Shared bootcodes and cross-flashed ROMs are ambiguous. An explicit
    // retail model in the filename is a hint, not a device assertion.
    if (const auto named = filename_skin(source); !named.isEmpty())
        return {named, SkinMatchEvidence::filename};
    const std::string_view family = os.empty() ? std::string_view(identity.boot_hardware_id) : os;
    if (family.starts_with("Gy490"))
        return {variant_path(french ? "graph25pro-sh3" : "7400-sh4"),
                SkinMatchEvidence::firmware_family};
    if (family.starts_with("Gy362"))
        return {variant_path(french ? "graph35usb-sh4" : "9750-sh4"),
                SkinMatchEvidence::firmware_family};
    if (family.starts_with("Gy363")) {
        // Boot dates before 2009 provide a conservative first-generation hint.
        const bool classic =
            !identity.boot_date.empty() && identity.boot_date.substr(0, 4) < "2009";
        if (classic)
            return {variant_path(french       ? "graph85"
                                 : australian ? "9860-au"
                                              : "9860"),
                    SkinMatchEvidence::firmware_family};
        if (french)
            return {variant_path("graph75-sh4"), SkinMatchEvidence::firmware_family};
        return choose(default_skin_path, SkinMatchEvidence::firmware_family);
    }
    return choose(default_skin_path, SkinMatchEvidence::fallback);
}
QString skin_match_reason(SkinMatchEvidence evidence) {
    switch (evidence) {
    case SkinMatchEvidence::acquired_family:
        return ui("DataTrans family (estimated)");
    case SkinMatchEvidence::device_family:
        return ui("Device family (estimated)");
    case SkinMatchEvidence::firmware_family:
        return ui("Firmware family (estimated)");
    case SkinMatchEvidence::filename:
        return ui("Filename hint (unverified)");
    default:
        return ui("Unknown model; default skin");
    }
}
SkinDefinition load_skin(const QString& path) {
    if (path.startsWith(QStringLiteral("builtin:variant/"))) {
        for (const auto& variant : variants) {
            if (path == QString::fromLatin1(variant.info.path)) {
                auto result =
                    load_skin(QString::fromLatin1(variant.sd ? sd_skin_path : default_skin_path));
                result.name = QString::fromLatin1(variant.info.name);
                result.model = QString::fromLatin1(variant.model);
                result.display_marking = QString::fromLatin1(variant.marking);
                result.bottom_marking = QString::fromLatin1(variant.bottom);
                result.housing = variant.housing;
                result.exam = result.display_marking == QStringLiteral("MODE EXAMEN");
                result.exam_top = path == QStringLiteral("builtin:variant/graph35e-exam");
                recolor(result, variant.palette);
                reshape(result);
                printed_legends(result);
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
