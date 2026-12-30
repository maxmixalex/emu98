#include "emu98/mmu.hpp"
#include <bit>

namespace emu98 {
namespace {
// LRUI encodes the six pairwise comparisons of the four ITLB slots
// (SH4AL-DSP sec. 7.2.5). Count how many slots are newer to obtain
// the rank of a physical slot in the saved MRU list.
constexpr u32 slot_mask[] = {0x38, 0x26, 0x15, 0x0b};
constexpr u32 slot_used[] = {0x00, 0x20, 0x14, 0x0b};
unsigned slot_rank(u32 control, unsigned slot) {
    return unsigned(std::popcount(((control >> 26) ^ slot_used[slot]) & slot_mask[slot]));
}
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
    // Mixed page sizes, shared entries and SV can turn a unique hit
    // into a multiple hit. Never pick whichever mapping was last used.
    const u32 key =
        (address & 0xfffffc00u) | 0x200u | (privileged ? (mmucr & 0x100u) : 0u) | (pteh & 255u);
    auto& hit = hits_[(address >> 10) & 15];
    if (hit.key != key) {
        unsigned found = 64;
        for (unsigned i = 0; i < entries_.size(); ++i) {
            if (!matches(entries_[i]))
                continue;
            if (found != 64)
                throw MmuFault{address, 0x140, 0xa0000000};
            found = i;
        }
        if (found == 64)
            throw MmuFault{address, write ? 0x60u : 0x40u, 0x400};
        hit = {key, found};
    }
    last_ = hit.index;
    const auto& e = entries_[last_];
    const u32 protection = (e.data >> 5) & 3;
    if ((!privileged && protection < 2) || (write && !(protection & 1)))
        throw MmuFault{address, write ? 0xc0u : 0xa0u, 0x100};
    if (write && !(e.data & 4))
        throw MmuFault{address, 0x80, 0x100};
    const auto mask = page_mask(e);
    return 0xa0000000 | ((e.data & 0x1ffffc00 & ~mask) | (address & mask));
}

bool Sh4Mmu::instruction_miss(u32* mmucr) noexcept {
    unsigned i = 0;
    while (i < instruction_.size() && instruction_[i] != last_)
        ++i;
    const bool miss = i == instruction_.size();
    if (miss)
        --i;
    if (mmucr) {
        for (unsigned slot = 0; slot < 4; ++slot) {
            if (slot_rank(*mmucr, slot) == i) {
                *mmucr = (*mmucr & ~(slot_mask[slot] << 26)) | (slot_used[slot] << 26);
                break;
            }
        }
    }
    for (; i > 0; --i)
        instruction_[i] = instruction_[i - 1];
    instruction_[0] = u8(last_);
    return miss;
}
void Sh4Mmu::invalidate_instruction(unsigned index) noexcept {
    for (auto& i : instruction_)
        if (i == index)
            i = 64;
}
u32 Sh4Mmu::write_control(u32 value, u32 previous) noexcept {
    hits_ = {};
    if (value & 4) {
        instruction_.fill(64);
        for (auto& e : entries_)
            e.data &= ~0x100u;
        value &= ~4u;
    } else if ((value ^ previous) >> 26) {
        // Writing LRUI changes the replacement order, not which pages
        // occupy the four physical slots.
        const auto before = instruction_;
        for (unsigned slot = 0; slot < 4; ++slot)
            instruction_[slot_rank(value, slot)] = before[slot_rank(previous, slot)];
    }
    enabled_ = (value & 1u) != 0;
    return value;
}

void Sh4Mmu::load_entry(u32 mmucr, u32 pteh, u32 ptel, u32 ptea) noexcept {
    hits_ = {};
    invalidate_instruction((mmucr >> 10) & 63);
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
    hits_ = {};
    invalidate_instruction((address >> 8) & 63);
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
            instruction_.fill(64);
            for (auto& entry : entries_)
                if (page_matches(entry, value) &&
                    ((entry.data & 2) || (mmucr & 0x100) || entry.asid == (value & 255)))
                    setvd(entry);
        }
    }
}
} // namespace emu98
