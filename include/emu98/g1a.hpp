#pragma once
#include "emu98/types.hpp"

#include <array>
#include <span>
#include <string>

namespace emu98 {
struct G1aMetadata {
    std::string name, internal_name, version, date;
    std::array<u8, 68> icon{};
};

// The first 0x20 bytes are inverted; the metadata and 30x17 icon are not.
inline G1aMetadata inspect_g1a(std::span<const u8> bytes) {
    constexpr std::array<u8, 14> magic{'U', 'S',  'B', 'P',  'o', 'w',  'e',
                                       'r', 0xf3, 0,   0x10, 0,   0x10, 0};
    // The container carries a 32-bit file length. Target volume capacity
    // and free space are checked by the selected transfer, not by the preview.
    if (bytes.size() < 0x310)
        throw Fault("invalid G1A size");
    for (std::size_t i = 0; i < magic.size(); ++i)
        if (u8(~bytes[i]) != magic[i])
            throw Fault("invalid G1A signature");
    const u32 size =
        (u32(bytes[0x10]) << 24 | u32(bytes[0x11]) << 16 | u32(bytes[0x12]) << 8 | bytes[0x13]) ^
        0xffffffffu;
    if (size != bytes.size())
        throw Fault("invalid G1A length");
    const auto field = [&](std::size_t offset, std::size_t count) {
        std::string text;
        for (auto c : bytes.subspan(offset, count)) {
            if (!c)
                break;
            // Preserve non-ASCII bytes for display decoding; never treat the
            // embedded name as a host path or executable metadata.
            text.push_back(c < 0x20 || c == 0x7f ? '?' : char(c));
        }
        return text;
    };
    G1aMetadata result{field(0x1d4, 8), field(0x20, 8), field(0x30, 10), field(0x3c, 14)};
    for (std::size_t i = 0; i < result.icon.size(); ++i)
        result.icon[i] = bytes[0x4c + i];
    return result;
}
} // namespace emu98
