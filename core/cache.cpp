#include "emu98/machine.hpp"
#include <algorithm>
namespace emu98 {
void Machine::configure_bus(BusTiming timing) {
    if ((timing.bus_hz && (timing.bus_hz < 1000000 || timing.bus_hz > 500000000)) ||
        !timing.ram_first || !timing.ram_next || timing.ram_next > 256 || timing.ram_first > 256)
        throw Fault("Invalid bus timing");
    if (dma_next_ && !timing.bus_hz)
        throw Fault("Cannot disable bus timing during DMA");
    bus_ = timing;
}
u64 Machine::bus_cost(u32 p, unsigned bytes) const {
    const bool rom = p < memory_.flash_.size();
    if (!rom && (p < profile.ram_base || p - profile.ram_base >= profile.ram_bytes))
        return 0;
    // BSC CS0WCR.WR, SH7705 table 8. Adopt the same encoding on SH7305.
    // External x16 flash. Counts model serialized transfers, no overlap.
    const auto beats = (bytes + (p & 1) + 1) / 2;
    unsigned clocks = bus_.ram_first + (beats - 1) * bus_.ram_next;
    if (rom) {
        constexpr unsigned waits[] = {0, 1, 2, 3, 4, 5, 6, 8, 10, 12, 14, 18, 24};
        const auto control =
            reg(profile.architecture == CpuArchitecture::sh3 ? 0xa4fd0024 : 0xfec10024, 0x500);
        const auto code = (control >> 7) & 15u;
        if (code >= std::size(waits))
            throw Fault("Reserved CS0 wait setting");
        clocks = beats * (1 + waits[code]);
    } else if (profile.architecture == CpuArchitecture::sh4a && regs_.contains(0xfec1002c)) {
        // CS3WCR: closed-row SDRAM estimate. Include precharge, RAS-to-CAS
        // and CAS in first-beat latency. No row-hit or refresh prediction.
        const auto w = reg(0xfec1002c);
        const unsigned first = 3 + ((w >> 13) & 3) + ((w >> 10) & 3) + ((w >> 7) & 3);
        clocks = std::max(first, unsigned(bus_.ram_first)) + (beats - 1) * bus_.ram_next;
    }
    return (u64(clocks) * profile.model_ips + bus_.bus_hz - 1) / bus_.bus_hz;
}
void Machine::transfer_bus(u32 p, unsigned bytes) {
    if (!issuing_ || !bus_.bus_hz)
        return;
    auto stalls = bus_cost(p, bytes);
    if (!stalls)
        return;
    // A unit already granted to the DMAC owns the bus through its write.
    if (dma_next_ > cpu.cycles + wait_cycles_)
        stalls += dma_next_ - cpu.cycles - wait_cycles_;
    bus_stats_.beats += (bytes + (p & 1) + 1) / 2;
    wait_cycles_ += stalls;
    bus_stats_.stalls += stalls;
}
void Machine::CacheBank::configure(u32 count, unsigned length) {
    sets = count;
    size = length;
    lines.assign(4 * sets, {});
}
void Machine::CacheBank::touch(u32 va, CacheLine& line) {
    auto* group = &lines[((va / size) & (sets - 1)) * 4];
    const auto rank = line.valid ? line.rank : 4;
    for (unsigned i = 0; i < 4; ++i)
        if (group[i].valid && group[i].rank < rank && group[i].rank < 3)
            ++group[i].rank;
    line.rank = 0;
}
void Machine::CacheBank::invalidate(u32 va, CacheLine& line) {
    // Close the hole in the LRU order. Otherwise refilling a recently
    // invalidated way gives two lines the oldest rank on the next miss.
    if (line.valid) {
        auto* group = &lines[((va / size) & (sets - 1)) * 4];
        for (unsigned i = 0; i < 4; ++i)
            if (group[i].valid && group[i].rank > line.rank)
                --group[i].rank;
    }
    line.valid = line.dirty = false;
    line.rank = 0;
}
Machine::CacheLine* Machine::CacheBank::find(u32 va, u32 pa, bool allocate) {
    auto* group = &lines[((va / size) & (sets - 1)) * 4];
    auto* victim = group;
    const auto base = pa & ~(size - 1);
    for (unsigned i = 0; i < 4; ++i) {
        auto& line = group[i];
        if (line.valid && line.base == base)
            return &line;
        if (victim->valid && (!line.valid || line.rank > victim->rank))
            victim = &line;
    }
    return allocate ? victim : nullptr;
}
Machine::CacheBank& Machine::cache_bank(bool instruction) {
    const bool unified = profile.architecture == CpuArchitecture::sh3;
    auto& bank = instruction && !unified ? icache_ : dcache_;
    if (!bank.sets)
        bank.configure(unified && ((reg(0xa40000b4) >> 16) & 255u) == 2 ? 512 : 256,
                       unified ? 16 : 32);
    return bank;
}
void Machine::set_ccr(u32 value) {
    const bool sh3 = profile.architecture == CpuArchitecture::sh3;
    if (value & 8)
        dcache_ = {};
    if (!sh3 && (value & 0x800))
        icache_ = {};
    ccr_ = sh3 ? value & 7u : value & ~0x808u;
    regs_[sh3 ? 0xffffffec : 0xff00001c] = ccr_;
}
bool Machine::cacheable(u32 va, u32 p, bool instruction) const {
    const bool sh3 = profile.architecture == CpuArchitecture::sh3;
    if (!(ccr_ & (instruction && !sh3 ? 0x100u : 1u)) || (va >= 0xa0000000 && va < 0xc0000000) ||
        va >= 0xe0000000)
        return false;
    if (p >= memory_.flash_.size() &&
        (p < profile.ram_base || p - profile.ram_base >= profile.ram_bytes))
        return false;
    return !mmu_.translates(va) || ((sh3 ? sh3_ptel_ : mmu_.last_page()) & 8u);
}
void Machine::write_back(CacheBank& bank, CacheLine& line) {
    if (!line.valid || !line.dirty)
        return;
    if (line.base < memory_.flash_.size()) {
        // CS0 is an x16 bus. An evicted line drives consecutive halfwords,
        // never an array copy. Without a valid command sequence the chip
        // ignores those cycles; the CPU still completes the eviction.
        for (u32 i = 0; i < bank.size; i += 2) {
            const auto word = (u32(line.bytes[i]) << 8) | line.bytes[i + 1];
            try {
                flash_write(line.base + i, 2, word);
            } catch (const NorCommandRejected&) {
                // Timed NOR has already counted and decoded this rejected beat.
            }
        }
    } else {
        if (line.base < profile.ram_base ||
            line.base - profile.ram_base > memory_.ram_.size() - bank.size)
            throw Fault("Cache write-back outside RAM");
        std::copy_n(line.bytes.begin(), bank.size,
                    memory_.ram_.begin() + (line.base - profile.ram_base));
    }
    transfer_bus(line.base, bank.size);
    ++bus_stats_.writebacks;
    line.dirty = false;
}
Machine::CacheLine& Machine::fill(CacheBank& bank, u32 va, u32 p, bool allocate_only) {
    auto& line = *bank.find(va, p, true);
    const auto base = p & ~(bank.size - 1);
    if (!line.valid || line.base != base) {
        write_back(bank, line);
        std::array<u8, 32> data{};
        if (!allocate_only) {
            if (base < memory_.flash_.size()) {
                if ((timed_nor_ && !timed_nor_->array_idle()) || erase_end_) {
                    for (unsigned i = 0; i < bank.size; i += 2) {
                        const auto word = flash_read(base + i, 2);
                        data[i] = u8(word >> 8);
                        data[i + 1] = u8(word);
                    }
                } else
                    std::copy_n(memory_.flash_.begin() + base, bank.size, data.begin());
            } else
                std::copy_n(memory_.ram_.begin() + (base - profile.ram_base), bank.size,
                            data.begin());
            transfer_bus(base, bank.size);
        }
        if (&bank == &icache_)
            ++bus_stats_.instruction_misses;
        else
            ++bus_stats_.data_misses;
        line.bytes = data;
        line.base = base;
        line.dirty = false;
    }
    if (!line.valid || line.rank)
        bank.touch(va, line);
    line.valid = true;
    return line;
}
u32 Machine::cached_read(u32 va, u32 p, unsigned width, bool instruction) {
    auto& bank = cache_bank(instruction);
    const auto off = p & (bank.size - 1);
    auto& line = fill(bank, va, p);
    if (off + width > bank.size) {
        u32 result = 0;
        for (unsigned i = 0; i < width; ++i)
            result = (result << 8) | data_read(va + i, 1, instruction);
        return result;
    }
    return MemoryBus::read_be(std::span(line.bytes).subspan(off, width));
}
bool Machine::copy_back_enabled(u32 va, u32 p) const {
    const bool sh4 = profile.architecture == CpuArchitecture::sh4a;
    if (va >= 0x80000000 && va < 0xa0000000) {
        if (sh4 && bus_.coherent_p1_ram && p >= profile.ram_base &&
            p - profile.ram_base < profile.ram_bytes)
            return false;
        return (ccr_ & 4u) != 0;
    }
    return mmu_.translates(va) && sh4 ? !(mmu_.last_page() & 1u) : !(ccr_ & 2u);
}
bool Machine::cached_write(u32 va, u32 p, unsigned width, u32 value) {
    auto& bank = cache_bank(false);
    const bool copy_back = copy_back_enabled(va, p);
    const auto off = p & (bank.size - 1);
    if (off + width > bank.size)
        throw Fault("Unaligned cache store");
    // Write-through misses bypass the cache. Update hits only after a
    // successful bus write. In particular, a rejected NOR command cannot
    // leave fabricated bytes in a resident line.
    CacheLine* line = nullptr;
    if (copy_back)
        line = &fill(bank, va, p);
    else {
        line = bank.find(va, p, false);
        if (!line)
            return false;
        if (p < memory_.flash_.size())
            flash_write(p, width, value);
        else if (!memory_.write_ram(p, width, value))
            throw Fault("Unmapped cache store");
        transfer_bus(p, width);
        bank.touch(va, *line);
    }
    for (unsigned j = 0; j < width; ++j)
        line->bytes[off + j] = u8(value >> (8 * (width - j - 1)));
    if (copy_back)
        line->dirty = true;
    return true;
}
void Machine::cache_op(u8 op, u32 va) {
    const bool instruction = op == 0xd3 || op == 0xe3;
    const bool hint = op == 0x83 || op == 0xd3;
    if (va >= 0xe0000000 || (hint && va >= 0x80000000 && !(cpu.sr & MD)))
        return;
    // SH-4A §7: permission and TLB checks apply even on a cache miss
    // or when the cache is off. OCBI discards data, so it requires write
    // permission; OCBP and OCBWB check read permission.
    u32 p;
    try {
        p = MemoryBus::physical(translate(va, op == 0xc3 || op == 0x93));
    } catch (const MmuFault& fault) {
        // PREFI suppresses all translation exceptions. PREF still
        // reports a multiple hit on SH-4A.
        if (hint &&
            (instruction || profile.architecture == CpuArchitecture::sh3 || fault.code != 0x140))
            return;
        throw;
    }
    if (!cacheable(va, p, instruction))
        return;
    auto& bank = cache_bank(instruction);
    if (op == 0xc3 && !copy_back_enabled(va, p))
        return;
    if (hint || op == 0xc3) {
        fill(bank, va, p, op == 0xc3);
        return;
    }
    if (auto* line = bank.find(va, p, false)) {
        if (op == 0xa3 || op == 0xb3)
            write_back(bank, *line);
        if (op != 0xb3)
            bank.invalidate(va, *line);
    }
}
bool Machine::cache_array(u32 a, unsigned n, u32& value, bool write) {
    const bool sh3 = profile.architecture == CpuArchitecture::sh3;
    const auto area = a >> 24;
    if (n != 4 || (a & 3u) ||
        (area != 0xf0 && area != 0xf1 && (sh3 || (area != 0xf4 && area != 0xf5))))
        return false;
    if (!sh3 && (a & 0xffffffu) >= 0x8000)
        return false;
    const bool data = area & 1u;
    auto& bank = cache_bank(area < 0xf4);
    const auto off = a & (bank.size - 1);
    auto* line =
        &bank.lines[((a / bank.size) & (bank.sets - 1)) * 4 + ((a / (bank.sets * bank.size)) & 3u)];
    if (data) {
        if (write)
            for (unsigned j = 0; j < 4; ++j)
                line->bytes[off + j] = u8(value >> (24 - 8 * j));
        else
            value = MemoryBus::read_be(std::span(line->bytes).subspan(off, 4));
        return true;
    }
    if (off != 0) {
        if (!write || off != (sh3 ? 4u : 8u))
            return false;
        line = bank.find(a, (value & 0x1ffffc00u) | (a & 0x3ffu), false);
        if (!line)
            return true;
        if (line->dirty && !(value & 2u))
            write_back(bank, *line);
    }
    if (!write)
        value = (line->base & 0x1ffffc00u) | (line->dirty ? 2u : 0u) | (line->valid ? 1u : 0u);
    else {
        line->base = (value & 0x1ffffc00u) | (a & 0x3ffu & ~(bank.size - 1));
        if (value & 1u) {
            bank.touch(a, *line);
            line->valid = true;
            line->dirty = (value & 2u) && &bank == &dcache_;
        } else
            bank.invalidate(a, *line);
    }
    return true;
}
} // namespace emu98
