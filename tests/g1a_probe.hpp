#pragma once
#include "emu98/types.hpp"

#include <algorithm>
#include <array>
#include <string_view>
#include <vector>

namespace emu98::test {
inline std::vector<u8> probe(std::size_t size = 0x320) {
    std::vector<u8> b(size);
    const std::array<u8, 14> magic{'U', 'S',  'B', 'P',  'o', 'w',  'e',
                                   'r', 0xf3, 0,   0x10, 0,   0x10, 0};
    std::copy(magic.begin(), magic.end(), b.begin());
    auto put = [&](unsigned at, unsigned width, u32 v) {
        for (unsigned i = 0; i < width; ++i)
            b[at + i] = u8(v >> (8 * (width - i - 1)));
    };
    b[0xe] = u8(b.size() + 0x41);
    b[0xf] = 1;
    put(0x10, 4, u32(b.size()));
    b[0x14] = u8(b.size() + 0xb8);
    for (unsigned i = 0; i < 0x20; ++i)
        b[i] = u8(~b[i]);
    for (unsigned i = 0x200; i < b.size(); i += 2)
        put(i, 2, 9);
    put(0x200, 2, 0xe02a);
    put(0x202, 2, 0x000b);
    put(0x204, 2, 9);
    put(0x16, 2, u16(~72));
    auto str = [&](unsigned at, std::string_view s) {
        std::copy(s.begin(), s.end(), b.begin() + at);
    };
    str(0x20, "@EMU98");
    str(0x30, "01.00.0000");
    str(0x3c, "2026.1207.0000");
    str(0x1d4, "EMU98");
    put(0x1f0, 4, u32(b.size()));
    for (unsigned y = 0; y < 17; ++y)
        for (unsigned x = 0; x < 30; ++x)
            if (y == 0 || y == 16 || x == 0 || x == 29 || x == y + 4)
                b[0x4c + y * 4 + x / 8] |= u8(128 >> (x % 8));
    return b;
}
} // namespace emu98::test
