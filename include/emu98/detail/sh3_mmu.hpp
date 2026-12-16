#pragma once
#include "emu98/mmu.hpp"
#include <map>

namespace emu98::detail::sh3 {
using Registers = std::map<u32, u32>;

inline u32 lookup(const Registers& regs, u32 address) {
    const auto i = regs.find(address);
    return i == regs.end() ? 0u : i->second;
}

inline void load(Registers& regs) {

    const auto control = lookup(regs, 0xffffffe0), pteh = lookup(regs, 0xfffffff0),
               ptel = lookup(regs, 0xfffffff4);
    const u32 set = ((pteh >> 12) ^ ((control & 2u) ? pteh : 0u)) & 31u;
    const u32 offset = (set << 12) | (((control >> 4) & 3u) << 8);
    regs[0xf2000000 | offset] = (pteh & 0xfffe0cffu) | (ptel & 0x100u);
    regs[0xf3000000 | offset] = ptel & 0x1ffffc7eu;
}

// SH7705 manual chapter 3: four ways, 32 sets, 1/4 KiB pages. The
// canonical array addresses store the physical set, not the ASID-XOR alias.
// Keeping them in the existing register map preserves independent snapshots.
inline u32 array_address(const Registers& regs, u32 address) {
    const auto set =
        ((address >> 12) ^ ((lookup(regs, 0xffffffe0) & 2u) ? lookup(regs, 0xfffffff0) : 0u)) & 31u;
    return (address & 0xff000300u) | (set << 12);
}
inline void control_write(Registers& regs, Sh4Mmu& mmu, u32 value) {
    if (value & 4u)
        for (auto& [address, data] : regs)
            if ((address & 0xff000000u) == 0xf2000000u)
                data &= ~0x100u;
    regs[0xffffffe0] = value & 0x133u;
    // Share only the hot-path enable flag; SH4A UTLB entries remain untouched.
    mmu.write_control(value & 1u);
}
inline u32 translate(Registers& regs, u32 address, bool write, bool privileged) {
    const auto control = lookup(regs, 0xffffffe0), asid = lookup(regs, 0xfffffff0) & 255u;

    const u32 set = ((address >> 12) ^ ((control & 2u) ? asid : 0u)) & 31u;
    const u32 index = set << 12;
    unsigned match = 4, invalid = 4;
    u32 data = 0, mask = 0;
    for (unsigned way = 0; way < 4; ++way) {
        const auto offset = index | (way << 8);
        const auto tag = lookup(regs, 0xf2000000 | offset);
        const auto entry = lookup(regs, 0xf3000000 | offset);
        if (!(tag & 0x100u)) {
            if (invalid == 4)
                invalid = way;
            continue;
        }
        const u32 page_mask = (entry & 0x10u) ? 0xfffu : 0x3ffu;
        if (((tag ^ address) & 0xfffe0c00u & ~page_mask) ||
            (!(entry & 2u) && !(privileged && (control & 0x100u)) && (tag & 255u) != asid))
            continue;
        if (match != 4)
            throw MmuFault{address, 0x140, 0x100};
        match = way;
        data = entry;
        mask = page_mask;
    }
    const auto select_way = [&](unsigned way) {
        regs[0xffffffe0] = (control & ~0x30u) | (way << 4);
    };
    if (match == 4) {
        select_way(invalid < 4 ? invalid : (((control >> 4) + 1u) & 3u));
        throw MmuFault{address, write ? 0x60u : 0x40u, 0x400};
    }
    const auto protection = (data >> 5) & 3u;
    if ((!privileged && protection < 2) || (write && !(protection & 1u))) {
        select_way(match);
        throw MmuFault{address, write ? 0xc0u : 0xa0u, 0x100};
    }
    if (write && !(data & 4u)) {
        select_way(match);
        throw MmuFault{address, 0x80, 0x100};
    }
    return 0xa0000000u | (data & 0x1ffffc00u & ~mask) | (address & mask);
}
} // namespace emu98::detail::sh3
