#include "emu98/sh3_wdt.hpp"

#include <array>

namespace emu98 {
namespace {
constexpr u8 tme = 0x80, watchdog = 0x40, rsts = 0x20, wovf = 0x10, iovf = 8;
constexpr std::array<unsigned, 8> divisors{1, 4, 16, 32, 64, 256, 1024, 4096};
} // namespace

bool Sh3Wdt::contains(u32 address) noexcept {
    return (address >= wtcnt && address < wtcsr + 2) || (address >= iprb && address < iprb + 2);
}
u32 Sh3Wdt::read(u32 address, unsigned width) const {
    if (address == wtcnt && width == 1)
        return counter_;
    if (address == wtcsr && width == 1)
        return control_;
    if (address == iprb && width == 2)
        return priority_;
    throw Fault("Unsupported SH3 WDT/IPRB register read");
}
void Sh3Wdt::write(u32 address, unsigned width, u32 value) {
    if (address == iprb && width == 2) {
        priority_ = u16(value & 0xfff0u);
        return;
    }
    if (width != 2 || (address != wtcnt && address != wtcsr))
        throw Fault("SH3 WDT requires keyed word writes");
    if (address == wtcnt) {
        if ((value & 0xff00) == 0x5a00)
            counter_ = u8(value);
        return;
    }
    if ((value & 0xff00) != 0xa500)
        return;
    // Changing mode or clock while running is unspecified on the reference chip.
    if ((control_ & value & tme) && ((control_ ^ value) & (watchdog | 7)))
        throw Fault("SH3 WDT mode/clock change while enabled");
    if ((control_ ^ value) & (tme | 7))
        phase_ = 0;
    // Overflow bits are hardware-set, software write-zero-to-clear.
    control_ = u8((value & 0xe7) | (control_ & value & (wovf | iovf)));
}
void Sh3Wdt::advance(u64 clocks) noexcept {
    if (!(control_ & tme) || reset_ != Reset::none)
        return;
    const unsigned divisor = divisors[control_ & 7];
    const unsigned fraction = unsigned(clocks % divisor) + phase_;
    const u64 ticks = clocks / divisor + fraction / divisor;
    phase_ = fraction % divisor;
    if (ticks >= 256u - counter_) {
        if (control_ & watchdog) {
            control_ = u8(control_ | wovf);
            reset_ = (control_ & rsts) ? Reset::manual : Reset::power_on;
            counter_ = 0;
            phase_ = 0;
            return;
        }
        control_ = u8(control_ | iovf);
    }
    counter_ = u8(unsigned(counter_) + unsigned(ticks % 256));
}
bool Sh3Wdt::pending() const noexcept {
    return (control_ & (watchdog | iovf)) == iovf;
}
} // namespace emu98
