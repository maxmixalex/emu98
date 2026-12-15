#pragma once
#include "emu98/types.hpp"

namespace emu98::detail {
struct BcdResult {
    u32 value, carry;
};
// Eight packed digits per operation. Bit 0 selects addition, bit 1
// chains carry/borrow, bit 2 supplies an initial carry/borrow.
constexpr BcdResult packed_bcd(u32 x, u32 y, u32 v, u32 previous) {
    u32 res = 0;
    int f = v & 4 ? 1 : v & 2 ? int(previous) : 0;
    for (unsigned i = 0; i < 8; ++i) {
        int s = int((x >> (4 * i)) & 15) + (v & 1 ? 1 : -1) * (int((y >> (4 * i)) & 15) + f);
        if (v & 1) {
            f = s >= 10;
            if (f)
                s -= 10;
        } else {
            f = s < 0;
            if (f)
                s += 10;
        }
        res |= u32(s) << (4 * i);
    }
    return {res, u32(f)};
}
constexpr u32 bcd_status(u32 carry) {
    return carry ? 0x10040000u : 0x10000u;
}
} // namespace emu98::detail
