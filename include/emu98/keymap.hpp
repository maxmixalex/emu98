#pragma once
#include "emu98/types.hpp"

#include <span>
#include <string_view>

namespace emu98 {
struct KeyBinding {
    std::string_view name;
    u8 code;
};
// Logical physical-key identities for a hardware profile, independent of UI.
u8 physical_key_code(std::string_view profile_id, u8 code);
std::span<const KeyBinding> key_bindings(std::string_view profile_id);
} // namespace emu98
