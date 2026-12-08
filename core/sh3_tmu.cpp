#include "emu98/sh3_tmu.hpp"

namespace emu98 {
namespace {
constexpr u32 underflow = 0x100, interrupt_enable = 0x20;
constexpr u32 canonical(u32 address) noexcept {
    // INTEVT2 is in physical area 1; accept the physical, P1 and P2 aliases.
    const u32 physical = address & 0x1fffffffu;
    if (address < 0xc0000000 && physical >= 0x04000000 && physical < 0x04000004)
        return physical | 0xa0000000u;
    return address;
}
void require_width(unsigned actual, unsigned expected) {
    if (actual != expected)
        throw Fault("Incorrect SH3 TMU/INTC access width");
}
} // namespace

bool Sh3Tmu::contains(u32 address) noexcept {
    address = canonical(address);
    return (address >= tocr && address < 0xfffffebc) || address == ipra ||
           address == ipra + 1 || (address >= intevt2 && address < intevt2 + 4);
}

u32 Sh3Tmu::read(u32 address, unsigned width) const {
    address = canonical(address);
    if (address == tocr || address == tstr) {
        require_width(width, 1);
        return address == tocr ? output_ : start_;
    }
    if (address == ipra) {
        require_width(width, 2);
        return priority_;
    }
    if (address == intevt2) {
        require_width(width, 4);
        return intevt2_;
    }
    for (unsigned i = 0; i < channels_.size(); ++i) {
        const auto& channel = channels_[i];
        if (address == tcor(i) || address == tcnt(i)) {
            require_width(width, 4);
            return address == tcor(i) ? channel.reload : channel.counter;
        }
        if (address == tcr(i)) {
            require_width(width, 2);
            return channel.control;
        }
    }
    throw Fault("Unsupported SH3 TMU/INTC register read");
}

void Sh3Tmu::write(u32 address, unsigned width, u32 value) {
    address = canonical(address);
    if (address == tocr) {
        require_width(width, 1);
        output_ = u8(value & 1);
        return;
    }
    if (address == tstr) {
        require_width(width, 1);
        const auto next = u8(value & 7);
        for (unsigned i = 0; i < channels_.size(); ++i)
            if ((next ^ start_) & (1u << i))
                channels_[i].phase = 0;
        start_ = next;
        return;
    }
    if (address == ipra) {
        require_width(width, 2);
        priority_ = u16(value);
        return;
    }
    if (address == intevt2) {
        require_width(width, 4);
        return; // Read-only interrupt event latch.
    }
    for (unsigned i = 0; i < channels_.size(); ++i) {
        auto& channel = channels_[i];
        if (address == tcor(i) || address == tcnt(i)) {
            require_width(width, 4);
            if (address == tcor(i))
                channel.reload = value;
            else
                channel.counter = value;
            return;
        }
        if (address == tcr(i)) {
            require_width(width, 2);
            if ((value & 7) > 4 || (i == 2 && (value & 0xc0)))
                throw Fault("Unsupported SH3 timer clock or input capture mode");
            if ((channel.control ^ value) & 7)
                channel.phase = 0;
            // UNF is hardware-set and write-zero-to-clear, never software-set.
            channel.control = u16((value & 0x3f) | (channel.control & value & underflow));
            return;
        }
    }
    throw Fault("Unsupported SH3 TMU/INTC register write");
}

void Sh3Tmu::advance(u64 clocks) noexcept {
    for (unsigned i = 0; i < channels_.size(); ++i) {
        if (!(start_ & (1u << i)))
            continue;
        auto& channel = channels_[i];
        const unsigned divisor = 4u << (2 * (channel.control & 7));
        const auto fraction = unsigned(clocks % divisor) + channel.phase;
        const auto ticks = clocks / divisor + fraction / divisor;
        channel.phase = fraction % divisor;
        if (ticks <= channel.counter) {
            channel.counter -= u32(ticks);
        } else {
            channel.control = u16(channel.control | underflow);
            channel.counter = channel.reload -
                              u32((ticks - channel.counter - 1) % (u64(channel.reload) + 1));
        }
    }
}

std::optional<Sh3Tmu::Interrupt> Sh3Tmu::pending() const noexcept {
    std::optional<Interrupt> best;
    for (unsigned i = 0; i < channels_.size(); ++i) {
        const unsigned level = (priority_ >> (12 - 4 * i)) & 15;
        if ((channels_[i].control & (underflow | interrupt_enable)) ==
                (underflow | interrupt_enable) &&
            level != 0 && (!best || level > best->level))
            best = Interrupt{0x400 + 0x20 * i, level};
    }
    return best;
}
} // namespace emu98
