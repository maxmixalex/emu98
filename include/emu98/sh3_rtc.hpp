#pragma once
#include "emu98/types.hpp"

#include <array>
#include <optional>

namespace emu98 {
// SH7709S reference RTC. A deterministic calendar, independent of host time.
// The optional P-clock rate is explicit; zero leaves the oscillator undriven.
class Sh3Rtc {
  public:
    static constexpr u32 r64cnt = 0xfffffec0, rseccnt = 0xfffffec2, rmincnt = 0xfffffec4,
                         rhrcnt = 0xfffffec6, rwkcnt = 0xfffffec8, rdaycnt = 0xfffffeca,
                         rmoncnt = 0xfffffecc, ryrcnt = 0xfffffece, rsecar = 0xfffffed0,
                         rcr1 = 0xfffffedc, rcr2 = 0xfffffede;
    explicit Sh3Rtc(u32 peripheral_hz = 0);
    static bool contains(u32 address) noexcept;
    u32 read(u32 address, unsigned width) const;
    void write(u32 address, unsigned width, u32 value);
    void power_on_reset() noexcept;
    // Time is supplied in 1/256-second intervals or in explicitly clocked P-ticks.
    // A single call is bounded to one day of RTC time.
    void advance_ticks(u64 ticks);
    void advance(u64 clocks);
    std::optional<u32> pending() const noexcept;
    u32 peripheral_hz() const noexcept {
        return peripheral_hz_;
    }

  private:
    // Seconds, minutes, hours, weekday, day, month, two-digit year.
    std::array<unsigned, 7> calendar_{0, 0, 0, 6, 1, 1, 0};
    std::array<u8, 6> alarm_{};
    u8 control1_ = 0, control2_ = 9;
    unsigned phase_ = 0; // 0..511, including the 2-second periodic divider.
    u32 peripheral_hz_ = 0;
    u64 fraction_ = 0;
    void next_second() noexcept;
    void check_alarm() noexcept;
    bool date_valid() const noexcept;
};
} // namespace emu98
