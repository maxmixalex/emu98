#include "emu98/keymap.hpp"
#include "emu98/profile.hpp"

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
} // namespace
std::span<const KeyBinding> key_bindings(std::string_view profile_id) {
    if (profile_id != gii_sh4a.id && profile_id != fx_sh3_boot.id)
        throw Fault("Unsupported keyboard profile");
    return bindings;
}
} // namespace emu98
