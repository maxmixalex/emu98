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
    pink,
    school,
    white,
    white_blue,
    classic,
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
     "GRAPHIC",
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
     Palette::pink,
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
     Palette::classic,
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
     "USB POWER GRAPHIC",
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
     Palette::pink,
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
     "GRAPH 35+USB",
     "GRAPHIQUE USB",
     HousingStyle::compact,
     Palette::navy,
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
     "GRAPHIC 2",
     HousingStyle::compact,
     Palette::teal,
     false,
     ""},
    {{"builtin:variant/9750-sh4", "fx-9750GII 'SH4'"},
     "fx-9750GII",
     "USB POWER GRAPHIC 2",
     HousingStyle::compact,
     Palette::navy,
     false,
     ""},
    {{"builtin:variant/9750-pink-sh4", "fx-9750GII 'SH4' (Pink)"},
     "fx-9750GII",
     "USB POWER GRAPHIC 2",
     HousingStyle::compact,
     Palette::pink,
     false,
     ""},
    {{"builtin:variant/9750-school-sh4", "fx-9750GII 'SH4' (School Property)"},
     "fx-9750GII",
     "USB POWER GRAPHIC 2",
     HousingStyle::compact,
     Palette::school,
     false,
     "SCHOOL PROPERTY"},
    {{"builtin:variant/9750-white-sh4", "fx-9750GII 'SH4' (White)"},
     "fx-9750GII",
     "USB POWER GRAPHIC 2",
     HousingStyle::compact,
     Palette::white,
     false,
     ""},
    {{"builtin:variant/gii-pink-sh4", "fx-9860GII 'SH4' (Pink)"},
     "fx-9860GII",
     "USB POWER GRAPHIC 2",
     HousingStyle::gii,
     Palette::pink,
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
     "GRAPHIQUE USB",
     HousingStyle::compact,
     Palette::white_blue,
     false,
     ""},
    {{"builtin:variant/graph35e-exam", "Graph 35+E \"Mode Exam\""},
     "GRAPH 35+E",
     "MODE EXAMEN",
     HousingStyle::compact,
     Palette::white_blue,
     false,
     ""},
    {{"builtin:variant/graph35usb-sh4", "Graph 35+USB 'SH4'"},
     "GRAPH 35+USB",
     "GRAPHIQUE USB 2",
     HousingStyle::compact,
     Palette::navy,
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
void recolor(SkinDefinition& s, Palette p) {
    if (p == Palette::silver)
        return;
    struct Colors {
        const char* shell;
        const char* edge;
        const char* panel;
        const char* rail;
        const char* numeric;
        const char* function;
    };
    Colors c{};
    switch (p) {
    case Palette::teal:
        c = {"#b9c9ca", "#425d64", "#236d77", "#357b85", "#22616b", "#17464e"};
        break;
    case Palette::navy:
        c = {"#b9c1ca", "#26384b", "#243a59", "#314969", "#eef0ec", "#253c57"};
        break;
    case Palette::pink:
        c = {"#d788a8", "#873c60", "#b65985", "#b53068", "#ece3e6", "#70334e"};
        break;
    case Palette::school:
        c = {"#eeeee5", "#846d28", "#3b3d3e", "#e3bf35", "#34383c", "#292d30"};
        break;
    case Palette::white:
        c = {"#f2f0ed", "#63547d", "#e3e1df", "#75618d", "#36333d", "#34313d"};
        break;
    case Palette::white_blue:
        c = {"#e8ebec", "#365681", "#d7dbdf", "#385e92", "#343a45", "#414c5b"};
        break;
    case Palette::classic:
        c = {"#344b71", "#23354e", "#263951", "#475e84", "#dedfe2", "#263954"};
        break;
    case Palette::classic_sd:
        c = {"#c3c7ce", "#293953", "#293d5f", "#435b87", "#e1e3e6", "#263954"};
        break;
    case Palette::slim:
        c = {"#c6cbd0", "#777f88", "#384353", "#9ca6af", "#e4e6e7", "#485362"};
        break;
    case Palette::silver:
        return;
    }
    auto color = [](const char* v) { return QColor(QString::fromLatin1(v)); };
    auto ink = [](const QColor& v) {
        return v.lightness() < 135 ? QColor(245, 245, 242) : QColor(28, 30, 34);
    };
    s.shell = color(c.shell);
    s.edge = color(c.edge);
    s.panel = color(c.panel);
    s.side_rail = color(c.rail);
    s.panel_ink = ink(s.panel);
    s.replay = color(c.function).lighter(125);
    s.shift_ink = s.panel.lightness() < 135 ? QColor(255, 206, 94) : QColor(132, 83, 0);
    s.alpha_ink = s.panel.lightness() < 135 ? QColor(250, 153, 172) : QColor(159, 27, 65);
    s.lower_shift_ink = s.shell.lightness() < 135 ? QColor(255, 206, 94) : QColor(132, 83, 0);
    s.lower_alpha_ink = s.shell.lightness() < 135 ? QColor(250, 153, 172) : QColor(159, 27, 65);
    for (auto& group : s.groups)
        for (auto& k : group.keys) {
            if (k.role == QStringLiteral("number"))
                k.fill = color(c.numeric);
            else if (k.role == QStringLiteral("replay"))
                k.fill = s.replay;
            else if (k.role == QStringLiteral("soft"))
                k.fill = s.panel.lighter(145);
            else if (k.role == QStringLiteral("power"))
                k.fill = QColor(133, 79, 72);
            else if (k.role == QStringLiteral("execute"))
                k.fill = color(c.numeric).darker(110);
            else
                k.fill = color(c.function);
            k.ink = ink(k.fill);
        }
}
void reshape(SkinDefinition& s) {
    if (s.housing == HousingStyle::gii)
        return;
    if (s.housing == HousingStyle::slim) {
        s.canvas = {570, 510};
        s.display_bounds = {105, 38, 360, 180};
        s.keypad_top = 264;
        s.replay_bounds = {42, 411, 86, 86};
        auto position = [&](const char* id, QRect bounds) {
            for (auto& group : s.groups)
                for (auto& k : group.keys)
                    if (k.key == QString::fromLatin1(id)) {
                        k.bounds = bounds;
                        return;
                    }
            throw Fault("Unknown Slim key");
        };
        auto row = [&](int x, int y, int step, int w, std::initializer_list<const char*> names) {
            for (const auto* id : names) {
                position(id, {x, y, w, 25});
                x += step;
            }
        };
        row(25, 280, 65, 56, {"MENU", "F1", "F2", "F3", "F4", "F5", "F6", "EXIT"});
        row(25, 320, 52, 46, {"XTT", "LOG", "LN", "SIN", "COS", "TAN", "FRAC", "FD", "(", ")"});
        row(25, 360, 58, 51, {"SHIFT", "SQUARE", ",", "STORE", "7", "8", "9", "DEL", "AC/ON"});
        row(25, 400, 58, 51, {"ALPHA", "^", "OPTN", "VARS", "4", "5", "6", "*", "/"});
        // Directional rocker is in the lower-left corner of the clamshell.
        s.replay_bounds = {40, 439, 72, 64};
        position("UP", {64, 439, 24, 20});
        position("LEFT", {40, 459, 24, 24});
        position("RIGHT", {88, 459, 24, 24});
        position("DOWN", {64, 483, 24, 20});
        row(257, 439, 58, 51, {"1", "2", "3", "+", "-"});
        row(257, 479, 58, 51, {"0", ".", "EXP", "NEG", "EXE"});
        return;
    }
    // Classic and entry-level models use the common key matrix in differently
    // proportioned housings, with wider key spacing than the later GII case.
    const bool classic = s.housing == HousingStyle::classic;
    s.canvas = classic ? QSize(334, 668) : QSize(310, 626);
    s.display_bounds = classic ? QRect(35, 75, 264, 132) : QRect(31, 73, 248, 124);
    s.keypad_top = classic ? 226 : 215;
    const auto map = [&](QRect r) {
        const int x = qRound(double(r.x() - 44) * (classic ? 1.08 : 1.06)) + (classic ? 38 : 29);
        const int y = qRound(double(r.y() - 258) * (classic ? 1.06 : 0.99)) + (classic ? 253 : 239);
        return QRect(x, y, r.width() + (classic ? 2 : 1), classic ? r.height() : r.height() - 1);
    };
    s.replay_bounds = map(refined_replay);
    // Map each rectangle's edges consistently; replay hit regions must not overlap.
    auto exact_map = [&](QRect r) {
        const auto start = map(QRect(r.x(), r.y(), 1, 1));
        const auto end = map(QRect(r.x() + r.width(), r.y() + r.height(), 1, 1));
        return QRect(start.x(), start.y(), end.x() - start.x(), end.y() - start.y());
    };
    s.replay_bounds = exact_map(refined_replay);
    for (auto& group : s.groups)
        for (auto& k : group.keys)
            k.bounds = exact_map(k.bounds);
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
                result.exam = result.display_marking == QStringLiteral("MODE EXAMEN") ||
                              result.name.contains(QStringLiteral("35+E"));
                recolor(result, variant.palette);
                reshape(result);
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
