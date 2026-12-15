#pragma once
#include "emu98/types.hpp"

namespace emu98::detail {
struct IrqMap {
    u32 event;
    unsigned pri, shift, maskidx, bit;
};
inline constexpr IrqMap irqmap[] = {
    {0x400, 0, 12, 4, 0x10}, {0x420, 0, 8, 4, 0x20}, {0x440, 0, 4, 4, 0x40}, {0x9e0, 9, 12, 6, 8},
    {0xc20, 6, 8, 5, 2},     {0xc40, 6, 4, 5, 4},    {0x900, 4, 4, 2, 1},    {0xd00, 8, 12, 6, 16},
    {0xfa0, 11, 12, 8, 2},   {0x800, 4, 12, 1, 1},   {0x820, 4, 12, 1, 2},   {0x840, 4, 12, 1, 4},
    {0x860, 4, 12, 1, 8},    {0xb80, 5, 8, 5, 16},   {0xba0, 5, 8, 5, 32},   {0xaa0, 10, 12, 10, 2},
    {0xa20, 5, 4, 9, 2},     {0xbe0, 5, 12, 5, 128}, {0x560, 1, 12, 4, 8},   {0xc00, 6, 12, 5, 1}};
} // namespace emu98::detail
