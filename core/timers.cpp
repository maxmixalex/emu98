// Countdown timer models for the SH7305 research profile.
#include "emu98/machine.hpp"
#include <algorithm>
#include <limits>
namespace emu98 {
u32 Machine::Timer::value(u64 now, u64 div) const {
    if (!active || now < origin)
        return counter;
    const u64 ticks = (now - origin) / div;
    if (ticks <= counter)
        return counter - u32(ticks);
    return reload - u32((ticks - counter - 1) % (u64(reload) + 1));
}
void Machine::Timer::rebase(u32 count, u64 now, u64 div) {
    counter = count;
    origin = now;
    deadline = now + (u64(count) + 1) * div;
}
void Machine::Timer::start(bool enabled, u64 now, u64 div) {
    if (enabled == active)
        return;
    if (enabled)
        rebase(counter, now, div);
    else
        counter = value(now, div);
    active = enabled;
}
bool Machine::Timer::advance(u64 now, u64 div, u32 flag) {
    if (!active || now < deadline)
        return false;
    const auto period = (u64(reload) + 1) * div;
    deadline += ((now - deadline) / period + 1) * period;
    control |= flag;
    return true;
}
u64 Machine::timer_divisor(const Timer& t, bool ext) const {
    if (ext)
        return std::max<u64>(1, profile.model_ips / 32768);
    if (profile.architecture == CpuArchitecture::sh3)
        return u64{4} << (2 * (t.control & 3u));
    const auto rate = std::max<u64>(1, 7'372'800u >> (2 * (t.control & 7)));
    return std::max<u64>(1, profile.model_ips / rate);
}
u32 Machine::timer_read(u32 a) {
    const bool ext = (a & ~0xfffu) == 0xa44d0000;
    const auto off = a & 0xfff;
    if (ext && !etmu_[5].configured) {
        if (off == 0xd8 || off == 0xc8)
            return 0u - u32(cpu.cycles / timer_divisor(etmu_[5], true));
        if (off == 0xd0)
            return 1;
        if (off == 0xd4)
            return 0xffffffff;
    }
    if (ext && off == 0xc8)
        return etmu_[5].value(cpu.cycles, timer_divisor(etmu_[5], true));
    if (!ext && off == 4) {
        u32 result = 0;
        for (unsigned i = 0; i < tmu_.size(); ++i)
            if (tmu_[i].active)
                result |= 1u << i;
        return result;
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
    if (t) {
        if (t->advance(cpu.cycles, timer_divisor(*t, ext), ext ? 2u : 0x100u))
            dirty_ = true;
        switch (field) {
        case 0:
            return t->active;
        case 4:
            return t->reload;
        case 8:
            return t->value(cpu.cycles, timer_divisor(*t, ext));
        case 12:
            return t->control;
        }
    }
    return reg(a);
}
void Machine::timer_write(u32 a, u32 v) {
    regs_[a] = v;
    const bool ext = (a & ~0xfffu) == 0xa44d0000;
    const auto off = a & 0xfff;
    if (!ext && off == 4) {
        for (unsigned i = 0; i < tmu_.size(); ++i) {
            auto& t = tmu_[i];
            const auto div = timer_divisor(t, false);
            t.advance(cpu.cycles, div, 0x100u);
            t.start(v & (1u << i), cpu.cycles, div);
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
    if (!t || field % 4 || field > 12)
        return;
    t->configured = true;
    const auto div = timer_divisor(*t, ext);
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
        const auto next = timer_divisor(*t, ext);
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
    auto source = [&](u32 event, bool active) {
        if (active)
            request_irq(event, 0);
        else
            std::erase_if(pending_, [event](const auto& p) { return p.event == event; });
    };
    for (unsigned i = 0; i < etmu_.size(); ++i) {
        auto& t = etmu_[i];
        t.advance(cpu.cycles, timer_divisor(t, true), 2);
        source(extended_events.at(i), (t.control & 3u) == 3u);
    }
    for (unsigned i = 0; i < tmu_.size(); ++i) {
        auto& t = tmu_[i];
        t.advance(cpu.cycles, timer_divisor(t, false), 0x100);
        source(standard_events.at(i), (t.control & 0x120u) == 0x120u);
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
