#include "emu98/machine.hpp"

#include <algorithm>
#include <limits>

namespace emu98 {
namespace {
constexpr u64 never = std::numeric_limits<u64>::max();
} // namespace
u64 Machine::rtc_period() const {
    constexpr unsigned div[] = {0, 256, 64, 16, 4, 2, 1};
    unsigned p = (rtc2_ >> 4) & 7;
    return p == 7 ? 2 * profile.model_ips : p ? profile.model_ips / div[p] : 0;
}
void Machine::tick() {
    if (timed_nor_)
        timed_nor_->advance(memory_.flash_, cpu.cycles);
    tick_timers();
    scan_keys();
    if (usb_)
        sync_usb_irq();
    if (cpu.sleeping && (reg(0xa4150020) & 0x20) && (key_flags_ & 8))
        cpu.sleeping = false;
    if (rtc_period() && cpu.cycles >= rtc_next_) {
        rtc_next_ += rtc_period();
        rtc2_ |= 0x80;
        request_irq(0xaa0, 9);
    }
    if (!adc_mode_) {
        if (cpu.cycles >= timer_next_) {
            timer_next_ = cpu.cycles + 30000;
            regs_[0xa4610088] |= 0xc000;
            request_irq(0x560, 8);
        }
    } else {
        if (adc_sw_ && cpu.cycles >= adc_sw_done_) {
            adc_sw_ = false;
            regs_[0xa4610088] |= 0xc000;
            request_irq(0x560, 8);
        }
        if (adc_armed_ && cpu.idle >= adc_done_) {
            adc_armed_ = false;
            regs_[0xa461008c] &= ~0x8000;
            regs_[0xa4610088] |= 0xc000;
            request_irq(0x560, 8);
        }
    }
}
u64 Machine::next_event() const {
    u64 d = std::min(scan_next_, next_timer_event());
    if (timed_nor_)
        d = std::min(d, timed_nor_->deadline());
    if (rtc_period())
        d = std::min(d, rtc_next_);
    if (!adc_mode_)
        d = std::min(d, timer_next_);
    if (adc_sw_)
        d = std::min(d, adc_sw_done_);
    if (adc_armed_ && cpu.sleeping)
        d = std::min(d, cpu.cycles + (adc_done_ > cpu.idle ? adc_done_ - cpu.idle : 0));
    if (tap_active_)
        d = std::min(d, tap_release_ ? tap_release_ - 1 : 0);
    else if (!tap_queue_.empty())
        d = std::min(d, tap_next_ ? tap_next_ - 1 : 0);
    for (auto [k, t] : key_release_at_)
        d = std::min(d, t);
    return d;
}
void Machine::run(u64 n) {
    if (n > never - cpu.cycles)
        throw Fault("cycle overflow");
    const auto end = cpu.cycles + n;
    dirty_ = true;
    while (cpu.cycles < end && !at_breakpoint()) {
        if (dirty_ || cpu.cycles >= next_event()) {
            dirty_ = false;
            tick();
            step();
            drive_keys();
            continue;
        }
        auto stop = std::min(end, next_event());
        if (cpu.sleeping && pending_.empty()) {
            cpu.idle += stop - cpu.cycles;
            cpu.cycles = stop;
            continue;
        }
        while (cpu.cycles < stop && !dirty_ && !cpu.sleeping && !at_breakpoint())
            step();
        if (cpu.sleeping && !pending_.empty())
            step();
    }
    if (timed_nor_)
        timed_nor_->advance(memory_.flash_, cpu.cycles);
}
} // namespace emu98
