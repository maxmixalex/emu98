#pragma once
#include "emu98/types.hpp"
#include <array>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace emu98::basic_decimal {
std::optional<std::string> decode_basic_decimal(std::span<const u8> bytes, bool flagged);
std::array<u8, 9> encode_basic_decimal(std::string_view text);
} // namespace emu98::basic_decimal
