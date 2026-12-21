#include "emu98/rom_capture.hpp"
#include "emu98/machine.hpp"

#include <algorithm>
#include <array>

namespace emu98 {
namespace {
constexpr std::array<u8, 8> magic{'E', '9', '8', 'R', 'O', 'M', '1', 0};
u32 big_endian(std::span<const u8> data, std::size_t offset) {
    u32 value = 0;
    for (std::size_t i = 0; i < 4; ++i)
        value = (value << 8) | data[offset + i];
    return value;
}
u32 crc32(std::span<const u8> bytes) {
    u32 crc = 0xffffffffu;
    for (const auto byte : bytes) {
        crc ^= byte;
        for (unsigned bit = 0; bit < 8; ++bit)
            crc = (crc >> 1) ^ ((crc & 1) ? 0xedb88320u : 0u);
    }
    return ~crc;
}
} // namespace
RomCapture decode_rom_capture(std::span<const u8> data) {
    bool checksummed = false;
    const bool framed =
        data.size() >= magic.size() && std::ranges::equal(data.first(magic.size()), magic);
    if (framed && data.size() != gii_sh4a.flash_bytes + capture_overhead)
        throw Fault("Incomplete Emu98 ROM capture");
    if (data.size() == gii_sh4a.flash_bytes + capture_overhead) {
        if (!std::ranges::equal(data.first(magic.size()), magic) ||
            big_endian(data, 8) != 0x80000000u || big_endian(data, 12) != gii_sh4a.flash_bytes)
            throw Fault("Invalid Emu98 ROM capture header");
        const auto image = data.subspan(16, gii_sh4a.flash_bytes);
        if (crc32(image) != big_endian(data, 16 + image.size()))
            throw Fault("Emu98 ROM capture CRC32 mismatch");
        data = image;
        checksummed = true;
    }
    if (legacy_prefix_size(data.size()))
        return {expand_legacy_prefix(data), false};
    if (matches_profile(data, giii_sh4a_research) && !identify_rom(data).giii_firmware_valid())
        throw Fault("Invalid GIII firmware capture");
    // Loading a normal dump only needs the structural profile check. Firmware
    // fingerprints belong to feature compatibility checks, not capture decoding.
    if (std::ranges::none_of(machine_profiles(), [&](const MachineProfile& profile) {
            return profile.execution_supported && matches_profile(data, profile);
        }))
        throw Fault("No supported machine profile matches the flash size and signature");
    return {{data.begin(), data.end()}, checksummed};
}
} // namespace emu98
