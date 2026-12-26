#pragma once
#include "emu98/types.hpp"

#include <array>

namespace emu98 {
inline constexpr u32 T = 1, S = 2, Q = 0x100, M = 0x200, BL = 0x10000000, RB = 0x20000000,
                     MD = 0x40000000, IMASK = 0xf0;
inline constexpr u32 DSP = 1u << 12;
struct CpuState {
    std::array<u32, 16> r{};
    std::array<u32, 8> bank{};
    u32 pc = 0xa0000000, sr = MD | RB | BL | IMASK, pr = 0, gbr = 0, vbr = 0, ssr = 0, spc = 0,
        sgr = 0, dbr = 0, mach = 0, macl = 0;
    // Retain the original two snapshot words. SH7305 has a DSP status
    // register, not the floating-point register pair of SH-4 with FPU.
    u32 legacy_fpul = 0, dsr = 0;
    u64 cycles = 0, idle = 0, interrupts = 0, exceptions = 0, illegal = 0;
    u32 last_exception = 0;
    bool sleeping = false, reservation = false;
};
} // namespace emu98
