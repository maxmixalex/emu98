#include "emu98/machine.hpp"
#include "emu98/detail/rtc_divider.hpp"
#include "emu98/detail/rtc_calendar.hpp"

namespace emu98 {
namespace {
constexpr u32 rtc_base = 0xa413fec0;
using detail::rtc::decimal;
using detail::rtc::valid_field;
} // namespace

bool Machine::rtc_valid_calendar(const RtcClock& clock) {
    for (unsigned i = 0; i < clock.calendar.size(); ++i)
        if (!valid_field(i, clock.calendar[i]))
            return false;
    return true;
}
void Machine::rtc_add_seconds(RtcClock& clock, u64 seconds) {
    detail::rtc::add_seconds(clock.calendar, seconds);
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
            return detail::rtc_divider(clock.phase, profile.model_ips);
        return clock.calendar.at(offset / 2 - 1);
    }
    if (offset == 0x1c)
        return rtc1_;
    if (offset == 0x1e)
        return rtc2_;
    return reg(rtc_base + offset);
}
void Machine::rtc_latch_periodic() {
    const auto period = rtc_period();
    if (!period || cpu.cycles < rtc_next_)
        return;
    rtc_next_ += ((cpu.cycles - rtc_next_) / period + 1) * period;
    rtc2_ |= 0x80;
    dirty_ = true;
}
void Machine::rtc_write(u32 offset, u32 value) {
    if (offset == 0x1c) {
        rtc1_ = value & 255u;
        return;
    }
    if (offset == 0x1e) {
        rtc_latch_periodic();
        rtc_clock_ = rtc_at();
        rtc_configured_ = true;
        const auto previous_period = rtc_period();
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
        const auto period = rtc_period();
        if (!period)
            rtc_next_ = 0;
        else if (period != previous_period || !rtc_next_ || (value & 6u))
            rtc_next_ = cpu.cycles + period - rtc_clock_.phase % period;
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
    // Alarm comparison and interrupt routing have not been qualified yet.
    regs_[rtc_base + offset] = value;
    ++shadow_mmio_[rtc_base + offset][1];
}
} // namespace emu98
