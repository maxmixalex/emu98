#pragma once
#include "emu98/types.hpp"
#include <span>
#include <vector>

namespace emu98 {
// E98ROM1\0, big-endian base and size, raw flash, big-endian CRC32 (payload).
inline constexpr std::size_t capture_overhead = 20;
struct RomCapture {
    std::vector<u8> image;
    bool checksummed;
};
// Validated boot + OS archives have their missing tail filled in memory only.
RomCapture decode_rom_capture(std::span<const u8> data);
} // namespace emu98
