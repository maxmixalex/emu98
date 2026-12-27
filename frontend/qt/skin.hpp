#pragma once
#include "emu98/profile.hpp"
#include <QByteArray>
#include <QColor>
#include <QRect>
#include <QPainterPath>
#include <QImage>
#include <QSize>
#include <QString>

#include <cstdint>
#include <memory>
#include <vector>
#include <span>

namespace emu98::desktop {
struct SkinKey {
    QString key, label, role, legend;
    int row = 0, column = 0;
    QRect bounds;
    QString shift_legend, alpha_legend;
    QColor fill, ink;
    bool artwork_key = false; // Drawn in the artwork; button supplies input and feedback.
    QPainterPath cap_path{};  // Optional cap outline in absolute canvas coordinates.
};
struct SkinGroup {
    int rows = 0, columns = 0;
    std::vector<SkinKey> keys;
};
enum class HousingStyle : std::uint8_t { gii, classic, compact, slim, custom };
enum class SkinGeneration : std::uint8_t { classic, sh3, sh4a, giii, cg, classpad, classpad2 };
inline constexpr SkinGeneration skin_generations[]{
    SkinGeneration::classic,  SkinGeneration::sh3, SkinGeneration::sh4a,
    SkinGeneration::giii,     SkinGeneration::cg,  SkinGeneration::classpad,
    SkinGeneration::classpad2};
const char* skin_generation_source(SkinGeneration generation);
QString skin_generation_label(SkinGeneration generation);
QString skin_title(const QString& name);
struct BuiltinSkin {
    const char* path;
    const char* name;
    SkinGeneration generation;
    const char* menu_model;
    // Empty for a model without an appearance variant. All paths are stable.
    const char* menu_finish;
    bool modern_keyboard;
};
std::span<const BuiltinSkin> builtin_skins();
enum class SkinMatchEvidence : std::uint8_t {
    acquired_family,
    device_family,
    firmware_family,
    filename,
    fallback
};
struct SkinMatch {
    QString path;
    SkinMatchEvidence evidence = SkinMatchEvidence::fallback;
};
// Recommends a visual appearance, never a machine profile or CPU type.
QString cg_skin_path(std::string_view profile);
SkinMatch match_rom_skin(const RomIdentity& identity, const QString& source,
                         std::string_view acquired_family = {});
// Only persist the four allowlisted non-unique DataTrans family identifiers.
void remember_acquired_rom_family(std::string_view digest, std::string_view family);
std::string acquired_rom_family(std::string_view digest);
QString skin_match_reason(SkinMatchEvidence evidence);
struct SkinDefinition {
    QByteArray svg; // Validated static faceplate, in logical canvas coordinates.
    QString name, profile;
    QString keyboard_layout = QStringLiteral("fx-9860");
    QString stylesheet;
    QRgb lcd_on = 0, lcd_off = 0, lcd_frame = 0;
    std::vector<SkinGroup> groups;
    // Version 5 uses the shared named-key interface, independent of its origin.
    bool shared_keymap = false;
    bool compatible_with(const MachineProfile& board) const {
        return color_lcd == board.color_lcd &&
               is_cg100_family(profile.toStdString()) == is_cg100_family(board.id) &&
               (shared_keymap || profile.toStdString() == board.id);
    }
    bool color_lcd = false;
    SkinGeneration generation = SkinGeneration::sh4a;
    QString menu_model, menu_finish;
    bool physical = false;
    bool refined = false;
    HousingStyle housing = HousingStyle::gii;
    QString bottom_marking;
    bool exam = false;
    bool exam_top = false;
    QRect exam_led_bounds;
    QColor exam_led_edge;
    QPainterPath face_outline{}; // Optional compact fascia outline.
    QRect replay_bounds{202, 297, 74, 74};
    QString model, display_marking = QStringLiteral("USB POWER GRAPHIC 2");
    QSize canvas{320, 656};
    QRect display_bounds{26, 77, 268, 134};
    QRect display_active_bounds; // Optional absolute pixel field within the LCD glass.
    int keypad_top = 230;
    QImage background;
    QByteArray font_data;
    bool image_labels = false;
    QColor shell, edge, panel, panel_ink, replay, shift_ink, alpha_ink;
    QColor lower_shift_ink, lower_alpha_ink, side_rail;
    QColor hood;     // Separate display cap on the first-generation 9860G family.
    QColor case_ink; // Explicit print colour, when the factory finish requires it.
};
// Logical coordinates of the independently drawn GII housing.
inline constexpr int face_width = 320, face_height = 656;
inline constexpr QRect face_lcd{26, 77, 268, 134};
inline constexpr QRect face_replay{205, 305, 88, 88};
inline constexpr QRect refined_lcd{32, 80, 256, 128};
inline constexpr QRect refined_replay{202, 297, 74, 74};
inline constexpr QRect slim_replay{10, 406, 116, 72};
inline constexpr auto sd_skin_path = ":/emu98/skins/fx9860gii-sd.e98skin";
inline constexpr auto default_skin_path = ":/emu98/skins/fx9860gii.e98skin";
inline constexpr auto graphite_skin_path = ":/emu98/skins/graphite.e98skin";
inline constexpr auto light_skin_path = ":/emu98/skins/light.e98skin";
// Legacy JSON or bounded ZIP32/XML/CSS/PNG/font package; no extraction or scripts.
SkinDefinition parse_skin(const QByteArray& bytes);
SkinDefinition load_skin(const QString& path);
} // namespace emu98::desktop
