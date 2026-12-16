#include "emu98/keymap.hpp"
#include "emu98/profile.hpp"

#include <array>

namespace emu98 {
namespace {
constexpr KeyBinding bindings[] = {
    {"EXE", 0x15},   {"EXIT", 0x74},   {"MENU", 0x84},  {"SHIFT", 0x81}, {"ALPHA", 0x71},
    {"OPTN", 0x82},  {"VARS", 0x83},   {"AC/ON", 7},    {"DEL", 0x44},   {"UP", 0x86},
    {"DOWN", 0x75},  {"LEFT", 0x85},   {"RIGHT", 0x76}, {"F1", 0x91},    {"F2", 0x92},
    {"F3", 0x93},    {"F4", 0x94},     {"F5", 0x95},    {"F6", 0x96},    {"XTT", 0x61},
    {"LOG", 0x62},   {"LN", 0x63},     {"SIN", 0x64},   {"COS", 0x65},   {"TAN", 0x66},
    {"FRAC", 0x51},  {"FD", 0x52},     {"(", 0x53},     {")", 0x54},     {",", 0x55},
    {"STORE", 0x56}, {"SQUARE", 0x72}, {"^", 0x73},     {"0", 0x11},     {"1", 0x21},
    {"2", 0x22},     {"3", 0x23},      {"4", 0x31},     {"5", 0x32},     {"6", 0x33},
    {"7", 0x41},     {"8", 0x42},      {"9", 0x43},     {".", 0x12},     {"EXP", 0x13},
    {"NEG", 0x14},   {"+", 0x24},      {"-", 0x25},     {"*", 0x34},     {"/", 0x35}};
// The FD10 Pro has a 38-key face. Shared keys use GII matrix positions.
// PROG, DMS and ANS use provisional equivalent coordinates pending a board trace.
constexpr KeyBinding fd10_bindings[] = {
    {"F1", 0x91},    {"F2", 0x92},    {"F3", 0x93},     {"F4", 0x94},   {"F5", 0x95},
    {"F6", 0x96},    {"SHIFT", 0x81}, {"OPTN", 0x82},   {"MENU", 0x84}, {"AC/ON", 7},
    {"ALPHA", 0x71}, {"PROG", 0x83},  {"EXIT", 0x74},   {"DEL", 0x44},  {"UP", 0x86},
    {"DOWN", 0x75},  {"LEFT", 0x85},  {"RIGHT", 0x76},  {"7", 0x41},    {"8", 0x42},
    {"9", 0x43},     {"/", 0x35},     {"DMS", 0x14},    {"4", 0x31},    {"5", 0x32},
    {"6", 0x33},     {"*", 0x34},     {"SQUARE", 0x72}, {"1", 0x21},    {"2", 0x22},
    {"3", 0x23},     {"-", 0x25},     {",", 0x55},      {"0", 0x11},    {".", 0x12},
    {"ANS", 0x13},   {"+", 0x24},     {"EXE", 0x15}};
// Named-key matrix coordinates for the Slim differ from the portrait board.
// Values are scan-row/column coordinates, checked against the public iokbd
// wiring observations; keep the raw matrix API in physical coordinates.
constexpr u8 slim_code(u8 code) {
    constexpr u8 wiring[10][8] = {
        {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x07},
        {0x00, 0x56, 0x46, 0x36, 0x26, 0x15, 0x00, 0x00},
        {0x00, 0x55, 0x45, 0x35, 0x25, 0x16, 0x00, 0x00},
        {0x00, 0x54, 0x44, 0x34, 0x24, 0x14, 0x00, 0x00},
        {0x00, 0x53, 0x43, 0x33, 0x23, 0x00, 0x00, 0x00},
        {0x00, 0x32, 0x22, 0x12, 0x13, 0x73, 0x63, 0x00},
        {0x00, 0x92, 0x82, 0x72, 0x62, 0x52, 0x42, 0x00},
        {0x00, 0x94, 0x83, 0x84, 0x21, 0x75, 0x76, 0x00},
        {0x00, 0x93, 0x74, 0x64, 0x91, 0x85, 0x86, 0x00},
        {0x00, 0x81, 0x71, 0x61, 0x51, 0x41, 0x31, 0x00},
    };
    return (code >> 4) < 10 && (code & 15u) < 8 ? wiring[code >> 4][code & 15u] : 0;
}
constexpr auto slim_bindings = [] {
    auto result = std::to_array(bindings);
    for (auto& binding : result)
        binding.code = slim_code(binding.code);
    return result;
}();
} // namespace
u8 physical_key_code(std::string_view profile_id, u8 code) {
    if (profile_id == fx_sh3_slim_boot.id) {
        const auto result = slim_code(code);
        if (!result)
            throw Fault("Unsupported Slim key coordinate");
        return result;
    }
    return code;
}
std::span<const KeyBinding> key_bindings(std::string_view profile_id) {
    if (profile_id == "fx-fd10-pro")
        return fd10_bindings;
    if (profile_id == fx_sh3_slim_boot.id)
        return slim_bindings;
    if (profile_id != gii_sh4a.id && profile_id != fx_sh3_boot.id &&
        profile_id != fx_sh3_gii_boot.id && profile_id != giii_sh4a_research.id)
        throw Fault("Unsupported keyboard profile");
    return bindings;
}
} // namespace emu98
