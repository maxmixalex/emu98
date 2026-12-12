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
    {{"builtin:variant/7400-sh3", "fx-7400GII 'SH3'", CpuArchitecture::sh3, "fx-7400GII", ""},
     "fx-7400GII",
     "POWER GRAPHIC",
     HousingStyle::compact,
     Palette::teal,
     false,
     ""},
    {{"builtin:variant/9750-sh3", "fx-9750GII 'SH3'", CpuArchitecture::sh3, "fx-9750GII", "Navy"},
     "fx-9750GII",
     "USB POWER GRAPHIC",
     HousingStyle::compact,
     Palette::navy,
     false,
     ""},
    {{"builtin:variant/9750-pink-sh3", "fx-9750GII 'SH3' (Pink)", CpuArchitecture::sh3,
      "fx-9750GII", "Pink"},
     "fx-9750GII",
     "USB POWER GRAPHIC",
     HousingStyle::compact,
     Palette::entry_pink,
     false,
     ""},
    {{"builtin:variant/9750-school-sh3", "fx-9750GII 'SH3' (School Property)", CpuArchitecture::sh3,
      "fx-9750GII", "School Property"},
     "fx-9750GII",
     "USB POWER GRAPHIC",
     HousingStyle::compact,
     Palette::school,
     false,
     "SCHOOL PROPERTY"},
    {{"builtin:variant/9750-white-sh3", "fx-9750GII 'SH3' (White)", CpuArchitecture::sh3,
      "fx-9750GII", "White"},
     "fx-9750GII",
     "USB POWER GRAPHIC",
     HousingStyle::compact,
     Palette::white,
     false,
     ""},
    {{"builtin:variant/9860", "fx-9860G", CpuArchitecture::sh3, "fx-9860G", ""},
     "fx-9860G",
     "USB POWER GRAPHIC",
     HousingStyle::classic,
     Palette::classic,
     false,
     ""},
    {{"builtin:variant/9860-au", "fx-9860G AU", CpuArchitecture::sh3, "fx-9860G AU", ""},
     "fx-9860G AU",
     "USB POWER GRAPHIC",
     HousingStyle::classic,
     Palette::classic_au,
     false,
     ""},
    {{"builtin:variant/9860-auplus-sh3", "fx-9860G AU PLUS 'SH3'", CpuArchitecture::sh3,
      "fx-9860G AU PLUS", ""},
     "fx-9860G AU PLUS",
     "USB POWER GRAPHIC",
     HousingStyle::gii,
     Palette::silver,
     false,
     ""},
    {{"builtin:variant/9860-sd", "fx-9860G SD", CpuArchitecture::sh3, "fx-9860G SD", ""},
     "fx-9860G SD",
     "USB POWER GRAPHIC",
     HousingStyle::classic,
     Palette::classic_sd,
     true,
     ""},
    {{"builtin:variant/9860-slim", "fx-9860G Slim", CpuArchitecture::sh3, "fx-9860G Slim", ""},
     "fx-9860G Slim",
     "Graphing Calculator",
     HousingStyle::slim,
     Palette::slim,
     false,
     ""},
    {{"builtin:variant/gii-sh3", "fx-9860GII 'SH3'", CpuArchitecture::sh3, "fx-9860GII", "Silver"},
     "fx-9860GII",
     "USB POWER GRAPHIC",
     HousingStyle::gii,
     Palette::silver,
     false,
     ""},
    {{"builtin:variant/gii-pink-sh3", "fx-9860GII 'SH3' (Pink)", CpuArchitecture::sh3, "fx-9860GII",
      "Pink"},
     "fx-9860GII",
     "USB POWER GRAPHIC",
     HousingStyle::gii,
     Palette::gii_pink,
     false,
     ""},
    {{"builtin:variant/gii-sd-sh3", "fx-9860GII SD 'SH3'", CpuArchitecture::sh3, "fx-9860GII SD",
      ""},
     "fx-9860GII SD",
     "USB POWER GRAPHIC",
     HousingStyle::gii,
     Palette::silver,
     true,
     ""},
    {{"builtin:variant/graph25pro-sh3", "Graph 25+Pro 'SH3'", CpuArchitecture::sh3, "Graph 25+Pro",
      ""},
     "GRAPH 25+PRO",
     "GRAPHIQUE",
     HousingStyle::compact,
     Palette::teal,
     false,
     ""},
    {{"builtin:variant/graph35usb-sh3", "Graph 35+USB 'SH3'", CpuArchitecture::sh3, "Graph 35+USB",
      ""},
     "GRAPH 35+",
     "GRAPHIQUE USB",
     HousingStyle::compact,
     Palette::graph_white,
     false,
     ""},
    {{"builtin:variant/graph75-sh3", "Graph 75 'SH3'", CpuArchitecture::sh3, "Graph 75", ""},
     "GRAPH 75",
     "GRAPHIQUE USB",
     HousingStyle::gii,
     Palette::silver,
     false,
     ""},
    {{"builtin:variant/graph85", "Graph 85", CpuArchitecture::sh3, "Graph 85", ""},
     "GRAPH 85",
     "GRAPHIQUE USB",
     HousingStyle::classic,
     Palette::classic,
     false,
     ""},
    {{"builtin:variant/graph85sd", "Graph 85SD", CpuArchitecture::sh3, "Graph 85SD", ""},
     "GRAPH 85 SD",
     "GRAPHIQUE USB",
     HousingStyle::classic,
     Palette::classic_sd,
     true,
     ""},
    {{"builtin:variant/graph95-sh3", "Graph 95 'SH3'", CpuArchitecture::sh3, "Graph 95", ""},
     "GRAPH 95",
     "GRAPHIQUE USB",
     HousingStyle::gii,
     Palette::silver,
     true,
     ""},
    {{"builtin:variant/7400-sh4", "fx-7400GII 'SH4'", CpuArchitecture::sh4a, "fx-7400GII", ""},
     "fx-7400GII",
     "POWER GRAPHIC",
     HousingStyle::compact,
     Palette::teal,
     false,
     ""},
    {{"builtin:variant/9750-sh4", "fx-9750GII 'SH4'", CpuArchitecture::sh4a, "fx-9750GII", "Navy"},
     "fx-9750GII",
     "USB POWER GRAPHIC",
     HousingStyle::compact,
     Palette::navy,
     false,
     ""},
    {{"builtin:variant/9750-pink-sh4", "fx-9750GII 'SH4' (Pink)", CpuArchitecture::sh4a,
      "fx-9750GII", "Pink"},
     "fx-9750GII",
     "USB POWER GRAPHIC",
     HousingStyle::compact,
     Palette::entry_pink,
     false,
     ""},
    {{"builtin:variant/9750-school-sh4", "fx-9750GII 'SH4' (School Property)",
      CpuArchitecture::sh4a, "fx-9750GII", "School Property"},
     "fx-9750GII",
     "USB POWER GRAPHIC",
     HousingStyle::compact,
     Palette::school,
     false,
     "SCHOOL PROPERTY"},
    {{"builtin:variant/9750-white-sh4", "fx-9750GII 'SH4' (White)", CpuArchitecture::sh4a,
      "fx-9750GII", "White"},
     "fx-9750GII",
     "USB POWER GRAPHIC",
     HousingStyle::compact,
     Palette::white,
     false,
     ""},
    {{"builtin:variant/gii-pink-sh4", "fx-9860GII 'SH4' (Pink)", CpuArchitecture::sh4a,
      "fx-9860GII", "Pink"},
     "fx-9860GII",
     "USB POWER GRAPHIC 2",
     HousingStyle::gii,
     Palette::gii_pink,
     false,
     ""},
    {{"builtin:variant/graph25e", "Graph 25+E", CpuArchitecture::sh4a, "Graph 25+E", ""},
     "GRAPH 25+E",
     "MODE EXAMEN",
     HousingStyle::compact,
     Palette::teal,
     false,
     ""},
    {{"builtin:variant/graph35e", "Graph 35+E", CpuArchitecture::sh4a, "Graph 35+E", "Standard"},
     "GRAPH 35+E",
     "MODE EXAMEN",
     HousingStyle::compact,
     Palette::exam_white,
     false,
     ""},
    {{"builtin:variant/graph35e-exam", "Graph 35+E \"Mode Exam\"", CpuArchitecture::sh4a,
      "Graph 35+E", "Mode Exam"},
     "GRAPH 35+E",
     "MODE EXAMEN",
     HousingStyle::compact,
     Palette::exam_white,
     false,
     ""},
    {{"builtin:variant/graph35usb-sh4", "Graph 35+USB 'SH4'", CpuArchitecture::sh4a, "Graph 35+USB",
      ""},
     "GRAPH 35+",
     "GRAPHIQUE USB",
     HousingStyle::compact,
     Palette::graph_white,
     false,
     ""},
    {{"builtin:variant/graph75-sh4", "Graph 75 'SH4'", CpuArchitecture::sh4a, "Graph 75", ""},
     "GRAPH 75",
     "GRAPHIQUE USB 2",
     HousingStyle::gii,
     Palette::silver,
     false,
     ""},
    {{"builtin:variant/graph75plus", "Graph 75+", CpuArchitecture::sh4a, "Graph 75+", ""},
     "GRAPH 75+",
     "GRAPHIQUE USB 2",
     HousingStyle::gii,
     Palette::silver,
     false,
     ""},
    {{"builtin:variant/graph75pluse", "Graph 75+E", CpuArchitecture::sh4a, "Graph 75+E", ""},
     "GRAPH 75+E",
     "MODE EXAMEN",
     HousingStyle::gii,
     Palette::silver,
     false,
     ""},
    {{"builtin:variant/graph95-sh4", "Graph 95 'SH4'", CpuArchitecture::sh4a, "Graph 95", ""},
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
        return {"#008dad", "#d0d2d3", "#006079", "#008fae", "#006c89", "#087993",
                "#c5c9ce", "#c2c6cc", "#a0a7ae", "#555ba3", "#c8a04c", "#c75229"};
    case Palette::navy:
        return {"#191e35", "#d2d3d5", "#15182a", "#1b1f36", "#20253c", "#f0f0eb",
                "#b6b8be", "#bdc1c7", "#9a9da8", "#8793c3", "#c5a044", "#c65031"};
    case Palette::entry_pink:
        return {"#d83282", "#842150", "#ad2b65", "#d63281", "#5e5b62", "#eeece8",
                "#e9e6e3", "#e3e0e1", "#53529b", "#5451a3", "#d5b92f", "#a82464"};
    case Palette::gii_pink:
        return {"#be5576", "#8b3b59", "#28262d", "#be5576", "#343239", "#f0eae1",
                "#4c4b50", "#525257", "#b2b1ad", "#77a1be", "#423b3b", "#45383e"};
    case Palette::school:
        return {"#f2f0e9", "#e5b52b", "#c7c8c5", "#f2f0e9", "#30323a", "#353841",
                "#a9a9ad", "#969aa1", "#777e8d", "#536bb0", "#c5a13b", "#c75831"};
    case Palette::white:
        return {"#f4f2ef", "#594575", "#c0c1bf", "#f4f2ef", "#292831", "#2b2934",
                "#929096", "#a6a3aa", "#625c6b", "#65549b", "#d8ba2b", "#e66b2b"};
    case Palette::graph_white:
        return {"#eee9df", "#14849b", "#c5c2b9", "#eee9df", "#2b3039", "#292d35",
                "#a9a8a6", "#96989c", "#74777d", "#4969a4", "#c59c43", "#c8542c"};
    case Palette::exam_white:
        return {"#f0f0eb", "#287d91", "#c3c8c8", "#f0f0eb", "#32343b", "#33363e",
                "#a5a5aa", "#9699a0", "#737981", "#5055a3", "#c29d3c", "#c2572b"};
    case Palette::classic:
        return {"#3b365b", "#201c38", "#25243e", "#c9c9cb", "#242136", "#252238",
                "#aeb0b6", "#b9bbc4", "#8f93a0", "#666cac", "#c6a04c", "#c65554"};
    case Palette::classic_au:
        return {"#55565b", "#303139", "#2d3031", "#e1dfd7", "#26282e", "#272b30",
                "#afb0b4", "#b9bdc4", "#9da5b0", "#737db7", "#c6a04c", "#c65554"};
    case Palette::classic_sd:
        return {"#d5d6d8", "#23233e", "#22243d", "#b7b9bf", "#2c2c47", "#302d48",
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
    if (palette == Palette::entry_pink) {
        s.shift_ink = s.lower_shift_ink = QColor(250, 223, 141);
        s.alpha_ink = s.lower_alpha_ink = QColor(255, 197, 209);
    }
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
            if (palette == Palette::entry_pink && role == QStringLiteral("soft"))
                k.ink = QColor(48, 45, 49);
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
    // Measurements of the complete front view, independent of the GII grid.
    // The source proportions are from the visible moulding edges (not the
    // enclosing white margin or the slide-on protective cover).
    if (s.housing == HousingStyle::slim) {
        // Frontal open clamshell: 374 x 507 reference pixels. The display
        // glass, hinge and keyboard tray have separate proportions.
        s.canvas = {400, 542};
        s.display_bounds = {70, 52, 264, 140};
        s.keypad_top = 294;
        s.replay_bounds = {20, 450, 104, 67};
        position("MENU", {18, 321, 36, 21});
        row(72, 321, 43, 38, 21, {"F1", "F2", "F3", "F4", "F5", "F6"});
        position("EXIT", {344, 321, 36, 21});
        row(18, 353, 36, 32, 21, {"XTT", "LOG", "LN", "SIN", "COS", "TAN", "FRAC", "FD", "(", ")"});
        row(18, 383, 37, 32, 23, {"SHIFT", "SQUARE", ",", "STORE"});
        row(170, 382, 43, 40, 29, {"7", "8", "9", "DEL", "AC/ON"});
        row(18, 414, 37, 32, 23, {"ALPHA", "^", "OPTN", "VARS"});
        row(170, 419, 43, 40, 29, {"4", "5", "6", "*", "/"});
        row(170, 456, 43, 40, 29, {"1", "2", "3", "+", "-"});
        row(170, 493, 43, 40, 29, {"0", ".", "EXP", "NEG", "EXE"});
        position("UP", {47, 450, 50, 21});
        position("LEFT", {20, 471, 27, 25});
        position("RIGHT", {97, 471, 27, 25});
        position("DOWN", {47, 496, 50, 21});
        return;
    }
    if (s.housing == HousingStyle::classic) {
        // Original 2005 fx-9860G: top cap spans almost the entire width;
        // the horizontal function row begins just below the cap's lip.
        s.canvas = {326, 656};
        s.display_bounds = {32, 66, 262, 147};
        s.keypad_top = 259;
        s.replay_bounds = {208, 306, 82, 67};
        row(42, 272, 40, 35, 22, {"F1", "F2", "F3", "F4", "F5", "F6"});
        row(41, 311, 40, 35, 22, {"SHIFT", "OPTN", "VARS", "MENU"});
        row(41, 347, 40, 35, 22, {"ALPHA", "SQUARE", "^", "EXIT"});
        row(41, 383, 40, 35, 24, {"XTT", "LOG", "LN", "SIN", "COS", "TAN"});
        row(41, 418, 40, 35, 24, {"FRAC", "FD", "(", ")", ",", "STORE"});
        row(41, 456, 49, 44, 32, {"7", "8", "9", "DEL", "AC/ON"});
        row(41, 498, 49, 44, 32, {"4", "5", "6", "*", "/"});
        row(41, 540, 49, 44, 32, {"1", "2", "3", "+", "-"});
        row(41, 582, 49, 44, 32, {"0", ".", "EXP", "NEG", "EXE"});
    } else {
        // fx-9750GII / fx-7400GII frontal case (235 x 486 source pixels).
        // The shoulders bulge around the LCD and the six F keys are tall,
        // narrow caps. The bottom edge is a continuation of the front mould.
        s.canvas = {320, 662};
        const bool narrow_glass = s.model == QStringLiteral("fx-7400GII") ||
                                  s.model.startsWith(QStringLiteral("GRAPH 25"));
        s.display_bounds = s.entry_navy   ? QRect(42, 61, 236, 122)
                           : narrow_glass ? QRect(50, 72, 220, 119)
                                          : QRect(44, 65, 232, 132);
        s.keypad_top = s.entry_navy ? 216 : 235;
        const bool french_exam = s.model == QStringLiteral("GRAPH 35+E");
        if (french_exam) {
            // 244 x 502 frontal reference: active glass approximately
            // 173 x 98, with the top variant's small exam marking above it.
            s.display_bounds = {46, 66, 228, 129};
            s.keypad_top = 230;
        }
        // The navy photo has a shorter display cap, near-straight lower
        // side rails, a broader heel and a closer-spaced upper keyboard.
        const int upper = s.entry_navy ? -20 : 0;
        const int lower = s.entry_navy ? -14 : 0;
        s.replay_bounds = {206, 299 + upper, 82, 70};
        // Each soft cap follows the shallow arc of the display cover seam.
        constexpr std::array<const char*, 6> soft{"F1", "F2", "F3", "F4", "F5", "F6"};
        constexpr std::array arc{-4, 0, 2, 2, 0, -4};
        for (int i = 0; i < 6; ++i)
            position(soft[std::size_t(i)],
                     {40 + i * 42, 250 + upper + arc[std::size_t(i)], 29, 34});
        row(36, 307 + upper, 42, 35, 24, {"SHIFT", "OPTN", "VARS", "MENU"});
        row(36, 344 + upper, 42, 35, 24, {"ALPHA", "SQUARE", "^", "EXIT"});
        row(36, 380 + upper, 42, 35, 25, {"XTT", "LOG", "LN", "SIN", "COS", "TAN"});
        row(36, 415 + upper, 42, 35, 25, {"FRAC", "FD", "(", ")", ",", "STORE"});
        row(36, 455 + lower, 50, 44, 30, {"7", "8", "9", "DEL", "AC/ON"});
        row(36, 498 + lower, 50, 44, 30, {"4", "5", "6", "*", "/"});
        row(36, 541 + lower, 50, 44, 30, {"1", "2", "3", "+", "-"});
        row(36, 584 + lower, 50, 44, 30, {"0", ".", "EXP", "NEG", "EXE"});
        if (s.entry_color) {
            // Pink/white front views have a slightly wider display glass,
            // compact upper rows, a circular pale rocker and a longer heel.
            s.display_bounds = {43, 62, 234, 137};
            s.keypad_top = 238;
            s.replay_bounds = {209, 300, 80, 67};
            for (int i = 0; i < 6; ++i)
                position(soft[std::size_t(i)], {39 + i * 42, 250 + arc[std::size_t(i)], 29, 34});
            row(34, 309, 42, 35, 23, {"SHIFT", "OPTN", "VARS", "MENU"});
            row(34, 345, 42, 35, 23, {"ALPHA", "SQUARE", "^", "EXIT"});
            row(35, 381, 42, 36, 24, {"XTT", "LOG", "LN", "SIN", "COS", "TAN"});
            row(35, 417, 42, 36, 24, {"FRAC", "FD", "(", ")", ",", "STORE"});
            row(35, 460, 50, 44, 30, {"7", "8", "9", "DEL", "AC/ON"});
            row(35, 502, 50, 44, 30, {"4", "5", "6", "*", "/"});
            row(35, 544, 50, 44, 30, {"1", "2", "3", "+", "-"});
            row(35, 586, 50, 44, 30, {"0", ".", "EXP", "NEG", "EXE"});
        }
        if (french_exam) {
            // The five lower columns are slightly wider than the old
            // entry template; the scientific keys are comparatively low.
            row(35, 454, 50, 45, 29, {"7", "8", "9", "DEL", "AC/ON"});
            row(35, 497, 50, 45, 29, {"4", "5", "6", "*", "/"});
            row(35, 540, 50, 45, 29, {"1", "2", "3", "+", "-"});
            row(35, 583, 50, 45, 29, {"0", ".", "EXP", "NEG", "EXE"});
        }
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
        result[0] = {default_skin_path, "fx-9860GII 'SH4'", CpuArchitecture::sh4a, "fx-9860GII",
                     "Silver"};
        result[1] = {sd_skin_path, "fx-9860GII SD 'SH4'", CpuArchitecture::sh4a, "fx-9860GII SD",
                     ""};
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
    if (const auto* sh3 = qualified_sh3_firmware(identity)) {
        const auto basis = SkinMatchEvidence::firmware_family;
        if (sh3->profile_id == fx_sh3_slim_boot.id)
            return {variant_path("9860-slim"), basis};
        if (sh3->profile_id == fx_sh3_gii_boot.id)
            return {variant_path(french ? "graph75-sh3" : "gii-sh3"), basis};
        return {
            variant_path(
                australian || identity.boot_sha256 ==
                                  "5030895dfaf543b5a842f3c7c79f0dcbc08ef1f9910f2b18a62d3c8f9ddb986f"
                    ? "9860-au"
                    : "9860"),
            basis};
    }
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
    if (identity.board == BoardVariant::graph35e)
        return {variant_path("graph35e"), SkinMatchEvidence::firmware_family};
    if (identity.board == BoardVariant::graph75e)
        return {variant_path("graph75pluse"), SkinMatchEvidence::firmware_family};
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
                result.entry_navy = variant.palette == Palette::navy;
                result.entry_color =
                    variant.palette == Palette::entry_pink || variant.palette == Palette::white;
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
