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
        return {"#46435d", "#222233", "#272536", "#d8d8d5", "#292938", "#302f40",
                "#afb0b4", "#b9bdc4", "#9da5b0", "#737db7", "#c6a04c", "#c65554"};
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
        s.canvas = {326, 674};
        s.display_bounds = {30, 68, 266, 133};
        s.keypad_top = 236;
        s.replay_bounds = {211, 301, 79, 75};
        row(36, 264, 43, 36, 23, {"F1", "F2", "F3", "F4", "F5", "F6"});
        row(36, 310, 43, 37, 23, {"SHIFT", "OPTN", "VARS", "MENU"});
        row(36, 345, 43, 37, 23, {"ALPHA", "SQUARE", "^", "EXIT"});
        row(35, 387, 43, 37, 25, {"XTT", "LOG", "LN", "SIN", "COS", "TAN"});
        row(35, 425, 43, 37, 25, {"FRAC", "FD", "(", ")", ",", "STORE"});
        row(35, 465, 51, 47, 32, {"7", "8", "9", "DEL", "AC/ON"});
        row(35, 508, 51, 47, 32, {"4", "5", "6", "*", "/"});
        row(35, 551, 51, 47, 32, {"1", "2", "3", "+", "-"});
        row(35, 594, 51, 47, 32, {"0", ".", "EXP", "NEG", "EXE"});
    } else {
        s.canvas = {320, 668};
        s.display_bounds = {38, 77, 244, 122};
        s.keypad_top = 238;
        s.replay_bounds = {207, 306, 80, 72};
        row(37, 254, 42, 32, 35, {"F1", "F2", "F3", "F4", "F5", "F6"});
        row(35, 315, 42, 36, 24, {"SHIFT", "OPTN", "VARS", "MENU"});
        row(35, 350, 42, 36, 24, {"ALPHA", "SQUARE", "^", "EXIT"});
        row(35, 389, 42, 36, 24, {"XTT", "LOG", "LN", "SIN", "COS", "TAN"});
        row(35, 425, 42, 36, 24, {"FRAC", "FD", "(", ")", ",", "STORE"});
        row(35, 466, 50, 45, 31, {"7", "8", "9", "DEL", "AC/ON"});
        row(35, 509, 50, 45, 31, {"4", "5", "6", "*", "/"});
        row(35, 552, 50, 45, 31, {"1", "2", "3", "+", "-"});
        row(35, 595, 50, 45, 31, {"0", ".", "EXP", "NEG", "EXE"});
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
