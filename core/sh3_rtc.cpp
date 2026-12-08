#include "emu98/sh3_rtc.hpp"

namespace emu98 {
namespace {
constexpr unsigned start = 1, oscillator = 8, carry = 0x80, alarm = 1, periodic = 0x80;
constexpr u64 day_ticks = 86400 * 256;
constexpr std::array<unsigned, 7> maxima{59, 59, 23, 6, 31, 12, 99};
constexpr std::array<unsigned, 8> periods{0, 1, 4, 16, 64, 128, 256, 512};
constexpr std::array<u8, 6> alarm_masks{0x7f, 0x7f, 0x3f, 0x07, 0x3f, 0x1f};
constexpr u8 bcd(unsigned value) noexcept {
    return u8((value / 10) * 16 + value % 10);
}
unsigned decode(unsigned index, u8 value) {
    const unsigned number = unsigned(value >> 4) * 10 + (value & 15u);
    if ((value & 15u) > 9 || number > maxima[index] ||
        ((index == 4 || index == 5) && number == 0))
        throw Fault("Invalid SH3 RTC BCD field");
    return number;
}
unsigned days(unsigned month, unsigned year) noexcept {
    constexpr std::array<unsigned, 12> lengths{31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    return lengths[month - 1] + unsigned(month == 2 && year % 4 == 0);
}
void require_byte(u32 address, unsigned width) {
    if ((address & 1u) || width != 1)
        throw Fault("Incorrect SH3 RTC register address or access width");
}
} // namespace

Sh3Rtc::Sh3Rtc(u32 peripheral_hz) : peripheral_hz_(peripheral_hz) {
    if (peripheral_hz != 0 && (peripheral_hz < 256 || peripheral_hz > 1'000'000'000))
        throw Fault("SH3 RTC P-clock must be zero or 256..1000000000 Hz");
}
bool Sh3Rtc::contains(u32 address) noexcept {
    return address >= r64cnt && address <= rcr2 + 1;
}
u32 Sh3Rtc::read(u32 address, unsigned width) const {
    require_byte(address, width);
    if (address == r64cnt)
        return (phase_ % 256) / 2;
    if (address >= rseccnt && address <= ryrcnt)
        return bcd(calendar_[(address - rseccnt) / 2]);
    if (address >= rsecar && address < rcr1)
        return alarm_[(address - rsecar) / 2];
    if (address == rcr1)
        return control1_;
    if (address == rcr2)
        return control2_;
    throw Fault("Unsupported SH3 RTC register read");
}
void Sh3Rtc::write(u32 address, unsigned width, u32 value) {
    require_byte(address, width);
    const auto byte = u8(value);
    if (address == r64cnt)
        return; // Read-only divider.
    if (address >= rseccnt && address <= ryrcnt) {
        if (control2_ & start)
            throw Fault("Stop SH3 RTC before setting calendar counters");
        const unsigned index = (address - rseccnt) / 2;
        calendar_[index] = decode(index, byte);
        return;
    }
    if (address >= rsecar && address < rcr1) {
        const unsigned index = (address - rsecar) / 2;
        if (byte & 0x80)
            static_cast<void>(decode(index, u8(byte & 0x7f)));
        alarm_[index] = u8(byte & (0x80 | alarm_masks[index]));
        return;
    }
    if (address == rcr1) {
        // CF is writable; AF is hardware-set and write-zero-to-clear.
        control1_ = u8((byte & 0x98) | (control1_ & byte & alarm));
        return;
    }
    if (address == rcr2) {
        if (((byte & start) || (byte & 4u)) && !date_valid())
            throw Fault("Invalid SH3 RTC calendar date");
        // ADJ and RESET are commands, never retained in readback.
        control2_ = u8(byte & 0xf9);
        if (byte & 6u)
            phase_ = 0;
        if (byte & 4u) {
            if (calendar_[0] >= 30) {
                calendar_[0] = 59;
                next_second();
                check_alarm();
            } else {
                calendar_[0] = 0;
            }
        }
        return;
    }
    throw Fault("Unsupported SH3 RTC register write");
}
bool Sh3Rtc::date_valid() const noexcept {
    return calendar_[4] <= days(calendar_[5], calendar_[6]);
}
void Sh3Rtc::next_second() noexcept {
    if (++calendar_[0] < 60)
        return;
    calendar_[0] = 0;
    if (++calendar_[1] < 60)
        return;
    calendar_[1] = 0;
    if (++calendar_[2] < 24)
        return;
    calendar_[2] = 0;
    calendar_[3] = (calendar_[3] + 1) % 7;
    if (++calendar_[4] <= days(calendar_[5], calendar_[6]))
        return;
    calendar_[4] = 1;
    if (++calendar_[5] <= 12)
        return;
    calendar_[5] = 1;
    calendar_[6] = (calendar_[6] + 1) % 100;
}
void Sh3Rtc::check_alarm() noexcept {
    bool enabled = false;
    for (unsigned i = 0; i < alarm_.size(); ++i) {
        if (!(alarm_[i] & 0x80))
            continue;
        enabled = true;
        if ((alarm_[i] & 0x7f) != bcd(calendar_[i]))
            return;
    }
    if (enabled)
        control1_ = u8(control1_ | alarm);
}
void Sh3Rtc::power_on_reset() noexcept {
    // Battery-backed counters and divider are not reset by RESETP.
    for (auto& value : alarm_)
        value = u8(value & 0x7f);
    control1_ = 0;
    // If a stopped calendar was only partly programmed, keep it stopped.
    control2_ = u8(date_valid() ? 9 : 8);
}
void Sh3Rtc::advance_ticks(u64 ticks) {
    if (!(control2_ & oscillator) || ticks == 0)
        return;
    if (ticks > day_ticks)
        throw Fault("SH3 RTC interval exceeds one day");
    if (ticks >= 2 - phase_ % 2)
        control1_ = u8(control1_ | carry);
    const unsigned period = periods[(control2_ >> 4) & 7];
    if (period && ticks >= period - phase_ % period)
        control2_ = u8(control2_ | periodic);
    auto seconds = (ticks + phase_ % 256) / 256;
    phase_ = unsigned((phase_ + ticks) % 512);
    if (control2_ & start) {
        while (seconds > 0) {
            next_second();
            check_alarm();
            --seconds;
        }
    }
}
void Sh3Rtc::advance(u64 clocks) {
    if (!peripheral_hz_ || !(control2_ & oscillator))
        return;
    const auto seconds = clocks / peripheral_hz_;
    if (seconds > 86400)
        throw Fault("SH3 RTC interval exceeds one day");
    const auto remainder = (clocks % peripheral_hz_) * 256 + fraction_;
    advance_ticks(seconds * 256 + remainder / peripheral_hz_);
    fraction_ = remainder % peripheral_hz_;
}
std::optional<u32> Sh3Rtc::pending() const noexcept {
    if ((control1_ & 9) == 9)
        return 0x480;
    if ((control2_ & periodic) && (control2_ & 0x70))
        return 0x4a0;
    if ((control1_ & 0x90) == 0x90)
        return 0x4c0;
    return std::nullopt;
}
} // namespace emu98
