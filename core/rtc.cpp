#include "emu98/machine.hpp"

#include <chrono>

namespace emu98 {
namespace {
constexpr u32 rtc_base = 0xa413fec0;
constexpr u16 bcd(unsigned value) {
    u16 result = 0;
    for (unsigned shift = 0; shift < 16; shift += 4) {
        result |= u16((value % 10) << shift);
        value /= 10;
    }
    return result;
}
constexpr unsigned decimal(u16 value) {
    unsigned result = 0;
    for (int shift = 12; shift >= 0; shift -= 4)
        result = result * 10 + ((value >> shift) & 15u);
    return result;
}
constexpr bool valid_field(unsigned index, u32 value) {
    constexpr std::array<u16, 7> masks{0x7f, 0x7f, 0x3f, 7, 0x3f, 0x1f, 0xffff};
    constexpr std::array<unsigned, 7> minimum{0, 0, 0, 0, 1, 1, 0};
    constexpr std::array<unsigned, 7> maximum{59, 59, 23, 6, 31, 12, 9999};
    if (value & ~u32(masks[index]))
        return false;
    const auto n = decimal(u16(value));
    return bcd(n) == value && n >= minimum[index] && n <= maximum[index];
}
} // namespace

bool Machine::rtc_valid_calendar(const RtcClock& clock) {
    for (unsigned i = 0; i < clock.calendar.size(); ++i)
        if (!valid_field(i, clock.calendar[i]))
            return false;
    return true;
}
void Machine::rtc_add_seconds(RtcClock& clock, u64 seconds) {
    using namespace std::chrono;
    if (!seconds)
        return;
    auto& c = clock.calendar;
    const u64 time = decimal(c[0]) + 60ull * decimal(c[1]) + 3600ull * decimal(c[2]) + seconds;
    const auto day_carry = time / 86400;
    c[0] = bcd(unsigned(time % 60));
    c[1] = bcd(unsigned(time / 60 % 60));
    c[2] = bcd(unsigned(time / 3600 % 24));
    if (!day_carry)
        return;
    c[3] = u16((c[3] + day_carry) % 7);
    constexpr sys_days epoch = year{0} / January / 1;
    constexpr auto calendar_span = (sys_days{year{10000} / January / 1} - epoch).count();
    // Valid BCD fields may temporarily describe an invalid combined date while
    // the clock is stopped. A running calendar carries from the normalized day.
    const sys_days old =
        sys_days{year{int(decimal(c[6]))} / month{decimal(c[5])} / 1} + days{decimal(c[4]) - 1};
    const auto offset = (u64((old - epoch).count()) + day_carry) % u64(calendar_span);
    const year_month_day date{epoch + days{static_cast<days::rep>(offset)}};
    c[4] = bcd(unsigned(date.day()));
    c[5] = bcd(unsigned(date.month()));
    c[6] = bcd(unsigned(int(date.year())));
}
Machine::RtcClock Machine::rtc_at() const {
    auto clock = rtc_clock_;
    const auto elapsed = cpu.cycles >= clock.origin ? cpu.cycles - clock.origin : 0;
    clock.origin = cpu.cycles;
    if (!(rtc2_ & 8u))
        return clock;
    const auto hz = profile.model_ips;
    const auto fractional = clock.phase % hz + elapsed % hz;
    const auto seconds = elapsed / hz + fractional / hz;
    clock.phase = (clock.phase + elapsed % (2 * hz)) % (2 * hz);
    if (rtc2_ & 1u)
        rtc_add_seconds(clock, seconds);
    return clock;
}
u32 Machine::rtc_read(u32 offset) const {
    if (offset <= 0x0e && !(offset & 1u)) {
        const auto clock = rtc_at();
        if (!offset)
            return u32((clock.phase % profile.model_ips) * 128 / profile.model_ips);
        return clock.calendar.at(offset / 2 - 1);
    }
    if (offset == 0x1c)
        return rtc1_;
    if (offset == 0x1e)
        return rtc2_;
    return reg(rtc_base + offset);
}
unsigned Machine::rtc_events_per_two_seconds() const {
    // Events in the two-second oscillator phase, including PES=7 (0.5 Hz).
    constexpr unsigned rates[] = {0, 512, 128, 32, 8, 4, 2, 1};
    return (rtc2_ & 8u) ? rates[(rtc2_ >> 4) & 7] : 0;
}
u64 Machine::rtc_periodic_edge() const {
    const TimerClock divider{2 * profile.model_ips, rtc_events_per_two_seconds()};
    const auto phase =
        (rtc_clock_.phase + (cpu.cycles - rtc_clock_.origin) % divider.cycles) % divider.cycles;
    return cpu.cycles + divider.cycle_at(divider.tick_at(phase) + 1) - phase;
}
u64 Machine::rtc_carry_edge() const {
    return rtc_clock_.origin + profile.model_ips - rtc_clock_.phase % profile.model_ips;
}
void Machine::rtc_latch_periodic() {
    if (!rtc_events_per_two_seconds() || cpu.cycles < rtc_next_)
        return;
    rtc_next_ = rtc_periodic_edge();
    rtc2_ |= 0x80;
    dirty_ = true;
}
void Machine::schedule_alarm() {
    alarm_next_ = 0;
    if ((rtc2_ & 9u) != 9u)
        return;
    for (unsigned i = 0; i < 6; ++i) {
        if (reg(rtc_base + 0x10 + 2 * i) & 128u) {
            const auto phase = rtc_at().phase % profile.model_ips;
            alarm_next_ = cpu.cycles + profile.model_ips - phase;
            return;
        }
    }
}
void Machine::advance_alarm() {
    if (!(rtc1_ & 0x80u) && (rtc2_ & 9u) == 9u && cpu.cycles >= rtc_carry_edge())
        rtc1_ |= 0x80u;
    if (!alarm_next_ || cpu.cycles < alarm_next_)
        return;
    const auto fields = rtc_at().calendar;
    bool match = true;
    for (unsigned i = 0; i < 6; ++i) {
        const auto alarm = reg(rtc_base + 0x10 + 2 * i);
        if ((alarm & 128u) && (alarm & 127u) != fields[i])
            match = false;
    }
    if (match)
        rtc1_ |= 1u;
    schedule_alarm();
}
void Machine::rtc_write(u32 offset, u32 value) {
    advance_alarm();
    if (offset >= 0x10 && offset <= 0x1a && !(offset & 1u)) {
        constexpr unsigned masks[] = {0xff, 0xff, 0xbf, 0x87, 0xbf, 0x9f};
        regs_[rtc_base + offset] = value & masks[(offset - 0x10) / 2];
        schedule_alarm();
        return;
    }
    if (offset == 0x1c) {
        // Rebase when clearing CF so an already observed second boundary
        // cannot set the flag a second time on the following scheduler tick.
        if (!(value & 0x80u)) {
            rtc_clock_ = rtc_at();
            rtc_configured_ = true;
        }
        rtc1_ = (value & 0x98u) | (rtc1_ & value & 1u);
        return;
    }
    if (offset == 0x1e) {
        rtc_latch_periodic();
        rtc_clock_ = rtc_at();
        rtc_configured_ = true;
        const auto previous_rate = rtc_events_per_two_seconds();
        // SH3 keeps its established write-zero-to-clear PEF semantics. The
        // SH7305 model retains the observed writable PEF bit. RESET/ADJ are
        // commands rather than persistent readback bits.
        rtc2_ = profile.architecture == CpuArchitecture::sh3
                    ? (value & 0x79u) | (rtc2_ & value & 0x80u)
                    : value & 0xf9u;
        if (value & 4u) {
            const auto sec = decimal(rtc_clock_.calendar[0]);
            if (sec >= 30)
                rtc_add_seconds(rtc_clock_, 60 - sec);
            else
                rtc_clock_.calendar[0] = 0;
        }
        if (value & 6u)
            rtc_clock_.phase = 0;
        schedule_alarm();
        const auto rate = rtc_events_per_two_seconds();
        if (!rate)
            rtc_next_ = 0;
        else if (rate != previous_rate || !rtc_next_ || (value & 6u))
            rtc_next_ = rtc_periodic_edge();
        return;
    }
    if (offset == 0)
        return; // oscillator counter is read-only
    if (offset <= 0x0e && !(offset & 1u)) {
        const auto index = offset / 2 - 1;
        if (!(rtc2_ & 1u) && valid_field(index, value)) {
            rtc_clock_ = rtc_at();
            rtc_configured_ = true;
            rtc_clock_.calendar[index] = u16(value);
        }
        return;
    }
    // Remaining extended registers are still diagnostic shadows.
    regs_[rtc_base + offset] = value;
    ++shadow_mmio_[rtc_base + offset][1];
}
} // namespace emu98
