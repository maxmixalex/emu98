#include "emu98/mmu.hpp"

namespace emu98 {
namespace {
u32 page_mask(const TlbEntry& e) {
    constexpr u32 masks[] = {0x3ff, 0xfff, 0xffff, 0xfffff};
    return masks[((e.data >> 6) & 2) | ((e.data >> 4) & 1)];
}
bool page_matches(const TlbEntry& e, u32 address) {
    return !((address ^ e.vpn) & ~page_mask(e) & 0xfffffc00);
}
void require_array_address(u32 address) {
    if (address < 0xf6000000 || address >= 0xf8000000)
        throw Fault("Address outside SH4 UTLB arrays");
}
} // namespace

u32 Sh4Mmu::translate(u32 address, bool write, bool privileged, u32 pteh, u32 mmucr) {
    if (!translates(address))
        return address;
    const auto matches = [&](const TlbEntry& e) {
        return (e.data & 0x100) && page_matches(e, address) &&
               ((e.data & 2) || (privileged && (mmucr & 0x100)) || e.asid == (pteh & 255));
    };
    unsigned i = last_;
    if (!matches(entries_[i])) {
        for (i = 0; i < entries_.size() && !matches(entries_[i]); ++i) {
        }
        if (i == entries_.size())
            throw MmuFault{address, write ? 0x60u : 0x40u, 0x400};
    }
    last_ = i;
    const auto& e = entries_[i];
    const u32 protection = (e.data >> 5) & 3;
    if ((privileged && write && protection == 0) ||
        (!privileged && (protection < 2 || (write && protection == 2))))
        throw MmuFault{address, write ? 0xc0u : 0xa0u, 0x100};
    if (write && !(e.data & 4))
        throw MmuFault{address, 0x80, 0x100};
    const auto mask = page_mask(e);
    return 0xa0000000 | ((e.data & 0x1ffffc00 & ~mask) | (address & mask));
}

u32 Sh4Mmu::write_control(u32 value) noexcept {
    if (value & 4) {
        for (auto& e : entries_)
            e.data &= ~0x100u;
        value &= ~4u;
    }
    enabled_ = (value & 1u) != 0;
    return value;
}

void Sh4Mmu::load_entry(u32 mmucr, u32 pteh, u32 ptel, u32 ptea) noexcept {
    auto& e = entries_[(mmucr >> 10) & 63];
    e = {pteh & 0xfffffc00, pteh & 255, ptel & 0x1ffffdff, ptea};
}

u32 Sh4Mmu::read_array(u32 address) const {
    require_array_address(address);
    const auto& e = entries_[(address >> 8) & 63];
    return address < 0xf7000000   ? e.vpn | ((e.data & 4) << 7) | (e.data & 0x100) | e.asid
           : address < 0xf7800000 ? e.data
                                  : e.ptea;
}

void Sh4Mmu::write_array(u32 address, u32 value, u32 mmucr) {
    require_array_address(address);
    auto& e = entries_[(address >> 8) & 63];
    if (address >= 0xf7800000)
        e.ptea = value;
    else if (address >= 0xf7000000)
        e.data = value & 0x1ffffdff;
    else {
        const auto setvd = [&](TlbEntry& entry) {
            entry.data = (entry.data & ~0x104u) | (value & 0x100) | ((value >> 7) & 4);
        };
        if (!(address & 0x80)) {
            e.vpn = value & 0xfffffc00;
            e.asid = value & 255;
            setvd(e);
        } else {
            for (auto& entry : entries_)
                if (page_matches(entry, value) &&
                    ((entry.data & 2) || (mmucr & 0x100) || entry.asid == (value & 255)))
                    setvd(entry);
        }
    }
}
} // namespace emu98
