#pragma once
#include "emu98/types.hpp"

namespace emu98::detail {
// RTC oscillator divided down to 128 increments/s. Bit 7 always reads 0.
// The caller provides a nonzero, bounded model-cycle frequency.
constexpr u32 rtc_divider(u64 elapsed, u64 hz) noexcept {
    return u32((elapsed % hz) * 128 / hz);
}
} // namespace emu98::detail
