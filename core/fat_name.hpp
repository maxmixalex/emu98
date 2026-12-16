#pragma once
#include "emu98/cpu.hpp"
#include <algorithm>
#include <array>
#include <span>
#include <string>
namespace emu98::fat {
struct LongName {
    static u32 le16(std::span<const u8> bytes, unsigned i) {
        return u32(bytes[i]) | (u32(bytes[i + 1]) << 8);
    }
    std::u16string units;
    unsigned remaining = 0;
    u8 checksum = 0;
    bool valid = false;
    void clear() {
        *this = {};
    }
    void append(std::span<const u8> e) {
        const unsigned part = e[0] & 0x1f;
        if (e[0] & 0x40) {
            clear();
            if (part && part <= 20) {
                remaining = part;
                units.resize(part * 13);
                checksum = e[13];
                valid = true;
            }
        }
        if (!valid || !remaining || part != remaining || checksum != e[13] || e[12] ||
            le16(e, 26) || (e[0] & 0xa0)) {
            clear();
            return;
        }
        constexpr std::array<unsigned, 13> offsets{1, 3, 5, 7, 9, 14, 16, 18, 20, 22, 24, 28, 30};
        for (unsigned i = 0; i < offsets.size(); ++i)
            units[(part - 1) * 13 + i] = char16_t(le16(e, offsets[i]));
        --remaining;
    }
    std::u16string name(std::span<const u8> e) const {
        u8 sum = 0;
        for (unsigned i = 0; i < 11; ++i)
            sum = u8((sum >> 1) + ((sum & 1) << 7) + e[i]);
        if (valid && !remaining && sum == checksum) {
            const auto end = units.find(u'\0');
            const auto n = units.substr(0, end);
            if (!n.empty() && n.size() <= 255 && std::ranges::none_of(n, [](char16_t c) {
                    return c < 32 || c == 0xffff || c == u'/' || c == u'\\';
                }))
                return n;
        }
        std::u16string result;
        for (unsigned i = 0; i < 8 && e[i] != ' '; ++i) {
            u8 c = i == 0 && e[i] == 5 ? 0xe5 : e[i];
            if ((e[12] & 8) && c >= 'A' && c <= 'Z')
                c = u8(c + 32);
            result += char16_t(c);
        }
        if (e[8] != ' ') {
            result += u'.';
            for (unsigned i = 8; i < 11 && e[i] != ' '; ++i) {
                auto c = e[i];
                if ((e[12] & 16) && c >= 'A' && c <= 'Z')
                    c = u8(c + 32);
                result += char16_t(c);
            }
        }
        return result;
    }
};
} // namespace emu98::fat
