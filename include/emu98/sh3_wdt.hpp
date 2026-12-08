#pragma once
#include "emu98/types.hpp"

namespace emu98 {
// SH7709S watchdog/interval timer. Time is in peripheral-clock ticks.
// Reset requests are latched; the board must not approximate a reset.
class Sh3Wdt {
  public:
    static constexpr u32 wtcnt = 0xffffff84, wtcsr = 0xffffff86, iprb = 0xfffffee4;
    static constexpr u32 interval_event = 0x560;
    enum class Reset { none, power_on, manual };
    static bool contains(u32 address) noexcept;
    u32 read(u32 address, unsigned width) const;
    void write(u32 address, unsigned width, u32 value);
    void advance(u64 clocks) noexcept;
    bool pending() const noexcept;
    unsigned priority() const noexcept {
        return priority_ >> 12;
    }
    Reset reset_request() const noexcept {
        return reset_;
    }

  private:
    u8 counter_ = 0, control_ = 0;
    u16 priority_ = 0;
    unsigned phase_ = 0;
    Reset reset_ = Reset::none;
};
} // namespace emu98
