#include "skin.hpp"
#include "resource_library.hpp"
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
#include <deque>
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
    require(!find_profile(skin.profile.toStdString()).color_lcd, "Color skins require version 5");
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

const char* skin_generation_source(SkinGeneration generation) {
    switch (generation) {
    case SkinGeneration::classic:
        return "fx-9860G Series";
    case SkinGeneration::sh3:
        return "fx-9860GII Series (SH3)";
    case SkinGeneration::sh4a:
        return "fx-9860GII Series (SH4)";
    case SkinGeneration::giii:
        return "fx-9860GIII Series";
    case SkinGeneration::cg:
        return "fx-CG Series";
    case SkinGeneration::classpad:
        return "ClassPad Series";
    case SkinGeneration::classpad2:
        return "ClassPad II Series";
    }
    return "";
}
QString skin_generation_label(SkinGeneration generation) {
    return ui(skin_generation_source(generation));
}
QString skin_title(const QString& name) {
    auto title = name;
    for (const char* finish : {"Sakura Pink", "White", "Default", "Pink", "School Property"})
        title.replace(QString::fromLatin1(finish), ui(finish));
    return title;
}
std::span<const BuiltinSkin> builtin_skins() {
    // The catalog is discovered from the shipped files. Keep the legacy IDs
    // as stable aliases for saved choices and ROM matching, not as artwork.
    struct Catalog {
        std::deque<QByteArray> strings;
        std::vector<BuiltinSkin> entries;
        const char* store(const QString& text) {
            strings.push_back(text.toUtf8());
            return strings.back().constData();
        }
        Catalog() {
            for (const auto& ref : resource_files(QStringLiteral("skins"), true)) {
                if (ref.endsWith(QStringLiteral("/giis-sh3.e98skin")))
                    continue;
                try {
                    const auto skin = load_skin(ref);
                    if (!skin.shared_keymap)
                        continue;
                    const auto id = QFileInfo(resource_path(ref)).completeBaseName();
                    const auto alias = id == QStringLiteral("fx9860gii")
                                           ? QString::fromLatin1(default_skin_path)
                                       : id == QStringLiteral("fx9860gii-sd")
                                           ? QString::fromLatin1(sd_skin_path)
                                           : QStringLiteral("builtin:variant/") + id;
                    entries.push_back({store(alias), store(skin.name), skin.generation,
                                       store(skin.menu_model), store(skin.menu_finish),
                                       is_cg100_family(skin.profile.toStdString())});
                } catch (const std::exception&) {
                    // A malformed file must not hide the remaining resources.
                }
            }
            std::ranges::stable_sort(entries, [](const BuiltinSkin& a, const BuiltinSkin& b) {
                if (a.generation != b.generation)
                    return a.generation < b.generation;
                if (std::string_view(a.menu_model) != b.menu_model)
                    return std::string_view(a.menu_model) < b.menu_model;
                const bool a_default = std::string_view(a.menu_finish) == "Default";
                const bool b_default = std::string_view(b.menu_finish) == "Default";
                if (a_default != b_default)
                    return a_default;
                return std::string_view(a.menu_finish) < b.menu_finish;
            });
        }
    };
    static const Catalog catalog;
    return catalog.entries;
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
QString giii_filename_skin(const QString& source) {
    const auto name = canonical_model(QFileInfo(source).completeBaseName());
    if (name.contains(QStringLiteral("fx9860giii")))
        return variant_path("9860-giii");
    if (name.contains(QStringLiteral("fx9750giii"))) {
        if (name.contains(QStringLiteral("pink")) || name.contains(QStringLiteral("giiipk")))
            return variant_path("9750-giii-pink");
        if (name.contains(QStringLiteral("white")) || name.contains(QStringLiteral("giiiwe")))
            return variant_path("9750-giii-white");
        return variant_path("9750-giii");
    }
    if (name.contains(QStringLiteral("graph35+eii")) ||
        name.contains(QStringLiteral("graph35pluseii")))
        return variant_path("graph35e-ii");
    if (name.contains(QStringLiteral("graph25+eii")) ||
        name.contains(QStringLiteral("graph25pluseii")))
        return variant_path("graph25e-ii");
    if (name.contains(QStringLiteral("fx7400giii")))
        return variant_path("7400-giii");
    return {};
}
QString filename_skin(const QString& source) {
    // Do not accidentally interpret GIII model names as GII prefix matches.
    if (!giii_filename_skin(source).isEmpty())
        return {};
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
        {"fx9860giis", "builtin:variant/giis-sh4", "builtin:variant/gii-sh3"},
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
QString cg_skin_path(std::string_view profile) {
    if (profile == cg20au.id)
        return QStringLiteral("builtin:variant/fxcg20-au");
    if (profile == cg20cn.id)
        return QStringLiteral("builtin:variant/fxcg20-cn");
    if (profile == cg50au.id)
        return QStringLiteral("builtin:variant/fxcg50-au");
    if (profile == graph90e.id)
        return QStringLiteral("builtin:variant/graph90e");
    if (profile == graphmathplus.id)
        return QStringLiteral("builtin:variant/graphmathplus");
    if (profile == fx1au.id)
        return QStringLiteral("builtin:variant/fx1augraph");
    if (profile == cg10.id)
        return QStringLiteral("builtin:variant/fxcg10");
    if (profile == cg20.id)
        return QStringLiteral("builtin:variant/fxcg20");
    if (profile == cg100.id)
        return QStringLiteral("builtin:variant/fxcg100");
    if (profile == cg50.id)
        return QStringLiteral("builtin:variant/fxcg50");
    return {};
}
SkinMatch match_rom_skin(const RomIdentity& identity, const QString& source,
                         std::string_view acquired_family) {
    if (const auto path = cg_skin_path(identity.profile_id); !path.isEmpty()) {
        // Cosmetics and regional markings are hints, never hardware detection.
        const auto name = canonical_model(QFileInfo(source).completeBaseName());
        const bool school = name.contains(QStringLiteral("school"));
        if (identity.profile_id == cg10.id && name.contains(QStringLiteral("fxcg10")) && school)
            return {variant_path("fxcg10-school"), SkinMatchEvidence::filename};
        if (identity.profile_id == cg20.id) {
            if (name.contains(QStringLiteral("fxcg20cn")))
                return {variant_path("fxcg20-cn"), SkinMatchEvidence::filename};
            if (name.contains(QStringLiteral("fxcg20au")))
                return {variant_path("fxcg20-au"), SkinMatchEvidence::filename};
        }
        if (identity.profile_id == cg50.id) {
            if (name.contains(QStringLiteral("graph90+e")) ||
                name.contains(QStringLiteral("graph90e")))
                return {variant_path("graph90e"), SkinMatchEvidence::filename};
            if (name.contains(QStringLiteral("fxcg50au")))
                return {variant_path("fxcg50-au"), SkinMatchEvidence::filename};
            if (name.contains(QStringLiteral("fxcg50")) && school)
                return {variant_path("fxcg50-school"), SkinMatchEvidence::filename};
        }
        return {path, SkinMatchEvidence::device_family};
    }
    if (identity.profile_id == giii_sh4a_research.id) {
        const auto named = giii_filename_skin(source);
        if (identity.observed_board_code == "835A")
            return {variant_path("graph35e-ii"), SkinMatchEvidence::device_family};
        if (identity.observed_board_code == "838A") {
            if (named == variant_path("9750-giii-white") || named == variant_path("9750-giii-pink"))
                return {named, SkinMatchEvidence::filename};
            return {variant_path("9750-giii"), SkinMatchEvidence::device_family};
        }
        if (identity.observed_board_code == "837A")
            return {variant_path("9860-giii"), SkinMatchEvidence::device_family};
        if (!named.isEmpty())
            return {named, SkinMatchEvidence::filename};
        return {variant_path("9860-giii"), SkinMatchEvidence::fallback};
    }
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
    if (identity.board == BoardVariant::fd10_pro)
        return {variant_path("fd10-pro"), SkinMatchEvidence::firmware_family};
    const auto named = filename_skin(source);
    const bool names_sd =
        named == QString::fromLatin1(sd_skin_path) || named == variant_path("gii-sd-sh3") ||
        named == variant_path("9860-sd") || named == variant_path("graph85sd") ||
        named == variant_path("graph95-sh3") || named == variant_path("graph95-sh4");
    if (!identity.sd_slot() && names_sd && identity.profile_id != fx_sh3_slim_boot.id &&
        (os.empty() || os.starts_with("Gy36300")) && !os.ends_with("00F")) {
        if (identity.profile_id == fx_sh3_gii_boot.id)
            return {variant_path(french || named.contains(QStringLiteral("graph95"))
                                     ? "graph95-sh3"
                                     : "gii-sd-sh3"),
                    SkinMatchEvidence::filename};
        return {named, SkinMatchEvidence::filename};
    }
    if (identity.sd_slot().value_or(false) && identity.profile_id != fx_sh3_slim_boot.id) {
        if (identity.profile_id == fx_sh3_gii_boot.id ||
            (identity.profile_id.empty() && os == "Gy363006"))
            return {variant_path(french ? "graph95-sh3" : "gii-sd-sh3"), evidence};
        if (identity.profile_id != gii_sh4a.id)
            return {variant_path(french ? "graph85sd" : "9860-sd"), evidence};
        if (french)
            return {variant_path("graph95-sh4"), evidence};
        return choose(sd_skin_path, evidence);
    }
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
    if (!named.isEmpty() && !names_sd)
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
    QFile file(resource_path(path));
    require(file.open(QIODevice::ReadOnly) && file.size() > 0 && file.size() <= max_bundle_bytes,
            "Cannot read skin file");
    const auto bytes = file.read(max_bundle_bytes + 1);
    require(file.atEnd() && bytes.size() == file.size(), "Incomplete skin read");
    return parse_skin(bytes);
}
} // namespace emu98::desktop
