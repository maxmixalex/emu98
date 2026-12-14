// Countdown timer models for the SH7305 research profile.
#include "emu98/machine.hpp"
#include <algorithm>
#include <limits>
namespace emu98 {
u64 Machine::TimerClock::tick_at(u64 now) const {
    return (now / cycles) * ticks + (now % cycles) * ticks / cycles;
}
u64 Machine::TimerClock::cycle_at(u64 tick) const {
    return (tick / ticks) * cycles + ((tick % ticks) * cycles + ticks - 1) / ticks;
}
u32 Machine::Timer::value(u64 now, TimerClock clock) const {
    if (!active || now < origin)
        return counter;
    const u64 ticks = clock.tick_at(now) - clock.tick_at(origin);
    if (ticks <= counter)
        return counter - u32(ticks);
    return reload - u32((ticks - counter - 1) % (u64(reload) + 1));
}
void Machine::Timer::rebase(u32 count, u64 now, TimerClock clock) {
    counter = count;
    origin = now;
    deadline = clock.cycle_at(clock.tick_at(now) + u64(count) + 1);
}
void Machine::Timer::start(bool enabled, u64 now, TimerClock clock) {
    if (enabled == active)
        return;
    if (enabled)
        rebase(counter, now, clock);
    else
        counter = value(now, clock);
    active = enabled;
}
bool Machine::Timer::advance(u64 now, TimerClock clock, u32 flag) {
    if (!active || now < deadline)
        return false;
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
u64 Machine::nominal_peripheral_hz() const {
    // SH7305 FRQCR.STC and P1FC. Nominal FLL input remains the existing
    // 14.7456 MHz approximation; PLL/FLL transition times are not modeled.
    return std::max<u64>(1, (14'745'600ull * (((applied_frqcr_ >> 24) & 63u) + 1)) >>
                                ((applied_frqcr_ & 15u) + 1));
}
Machine::TimerClock Machine::timer_clock(const Timer& t, bool ext) const {
    if (ext)
        return {profile.model_ips, 32768};
    if (profile.architecture == CpuArchitecture::sh3)
        return {u64{4} << (2 * (t.control & 3u)), 1};
    const auto rate = std::max<u64>(1, nominal_peripheral_hz() >> (2 + 2 * (t.control & 7u)));
    return {std::max<u64>(1, profile.model_ips / rate), 1};
}
void Machine::sync_serial_clock() {
    if (profile.architecture == CpuArchitecture::sh3)
        return; // SH3 uses a separate CPG and SCIF2 clock model.
    // Original LINK uses FRQCR P1FC=3 with a nominal 14.7456 MHz P-clock
    // (SCSMR=9, SCBRR=11 gives 9600 baud). The oscillator is still calibrated,
    // not independently measured; no ROM-specific clock adjustment is used.
    serial_->configure_clock(nominal_peripheral_hz(), !(reg(0xa4150030) & 0x80u), cpu.cycles);
}
bool Machine::tmu_clock_enabled() const {
    return profile.architecture == CpuArchitecture::sh3 || !(reg(0xa4150030) & 0x8000u);
}
void Machine::write_clock_control(u32 address, u32 value) {
    constexpr u32 frequency = 0xa4150000, module_stop = 0xa4150030;
    const auto previous = reg(address);
    const bool frequency_change =
        address == frequency && (value & 0x80000000u) && applied_frqcr_ != (value & 0x7fffffffu);
    const bool timer_change =
        frequency_change || (address == module_stop && ((previous ^ value) & 0x8000u));
    if (timer_change) {
        for (auto& t : tmu_) {
            const auto clock = timer_clock(t, false);
            t.advance(cpu.cycles, clock, 0x100u);
            t.start(false, cpu.cycles, clock);
        }
    }
    regs_[address] = address == frequency ? value & 0x7fffffffu : value;
    if (address == module_stop && ((value | previous) & ~0x8080u))
        ++shadow_mmio_[address][1]; // Other module gates remain unmodeled.
    if (frequency_change)
        applied_frqcr_ = value & 0x7fffffffu;
    if (frequency_change || (address == module_stop && ((previous ^ value) & 0x80u))) {
        sync_serial_clock();
        sync_serial_irq();
    }
    if (timer_change) {
        for (unsigned i = 0; i < tmu_.size(); ++i) {
            auto& t = tmu_[i];
            t.start(tmu_clock_enabled() && (reg(0xa4490004) & (1u << i)), cpu.cycles,
                    timer_clock(t, false));
        }
    }
}
u32 Machine::timer_read(u32 a) {
    const bool ext = (a & ~0xfffu) == 0xa44d0000;
    const auto off = a & 0xfff;
    if (ext && off == 0xc8)
        return etmu_[5].value(cpu.cycles, timer_clock(etmu_[5], true));
    if (!ext && off == 4)
        return reg(0xa4490004) & 7u;
    Timer* t = nullptr;
    unsigned field = 0;
    if (ext && off >= 0x30 && off < 0xf0) {
        t = &etmu_[(off - 0x30) / 0x20];
        field = (off - 0x30) % 0x20;
    }
    if (!ext && off >= 8 && off < 44) {
        t = &tmu_[(off - 8) / 12];
        field = (off - 8) % 12 + 4;
    }
    if (t) {
        if (t->advance(cpu.cycles, timer_clock(*t, ext), ext ? 2u : 0x100u))
            dirty_ = true;
        switch (field) {
        case 0:
            return t->active;
        case 4:
            return t->reload;
        case 8:
            return t->value(cpu.cycles, timer_clock(*t, ext));
        case 12:
            return t->control;
        }
    }
    ++shadow_mmio_[a][0];
    return reg(a);
}
void Machine::timer_write(u32 a, u32 v) {
    regs_[a] = v;
    const bool ext = (a & ~0xfffu) == 0xa44d0000;
    const auto off = a & 0xfff;
    if (!ext && off == 4) {
        for (unsigned i = 0; i < tmu_.size(); ++i) {
            auto& t = tmu_[i];
            const auto div = timer_clock(t, false);
            t.advance(cpu.cycles, div, 0x100u);
            t.start(tmu_clock_enabled() && (v & (1u << i)), cpu.cycles, div);
        }
        return;
    }
    Timer* t = nullptr;
    unsigned field = 0;
    if (ext && off >= 0x30 && off < 0xf0) {
        t = &etmu_[(off - 0x30) / 0x20];
        field = (off - 0x30) % 0x20;
    }
    if (!ext && off >= 8 && off < 44) {
        t = &tmu_[(off - 8) / 12];
        field = (off - 8) % 12 + 4;
    }
    if (!t || field % 4 || field > 12) {
        ++shadow_mmio_[a][1];
        return;
    }
    t->configured = true;
    const auto div = timer_clock(*t, ext);
    // Account for elapsed time before modifying the counter, divisor or reload.
    t->advance(cpu.cycles, div, ext ? 2u : 0x100u);
    switch (field) {
    case 0:
        t->start(v & 1, cpu.cycles, div);
        break;
    case 4: {
        const auto count = t->value(cpu.cycles, div);
        t->reload = v;
        if (t->active)
            t->rebase(count, cpu.cycles, div);
        break;
    }
    case 8:
        t->rebase(v, cpu.cycles, div);
        break;
    case 12: {
        const auto flag = ext ? 2u : 0x100u;
        const auto count = t->value(cpu.cycles, div);
        t->control = ((v & ~flag) | (t->control & v & flag)) & (ext ? 0xffu : 0xffffu);
        const auto next = timer_clock(*t, ext);
        if (t->active && div != next)
            t->rebase(count, cpu.cycles, next);
        break;
    }
    }
}
void Machine::debug_edit_timer(bool extended, unsigned index, u32 reload, u32 counter, u32 control,
                               bool enabled) {
    const bool sh3 = profile.architecture == CpuArchitecture::sh3;
    const auto count = extended ? (sh3 ? 1u : unsigned(etmu_.size())) : unsigned(tmu_.size());
    if (index >= count || control > (extended ? 0xffu : 0xffffu) ||
        (sh3 && !extended && (control & 7u) > 3u))
        throw Fault("Invalid or unsupported timer configuration");
    if (serial_attached() || (usb_ && usb_->attached()))
        throw Fault("Disconnect communications before editing timers");
    // SH3 bus aliases use this same timer model, independent of guest MMU state.
    if (extended) {
        const u32 base = 0xa44d0030u + index * 0x20;
        timer_write(base, 0);
        timer_write(base + 4, reload);
        timer_write(base + 8, counter);
        timer_write(base + 12, control);
        timer_write(base, enabled ? 1 : 0);
    } else {
        constexpr u32 start = 0xa4490004u;
        const u32 base = 0xa4490008u + index * 12;
        const auto other = timer_read(start) & ~(1u << index);
        timer_write(start, other);
        timer_write(base, reload);
        timer_write(base + 4, counter);
        timer_write(base + 8, control);
        timer_write(start, other | (enabled ? 1u << index : 0));
    }
}
void Machine::tick_timers() {
    constexpr std::array<u32, 6> extended_events{0x9e0, 0xc20, 0xc40, 0x900, 0xd00, 0xfa0};
    constexpr std::array<u32, 3> standard_events{0x400, 0x420, 0x440};
    // Underflow is a latched peripheral status, not a one-shot CPU interrupt.
    // Re-evaluate it after timer control, priority and mask writes as well as
    // scheduler deadlines. Masking must not destroy the peripheral's request.
    for (unsigned i = 0; i < etmu_.size(); ++i) {
        auto& t = etmu_[i];
        t.advance(cpu.cycles, timer_clock(t, true), 2);
        sync_irq_source(extended_events.at(i), (t.control & 3u) == 3u);
    }
    for (unsigned i = 0; i < tmu_.size(); ++i) {
        auto& t = tmu_[i];
        t.advance(cpu.cycles, timer_clock(t, false), 0x100);
        sync_irq_source(standard_events.at(i), (t.control & 0x120u) == 0x120u);
    }
}
u64 Machine::next_timer_event() const {
    u64 next = std::numeric_limits<u64>::max();
    for (const auto& t : etmu_)
        if (t.active)
            next = std::min(next, t.deadline);
    for (const auto& t : tmu_)
        if (t.active)
            next = std::min(next, t.deadline);
    return next;
}
} // namespace emu98
