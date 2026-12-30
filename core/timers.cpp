// Countdown timer models for the SH7305 research profile.
#include "emu98/machine.hpp"
#include <algorithm>
#include <limits>
#include <numeric>
namespace emu98 {
u64 Machine::TimerClock::tick_at(u64 now) const {
    if (!cycles)
        throw Fault("Timer clock has no cycle period");
    return (now / cycles) * ticks + (now % cycles) * ticks / cycles;
}
u64 Machine::TimerClock::cycle_at(u64 tick) const {
    if (!ticks)
        throw Fault("Timer clock has no tick rate");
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
    const u64 cycles = profile.model_ips << (2 + 2 * (t.control & 7u));
    const auto ticks = nominal_peripheral_hz();
    const auto common = std::gcd(cycles, ticks);
    return {cycles / common, ticks / common};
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
bool Machine::adc_clock_enabled() const {
    // SH7305 MSTPCR2.MSTP227 (ADC); SH3 has a different power controller.
    return profile.architecture == CpuArchitecture::sh3 || !(reg(0xa4150038) & 0x08000000u);
}
// Per-cell loaded voltage in millivolts. Approximate room-temperature
// discharge shapes using the Energizer EP92 and NH12-800 data sheets.
// Load determines elapsed charge. These curves omit ageing and thermal effects.
// https://data.energizer.com/pdfs/EP92_Max_Plus_AP.pdf
// https://data.energizer.com/pdfs/nh12-800.pdf
u16 Battery::millivolts() const {
    if (kind == manual)
        return 0;
    struct Point {
        u32 ppm, alkaline_mv, nimh_mv;
    };
    static constexpr Point curve[] = {
        {0, 800, 1000},       {10000, 860, 1080},   {50000, 970, 1150},   {100000, 1050, 1190},
        {200000, 1130, 1235}, {400000, 1220, 1260}, {600000, 1290, 1270}, {800000, 1380, 1275},
        {900000, 1450, 1295}, {980000, 1530, 1340}, {1000000, 1580, 1400}};
    const auto mv = [&](Point p) { return kind == nimh ? p.nimh_mv : p.alkaline_mv; };
    for (std::size_t i = 1; i < std::size(curve); ++i) {
        const auto a = curve[i - 1], b = curve[i];
        if (charge_ppm <= b.ppm)
            return u16(mv(a) + ((charge_ppm - a.ppm) * (mv(b) - mv(a)) + (b.ppm - a.ppm) / 2) /
                                   (b.ppm - a.ppm));
    }
    throw Fault("Invalid battery charge");
}
u64 Machine::battery_age() const {
    // At 1 mA and 10,000 mAh even the largest supported pack is now empty.
    const u64 limit = profile.model_ips * 36000000u;
    return battery_elapsed_ + std::min(cpu.cycles - battery_start_, limit - battery_elapsed_);
}
Battery Machine::battery() const {
    auto result = battery_;
    if (result.kind != Battery::manual) {
        const auto elapsed_ms = battery_age() * 1000 / profile.model_ips;
        const auto used = elapsed_ms * result.load_ma * 10 / (36u * result.capacity_mah);
        result.charge_ppm -= u32(std::min<u64>(used, result.charge_ppm));
    }
    return result;
}
void Machine::set_battery(Battery pack) {
    if (!pack.valid() || !profile.battery_adc)
        throw Fault("Invalid battery settings");
    battery_ = pack;
    battery_start_ = cpu.cycles;
    battery_elapsed_ = 0;
    custom_adc_ = true;
}
u16 Machine::adc_input(unsigned channel) const {
    if (battery_.kind != Battery::manual && channel == profile.battery_channel)
        return battery().adc_code(profile.battery_adc);
    return analog_.at(channel);
}
void Machine::set_adc_input(unsigned channel, u16 code) {
    if (channel >= analog_.size() || code > 1023)
        throw Fault("Invalid ADC channel or pin code");
    if (channel == profile.battery_channel)
        battery_ = {};
    analog_[channel] = code;
    custom_adc_ = true;
}
void Machine::set_adc_voltage(unsigned channel, u32 millivolts, u32 reference_mv) {
    if (!reference_mv)
        throw Fault("Zero ADC reference");
    set_adc_input(channel, u16(std::min<u64>(1023, u64(millivolts) * 1024 / reference_mv)));
}
void Machine::begin_adc(u32 control) {
    const bool sh3 = profile.architecture == CpuArchitecture::sh3;
    // SH7705 hardware manual, tables 21.3 and 21.4. Use the upper
    // synchronization bound for the first sample on the SH3 P-clock.
    constexpr unsigned initial[] = {151, 285, 545, 545};
    adc_sw_ = true;
    adc_mode_ = true;
    adc_channel_ = sh3 && (control & 0x20u) ? 0 : u8(control & 3u);
    adc_sample_ = adc_input(adc_channel_);
    adc_sw_done_ = (adc_clock_enabled() ? cpu.cycles : 0) +
                   (sh3 ? initial[(control >> 6) & 3u] : profile.model_ips / 10000);
}
void Machine::complete_adc() {
    const bool sh3 = profile.architecture == CpuArchitecture::sh3;
    const u32 base = sh3 ? 0xa4000080 : 0xa4610080;
    auto& control = regs_[base + 8];
    regs_[base + 2 * adc_channel_] = u32(adc_sample_) << 6;
    const bool multi = sh3 && (control & 0x20u);
    const bool last = !multi || adc_channel_ >= (control & 3u);
    if (last)
        control |= 0x8000u;
    if (last && !(multi && (control & 0x10u))) {
        control &= ~0x2000u;
        adc_sw_ = false;
        return;
    }
    adc_channel_ = last ? 0 : u8(adc_channel_ + 1);
    adc_sample_ = adc_input(adc_channel_);
    adc_sw_done_ = cpu.cycles + (128u << ((control >> 6) & 3u));
}
void Machine::stop_idle_adc() {
    adc_armed_ = false;
    adc_idle_left_ = 0;
    regs_[0xa461008c] &= ~0x8000u;
    regs_[0xa461008a] = 0;
}
void Machine::advance_adc() {
    if (!adc_clock_enabled() || deep_standby())
        return;
    if (adc_sw_ && cpu.cycles >= adc_sw_done_)
        complete_adc();
    if (adc_armed_ && !adc_idle_left_) {
        const auto channel = reg(0xa4610088) & 3u;
        regs_[0xa4610080 + channel * 2] = u32(adc_input(channel)) << 6;
        stop_idle_adc();
        regs_[0xa4610088] |= 0x8000u;
    }
}
void Machine::write_adc_clock_gate(u32 value) {
    constexpr u32 address = 0xa4150038, stop = 0x08000000;
    const auto old = reg(address);
    if ((old ^ value) & stop) {
        if (value & stop) {
            advance_adc();
            if (adc_sw_)
                adc_sw_done_ = adc_sw_done_ > cpu.cycles ? adc_sw_done_ - cpu.cycles : 0;
        } else if (adc_sw_)
            adc_sw_done_ += cpu.cycles;
    }
    regs_[address] = value;
    if ((old | value) & ~stop)
        ++shadow_mmio_[address][1];
}
void Machine::write_clock_control(u32 address, u32 value) {
    constexpr u32 frequency = 0xa4150000, module_stop = 0xa4150030;
    const auto previous = reg(address);
    const bool frequency_change =
        address == frequency && (value & 0x80000000u) && applied_frqcr_ != (value & 0x7fffffffu);
    const bool timer_change =
        frequency_change || (address == module_stop && ((previous ^ value) & 0x8000u));
    const bool delay_change =
        frequency_change || (address == module_stop && ((previous ^ value) & 0x4000u));
    if (delay_change) {
        advance_delay();
        delay_origin_ = cpu.cycles;
    }
    if (timer_change) {
        for (auto& t : tmu_) {
            const auto clock = timer_clock(t, false);
            t.advance(cpu.cycles, clock, 0x100u);
            t.start(false, cpu.cycles, clock);
        }
    }
    regs_[address] = address == frequency ? value & 0x7fffffffu : value;
    if (address == module_stop && ((value | previous) & ~0xc080u))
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
bool Machine::delay_running() const {
    return profile.architecture == CpuArchitecture::sh4a && (reg(0xa44a0000) & 0x20u) &&
           !(reg(0xa4150030) & 0x4000u) && (reg(0xa44a0060) & 0x9fffu) == 5u;
}
Machine::TimerClock Machine::delay_clock() const {
    // The native delay routine programs compare = microseconds * 100 / 109.
    // Mode 5 is consistent with P-clock / 32 at the nominal 29.4912 MHz
    // configuration. The input clock is a documented calibration hypothesis,
    // not a hardware measurement; match/stop semantics do not depend on it.
    const u64 cycles = profile.model_ips * 32;
    const auto ticks = nominal_peripheral_hz();
    const auto common = std::gcd(cycles, ticks);
    return {cycles / common, ticks / common};
}
u64 Machine::delay_deadline() const {
    if (!delay_running())
        return std::numeric_limits<u64>::max();
    const auto count = reg(0xa44a0064), compare = reg(0xa44a0068);
    const auto clock = delay_clock();
    return clock.cycle_at(clock.tick_at(delay_origin_) + (count < compare ? compare - count : 1u));
}
void Machine::advance_delay() {
    if (!delay_running() || cpu.cycles < delay_origin_)
        return;
    const auto clock = delay_clock();
    const auto ticks = clock.tick_at(cpu.cycles) - clock.tick_at(delay_origin_);
    if (!ticks)
        return;
    const auto count = reg(0xa44a0064), compare = reg(0xa44a0068);
    const auto remaining = count < compare ? compare - count : 1u;
    if (ticks >= remaining) {
        regs_[0xa44a0064] = compare;
        regs_[0xa44a0060] = reg(0xa44a0060) | 0x8000u;
        delay_origin_ = cpu.cycles;
    } else {
        regs_[0xa44a0064] = count + u32(ticks);
        delay_origin_ = clock.cycle_at(clock.tick_at(cpu.cycles));
    }
}
u32 Machine::delay_read(u32 address) {
    advance_delay();
    if (address == 0xa44a0060)
        return (reg(address) & ~0x2000u) | (delay_running() ? 0x2000u : 0u);
    return reg(address);
}
void Machine::delay_write(u32 address, u32 value) {
    advance_delay();
    if (address == 0xa44a0000) {
        if ((reg(address) ^ value) & 0x20u)
            delay_origin_ = cpu.cycles;
        regs_[address] = value & 0xffffu;
    } else if (address == 0xa44a0060) {
        // Busy is derived; the match flag is hardware-set and W0C.
        regs_[address] = (value & 0x5fffu) | (reg(address) & value & 0x8000u);
        delay_origin_ = cpu.cycles;
        if ((value & 0x1fffu) != 5u)
            ++shadow_mmio_[address][1];
    } else {
        regs_[address] = value;
        if (address == 0xa44a0064)
            delay_origin_ = cpu.cycles;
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
        const auto count = t->value(cpu.cycles, div);
        // Only SH3 has external clock edge selection and channel 2 input
        // capture. UNF and ICPF can be cleared but never set by a write.
        const bool sh3 = profile.architecture == CpuArchitecture::sh3;
        const bool capture = !ext && sh3 && off == 0x28;
        const auto flags = ext ? 2u : capture ? 0x300u : 0x100u;
        const auto writable = ext ? 1u : capture ? 0xffu : sh3 ? 0x3fu : 0x27u;
        t->control = (v & writable) | (t->control & v & flags);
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
    advance_delay();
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
    u64 next = delay_deadline();
    for (const auto& t : etmu_)
        if (t.active)
            next = std::min(next, t.deadline);
    for (const auto& t : tmu_)
        if (t.active)
            next = std::min(next, t.deadline);
    return next;
}
} // namespace emu98
