#include "emu98/sh3_mmu.hpp"

namespace emu98 {
namespace {
constexpr u32 vpn_mask = 0xfffffc00;
constexpr u32 physical_mask = 0x1ffffc00;
constexpr u32 page_offset(u32 data) noexcept {
    return (data & 0x10) != 0 ? 0xfff : 0x3ff;
}
} // namespace

u32 Sh3Mmu::read_register(u32 address) const {
    switch (address) {
    case mmucr_address:
        return control_;
    case pteh_address:
        return pteh_;
    case ptel_address:
        return ptel_;
    case ttb_address:
        return ttb_;
    case tea_address:
        return tea_;
    default:
        throw Fault("Unknown SH3 MMU register");
    }
}

void Sh3Mmu::write_register(u32 address, u32 value) {
    switch (address) {
    case mmucr_address:
        if ((value & 4) != 0)
            for (auto& set : entries_)
                for (auto& e : set)
                    e.data &= ~valid_bit;
        control_ = value & control_mask;
        break;
    case pteh_address:
        pteh_ = value & (vpn_mask | 0xff);
        break;
    case ptel_address:
        ptel_ = value & data_mask;
        break;
    case ttb_address:
        ttb_ = value;
        break;
    case tea_address:
        tea_ = value;
        break;
    default:
        throw Fault("Unknown SH3 MMU register");
    }
}

unsigned Sh3Mmu::index(u32 address) const noexcept {
    const auto asid_index = (control_ & 2) != 0 ? pteh_ & 31 : 0;
    return ((address >> 12) & 31) ^ asid_index;
}

void Sh3Mmu::select_way(unsigned way) noexcept {
    control_ = (control_ & ~0x30u) | ((way & 3u) << 4);
}

const Sh3Mmu::Entry& Sh3Mmu::entry(unsigned set, unsigned way) const {
    if (set >= sets || way >= ways)
        throw Fault("SH3 TLB index out of range");
    return entries_[set][way];
}

void Sh3Mmu::write_entry(unsigned set, unsigned way, u32 tag, u32 data) {
    if (set >= sets || way >= ways)
        throw Fault("SH3 TLB index out of range");
    entries_[set][way] = {tag & tag_mask, data & data_mask, true};
}

void Sh3Mmu::load_entry() noexcept {
    auto& e = entries_[index(pteh_)][(control_ >> 4) & 3];
    e = {pteh_ & tag_mask, ptel_, true};
}

[[noreturn]] void Sh3Mmu::fault(u32 address, u32 code, u32 vector) {
    tea_ = address;
    pteh_ = (address & vpn_mask) | (pteh_ & 0xff);
    throw MmuFault{address, code, vector};
}

u32 Sh3Mmu::translate(u32 address, bool write, bool privileged) {
    if (!privileged && address >= 0x80000000)
        fault(address, write ? 0x100 : 0xe0, 0x100);
    if (!(control_ & 1) || (address >= 0x80000000 && address < 0xc0000000) ||
        address >= 0xe0000000)
        return address;

    const auto& set = entries_[index(address)];
    unsigned hit = ways, invalid = ways, free = ways;
    for (unsigned way = 0; way < ways; ++way) {
        const auto& e = set[way];
        if (!(e.data & valid_bit) && free == ways)
            free = way;
        const bool shared = (e.data & 2) != 0 || (privileged && (control_ & 0x100) != 0);
        const bool matches = e.initialized &&
                             ((e.tag ^ address) & tag_mask & vpn_mask & ~page_offset(e.data)) == 0 &&
                             (shared || (e.tag & 0xff) == (pteh_ & 0xff));
        if (!matches)
            continue;
        if (!(e.data & valid_bit)) {
            if (invalid == ways)
                invalid = way;
            continue;
        }
        // The reference hardware does not define simultaneous valid hits.
        if (hit != ways)
            throw Fault("Multiple matching SH3 TLB ways");
        hit = way;
    }
    if (hit == ways) {
        if (invalid != ways) {
            select_way(invalid);
            fault(address, write ? 0x60 : 0x40, 0x100);
        }
        select_way(free != ways ? free : ((control_ >> 4) + 1) & 3);
        fault(address, write ? 0x60 : 0x40, 0x400);
    }
    const auto& e = set[hit];
    const auto protection = (e.data >> 5) & 3;
    if ((!privileged && protection < 2) || (write && !(protection & 1))) {
        select_way(hit);
        fault(address, write ? 0xc0 : 0xa0, 0x100);
    }
    if (write && !(e.data & 4)) {
        select_way(hit);
        fault(address, 0x80, 0x100);
    }
    const auto offset = page_offset(e.data);
    return 0xa0000000 | (e.data & physical_mask & ~offset) | (address & offset);
}
} // namespace emu98
