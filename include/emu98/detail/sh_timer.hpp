#pragma once
#include "emu98/types.hpp"

namespace emu98::detail {
struct TimerClock {
    // Rational model-cycle period. The RTC oscillator must not accumulate
    // the error from rounding a 32768-Hz tick to an integer cycle count.
    u64 cycles, ticks;
    u64 tick_at(u64 now) const;
    u64 cycle_at(u64 tick) const;
    bool operator==(const TimerClock&) const = default;
};
struct Timer {
    u32 reload = 0, counter = 0, control = 0;
    u64 origin = 0, deadline = 0;
    bool active = false, configured = false;
    u32 value(u64 now, TimerClock clock) const;
    void start(bool enabled, u64 now, TimerClock clock);
    void rebase(u32 count, u64 now, TimerClock clock);
    bool advance(u64 now, TimerClock clock, u32 flag);
};

inline u64 TimerClock::tick_at(u64 now) const {
    if (!cycles)
        throw Fault("Timer clock has no cycle period");
    return (now / cycles) * ticks + (now % cycles) * ticks / cycles;
}
inline u64 TimerClock::cycle_at(u64 tick) const {
    if (!ticks)
        throw Fault("Timer clock has no tick rate");
    return (tick / ticks) * cycles + ((tick % ticks) * cycles + ticks - 1) / ticks;
}
inline u32 Timer::value(u64 now, TimerClock clock) const {
    if (!active || now < origin)
        return counter;
    const u64 ticks = clock.tick_at(now) - clock.tick_at(origin);
    if (ticks <= counter)
        return counter - u32(ticks);
    return reload - u32((ticks - counter - 1) % (u64(reload) + 1));
}
inline void Timer::rebase(u32 count, u64 now, TimerClock clock) {
    counter = count;
    origin = now;
    deadline = clock.cycle_at(clock.tick_at(now) + u64(count) + 1);
}
inline void Timer::start(bool enabled, u64 now, TimerClock clock) {
    if (enabled == active)
        return;
    if (enabled)
        rebase(counter, now, clock);
    else
        counter = value(now, clock);
    active = enabled;
}
inline bool Timer::advance(u64 now, TimerClock clock, u32 flag) {
    if (!active || now < deadline)
        return false;
    if (clock.ticks > clock.cycles) {
        rebase(value(now, clock), now, clock);
        control |= flag;
        return true;
    }
    const auto first = clock.tick_at(deadline);
    const auto period = u64(reload) + 1;
    const auto last = first + (clock.tick_at(now) - first) / period * period;
    // Anchor to the last underflow, not a rounded period in model cycles.
    counter = reload;
    origin = clock.cycle_at(last);
    deadline = clock.cycle_at(last + period);
    control |= flag;
    return true;
}
} // namespace emu98::detail
