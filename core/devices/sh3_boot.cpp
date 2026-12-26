// Experimental SH7337/SH7355 reset-peripheral model. Register locations are
// distinct from SH7305; this file does not implement a complete SH3 SoC.
#include "emu98/machine.hpp"

#include <algorithm>

namespace emu98 {
namespace {
// Only explicitly identified reset control registers are retained here.
// Cache control is a latch because this core has no modeled data cache.
constexpr unsigned wdt_divisors[] = {1, 4, 16, 32, 64, 256, 1024, 4096};
// SH3 has a single extended timer, clocked from the RTC oscillator.
std::optional<u32> timer_alias(u32 address, unsigned width) {
    if ((address == 0xa44c0030 || address == 0xa44c003c) && width == 1)
        return address + 0x10000;
    if ((address == 0xa44c0034 || address == 0xa44c0038) && width == 4)
        return address + 0x10000;
    if (address == 0xfffffe92 && width == 1)
        return 0xa4490004;
    if (address >= 0xfffffe94 && address <= 0xfffffeb4) {
        const auto field = (address - 0xfffffe94) % 12;
        if ((field < 8 && !(field & 3u) && width == 4) || (field == 8 && width == 2))
            return 0xa4490008 + address - 0xfffffe94;
    }
    return std::nullopt;
}
// SCIF2 uses different data and status offsets from SH7305 SCIF0.
std::optional<u32> scif_alias(u32 address, unsigned width) {
    switch (address) {
    case 0xa4410000:
    case 0xa4410008:
    case 0xa4410018:
    case 0xa441001c:
        if (width == 2)
            return address - 0xa4410000;
        break;
    case 0xa4410004:
        if (width == 1)
            return 4;
        break;
    case 0xa4410014:
        if (width == 2)
            return 0x10;
        break;
    case 0xa4410020:
        if (width == 1)
            return 0x0c;
        break;
    case 0xa4410024:
        if (width == 1)
            return 0x14;
        break;
    default:
        break;
    }
    return std::nullopt;
}
// SH7337/SH7355 DMA register map. DMARS selects on-chip request sources.
constexpr u32 dma_base = 0xa4000020, dmaor = 0xa4000060, dmars = 0xa4090000;
constexpr u32 sd_fifo = SdController::sh3_base + 0x30;
bool dma_register(u32 address, unsigned width) {
    return (width == 4 && address >= dma_base && address < dmaor && !(address & 3u)) ||
           (width == 2 && (address == dmaor || address == dmars || address == dmars + 4));
}
// SH7355 uses a different word-oriented USB register bank, seen in the
// original 2.00 driver. Keep the disconnected model separate from SH7337.
// The common offsets match the later Renesas pipe controller; the extended
// PHY/configuration registers are inferred from the native initialization.
std::optional<u32> gii_usb_mask(u32 address, unsigned width) {
    if (address == 0xa4480100 && width == 4)
        return 0x3eu;
    if (width != 2)
        return std::nullopt;
    switch (address) {
    case 0xa4480000: // SYSCFG: peripheral only
        return 0x0491u;
    case 0xa4480002: // BUSWAIT
        return 0x000fu;
    case 0xa4480010:
    case 0xa4480012:
        return 0x1000u;
    case 0xa4480020: // CFIFOSEL
        return 0x0400u;
    case 0xa448005c: // DCPCFG
        return 0x0010u;
    case 0xa448005e: // DCPMAXP
        return 0x007fu;
    case 0xa4480030: // INTENB0
    case 0xa4480032: // INTENB1
        return 0xffffu;
    case 0xa448003c: // SOFCFG
        return 0x0020u;
    case 0xa44800c0: // extended configuration, exact known bits
        return 0x5c00u;
    case 0xa44800c2:
        return 0x0081u;
    default:
        return std::nullopt;
    }
}
bool boot_latch(u32 address, unsigned width) {
    switch (address) {
    case 0xa44c0000: // external clock configuration
    case 0xa44c0002:
    case 0xa44c0004:
    case 0xa4410010: // SCFER2, disconnected error status
    case 0xa413fee0: // RYRAR, extended year alarm
    case 0xffffff80: // FRQCR
    case 0xfffffee0: // ICR0
    case 0xfffffee2: // IPRA
    case 0xfffffee4: // IPRB
    case 0xa4000010: // ICR1
    case 0xa4000012: // ICR2
    case 0xa4000014: // PINTER
    case 0xa4000016: // IPRC
    case 0xa4000018: // IPRD
    case 0xa400001a: // IPRE
    case 0xa4080000: // IPRF
    case 0xa4080002: // IPRG
    case 0xa4080004: // IPRH
    case 0xa4080006: // IPRI
        return width == 2;
    case 0xa441000c: // SCTDSR
    case 0xa44c0020: // external clock gate
    case 0xa413fee4: // RCR3
    case 0xa44c0006: // external chip-select control
    case 0xa44c0008: // interrupt pin level control
    case 0xa4050144: // PCCR2
    case 0xa4050146: // PDCR2
    case 0xa4050148: // PECR2
    case 0xa405014a: // PFCR2
    case 0xa405014e: // additional port control used by original reset code
    case 0xa4050150: // PJCR2
    case 0xa405015a: // PNCR2
    case 0xa405015c: // EPINTER, port interrupt configuration
    case 0xa405017b: // PULNCR, pull-up control
    case 0xa4000184: // HIZSDCR, SD pin high-impedance control
    case 0xa40001ac: // OPCR, port operation control
    case 0xffffff82: // STBCR
    case 0xffffff88: // STBCR2
    case 0xa40a0000: // STBCR3
    case 0xa40a0004: // STBCR4
        return width == 1;
    case 0xffffffe0: // MMUCR
    case 0xfffffff0: // PTEH
    case 0xfffffff4: // PTEL
    case 0xfffffff8: // TTB
    case 0xfffffffc: // TEA
    case 0xffffffd0: // TRA
    case 0xffffffd4: // EXPEVT (power-on reset = 0)
    case 0xffffffd8: // INTEVT
    case 0xa4000000: // INTEVT2
        return width == 4;
    case 0xa4000004: // IRR0, PINT0-7 status modeled
    case 0xa4000006: // IRR1
    case 0xa4000008: // IRR2
        return width == 1 || width == 2;
    case 0xffffffec: // CCR1
    case 0xa40000b0: // CCR2
    case 0xa40000b4: // CCR3
        return width == 4 || width == 2;
    default:
        break;
    }
    // BSC configuration only: no external memory wait-state timing.
    if (width == 4 && address >= 0xa4fd0000 && address <= 0xa4fd0050 && !(address & 3u))
        return true;
    // Port direction/control and data latches; Port A inputs are resolved separately.
    return (width == 2 && address >= 0xa4000100 && address <= 0xa400011a && !(address & 1u)) ||
           (width == 1 && address >= 0xa4000120 && address <= 0xa400013a && !(address & 1u));
}
// Cache tags are invalidated by the reset sweep. No data cache is modeled.
// The SH3 TLB arrays are handled independently below.
bool reset_tag_array(u32 address, unsigned width) {
    return width == 4 && !(address & 3u) && address >= 0xf0000000 && address < 0xf1000000;
}
} // namespace
// SH7705 manual chapter 3: four ways, 32 sets, 1/4 KiB pages. The
// canonical array addresses store the physical set, not the ASID-XOR alias.
// Keeping them in the existing register map preserves independent snapshots.
u32 Machine::sh3_tlb_array_address(u32 address) const {
    const auto set = ((address >> 12) ^ ((reg(0xffffffe0) & 2u) ? reg(0xfffffff0) : 0u)) & 31u;
    return (address & 0xff000300u) | (set << 12);
}
void Machine::sh3_mmu_control(u32 value) {
    if (value & 4u)
        for (auto& [address, data] : regs_)
            if ((address & 0xff000000u) == 0xf2000000u)
                data &= ~0x100u;
    regs_[0xffffffe0] = value & 0x133u;
    // Share only the hot-path enable flag; SH4A UTLB entries remain untouched.
    mmu_.write_control(value & 1u);
}
u32 Machine::sh3_translate(u32 address, bool write) {
    auto replacement = reg(0xffffffe0);
    try {
        return sh3_lookup(address, write, replacement);
    } catch (const MmuFault&) {
        regs_[0xffffffe0] = replacement;
        throw;
    }
}
u32 Machine::sh3_lookup(u32 address, bool write, u32& replacement) const {
    const auto control = reg(0xffffffe0), asid = reg(0xfffffff0) & 255u;
    const bool privileged = (cpu.sr & MD) != 0;
    const u32 set = ((address >> 12) ^ ((control & 2u) ? asid : 0u)) & 31u;
    const u32 index = set << 12;
    unsigned match = 4, invalid = 4;
    u32 data = 0, mask = 0;
    for (unsigned way = 0; way < 4; ++way) {
        const auto offset = index | (way << 8);
        const auto tag = reg(0xf2000000 | offset);
        const auto entry = reg(0xf3000000 | offset);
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
    const auto select_way = [&](unsigned way) { replacement = (control & ~0x30u) | (way << 4); };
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
// In the reset stage the original Bootcode polls the WDT in interval mode
// to wait for the clock to settle. Keep the counter in the snapshot's timer
// slot (the SH7305 ADC use of that slot is disabled for SH3). Timing uses the
// nominal model cycle clock, not a calibrated SH3 peripheral clock ratio.
void Machine::update_sh3_wdt() {
    const auto control = reg(0xffffff86);
    if (!(control & 0x80u))
        return;
    const auto divider = wdt_divisors[control & 7u];
    if (cpu.cycles < timer_next_)
        return;
    const auto ticks = (cpu.cycles - timer_next_) / divider + 1;
    const auto count = reg(0xffffff84) + ticks;
    if (count >= 256) {
        if (control & 0x40u)
            throw Fault("SH3 watchdog reset is not implemented");
        if ((reg(0xfffffee4) & 0xf000u) != 0)
            throw Fault("SH3 watchdog interrupt is not implemented");
        regs_[0xffffff86] = control | 8u;
    }
    regs_[0xffffff84] = u32(count & 0xffu);
    timer_next_ += ticks * divider;
}
// Port A senses the ten scan lines driven by B0..7 and M0..1.
// Preserve the output latch independently of the pulled-up input levels.
u32 Machine::sh3_port_a() const {
    u32 low = 0;
    for (unsigned row = 0; row < 10; ++row) {
        const auto pin = row % 8;
        const auto control = reg(row < 8 ? 0xa4000102 : 0xa4000118);
        const auto data = reg(row < 8 ? 0xa4000122 : 0xa4000138);
        if (((control >> (2 * pin)) & 3u) == 1u && !(data & (1u << pin)))
            low |= (keys_[row / 2] >> (8 * (row % 2))) & 0xffu;
    }
    u32 input = 0;
    const auto control = reg(0xa4000100);
    for (unsigned pin = 0; pin < 8; ++pin) {
        if ((control >> (2 * pin)) & 2u)
            input |= 1u << pin;
    }
    return ((reg(0xa4000120) & ~input) | (~low & input)) & 0xffu;
}
void Machine::update_sh3_key_irq() {
    const auto active = (~sh3_port_a() ^ reg(0xa4000012)) & reg(0xa4000014) & 0xffu;
    const auto control = reg(0xa4000100);
    u32 inputs = 0;
    for (unsigned pin = 0; pin < 8; ++pin) {
        if ((control >> (2 * pin)) & 2u)
            inputs |= 1u << pin;
    }
    const bool requested = (active & inputs) != 0;
    if (requested) {
        regs_[0xa4000004] |= 0x80u;
        request_irq(0x700, 0);
    } else {
        regs_[0xa4000004] &= ~0x80u;
        std::erase_if(pending_, [](const auto& p) { return p.event == 0x700; });
    }
}
void Machine::sync_sh3_dma_irq() {
    for (unsigned channel = 0; channel < 4; ++channel) {
        const u32 event = 0x800u + channel * 0x20u;
        const auto control = reg(dma_base + 16u * channel + 12);
        if ((control & 6u) == 6u)
            request_irq(event, 0);
        else
            std::erase_if(pending_,
                          [event](const auto& pending) { return pending.event == event; });
    }
}
void Machine::service_sh3_sd_dma() {
    // DMAOR.DME and both error flags gate all channels. The SDHI asserts
    // its request only while a matching data FIFO transfer is pending.
    if ((reg(dmaor) & 7u) != 1u || !sd_ || !(sd_->regs_[0xd8 / 2] & 2u))
        return;
    for (unsigned channel = 0; channel < 4; ++channel) {
        const u32 base = dma_base + 16u * channel;
        const auto control = reg(base + 12);
        if ((control & 3u) != 1u || ((control >> 8) & 15u) != 8u)
            continue;
        const auto request = (reg(dmars + (channel / 2) * 4) >> (8 * (channel % 2))) & 255u;
        // Native firmware uses C2 (SDHI receive) and C1 (SDHI transmit).
        const bool receiving = request == 0xc2u, transmitting = request == 0xc1u;
        if ((!receiving && !transmitting) || !sd_->busy())
            continue;
        const auto source = sd_->source_;
        if ((receiving && source != SdController::TransferSource::media &&
             source != SdController::TransferSource::scr) ||
            (transmitting && source != SdController::TransferSource::media_write))
            continue;
        auto src = reg(base), dst = reg(base + 4), count = reg(base + 8) & 0xffffffu;
        const auto sm = (control >> 12) & 3u, dm = (control >> 14) & 3u;
        const auto ram_address = receiving ? dst : src;
        const auto mode = receiving ? dm : sm;
        const auto fifo_address = receiving ? src : dst;
        const auto fifo_mode = receiving ? sm : dm;
        const bool halfword = ((control >> 3) & 3u) == 1u;
        // A device request must have a fixed FIFO address and valid RAM
        // destination/source. No host memory or unrelated MMIO is reachable.
        if (!halfword || fifo_mode || fifo_address >= 0xe0000000u ||
            MemoryBus::physical(fifo_address) != MemoryBus::physical(sd_fifo) || mode == 3u ||
            (ram_address & 1u)) {
            regs_[dmaor] |= 4u; // address error; leave count and data unchanged
            return;
        }
        const auto available = (sd_->fifo_size_ - sd_->pos_) / 2u;
        // Zero encodes 2^24 units in the hardware. Transfer only what the
        // device can supply now, preserving any remaining DMA count.
        const auto units = std::min(count ? count : 0x1000000u, available);
        // Preflight the full range (including SH3 on-chip RAM) before touching
        // the FIFO. Address errors must not partially consume a device block.
        const u64 distance = units ? u64(units - 1) * 2 : 0;
        const u64 first = ram_address;
        const u64 last = mode == 1u                        ? first + distance
                         : mode == 2u && first >= distance ? first - distance
                                                           : first;
        const bool overflow =
            (mode == 1u && last > 0xffffffffu) || (mode == 2u && first < distance);
        const auto lower = u32(std::min(first, last)), upper = u32(std::max(first, last));
        const auto region = [&](u32 address) {
            if (address >= 0xe0000000u)
                return 0;
            const auto physical = MemoryBus::physical(address);
            if (physical >= profile.ram_base &&
                u64(physical) + 2 <= u64(profile.ram_base) + profile.ram_bytes)
                return 1;
            if (physical >= 0x05600000u && u64(physical) + 2 <= 0x05600000ull + profile.ilram_bytes)
                return 2;
            return 0;
        };
        if (overflow || !region(lower) || region(lower) != region(upper) ||
            MemoryBus::physical(upper) - MemoryBus::physical(lower) != upper - lower) {
            regs_[dmaor] |= 4u;
            return;
        }
        u32 remaining = count ? count : 0x1000000u;
        for (u32 i = 0; i < units; ++i) {
            if (receiving) {
                const auto data = sd_->read(0x30, 2);
                if (!memory_.write_ram(dst, 2, data))
                    throw Fault("SDHI DMA destination is not RAM");
                if (!freezes_.empty())
                    apply_memory_freezes();
            } else {
                const auto data = memory_.read_ram(src, 2);
                if (!data)
                    throw Fault("SDHI DMA source is not RAM");
                sd_->write(0x30, 2, *data);
            }
            if (sm == 1u)
                src += 2;
            else if (sm == 2u)
                src -= 2;
            if (dm == 1u)
                dst += 2;
            else if (dm == 2u)
                dst -= 2;
            --remaining;
            if (!sd_->busy())
                break;
        }
        regs_[base] = src;
        regs_[base + 4] = dst;
        regs_[base + 8] = remaining & 0xffffffu;
        if (!remaining)
            regs_[base + 12] |= 2u; // TE; hardware count reached zero
    }
    sync_sh3_dma_irq();
}
std::optional<u32> Machine::read_sh3_boot_mmio(u32 address, unsigned width) {
    if (dma_register(address, width))
        return reg(address);
    if (profile.id == fx_sh3_gii_boot.id && address >= 0xa4480000 && address < 0xa4480200) {
        if (usb_ && address < 0xa4480100 && address != 0xa4480010 && address != 0xa4480012 &&
            address != 0xa44800c0)
            return usb_->read(address - 0xa4480000, width);
        if (gii_usb_mask(address, width))
            return reg(address);
        if (width == 2 && address == 0xa4480022)
            return 0x2000u; // Empty, available CFIFO
        if (width == 2 && (address == 0xa4480004 || address == 0xa4480040 || address == 0xa4480060))
            return 0; // detached line / no USB bus events
        return std::nullopt;
    }
    if ((width == 2 && address == 0xa44c0010) ||
        (width == 4 && (address == 0xa44c0014 || address == 0xa44c0018 || address == 0xa44c001c)))
        return reg(address);
    if (width == 1 && address == 0xa4000120)
        return sh3_port_a();
    if (width == 1 && address == 0xa4000128) {
        const auto control = reg(0xa4000108);
        u32 input = 0;
        for (unsigned pin = 0; pin < 8; ++pin)
            if ((control >> (2 * pin)) & 2u)
                input |= 1u << pin;
        return ((reg(address) & ~input) | (profile.port_e_inputs & input)) & 0xffu;
    }
    // Original reset code clears the byte registers in two 32-bit stores.
    if (width == 4 && (address == 0xa4000004 || address == 0xa4000008))
        return (reg(address) << 24) | (address == 0xa4000004 ? reg(address + 2) << 8 : 0u);
    if (width == 2 && (address == 0xa4000004 || address == 0xa4000006 || address == 0xa4000008))
        return reg(address) << 8;
    if (address >= 0xa4480000 && address < 0xa4480100) {
        if (!usb_)
            enable_usb();
        const auto result = usb_->read(address - 0xa4480000, width);
        sync_usb_irq();
        return result;
    }
    if (auto alias = timer_alias(address, width))
        return timer_read(*alias);
    if (auto alias = scif_alias(address, width)) {
        const auto result = serial_->read(*alias, width, cpu.cycles);
        sync_serial_irq();
        return result;
    }
    // SH7337/SH7355 SDHI has the same register offsets at a4550000.
    if (address >= SdController::sh3_base && address < SdController::sh3_base + 0x100) {
        if (!sd_)
            sd_ = std::make_unique<SdController>(std::span<const u8>{});
        return sd_->read(address - SdController::sh3_base, width);
    }
    if (width == 2 && address >= 0xa4000080 && address <= 0xa400008e && !(address & 1u))
        return reg(address);
    if ((width == 1 || width == 2) && address == 0xa40a0008)
        return reg(address);
    if (width == 1 && (address == 0xffffff84 || address == 0xffffff86)) {
        update_sh3_wdt();
        return reg(address);
    }
    if (width == 4 && !(address & 3u) && address >= 0xf2000000 && address < 0xf4000000) {
        const auto canonical = sh3_tlb_array_address(address);
        if (address >= 0xf3000000)
            return reg(canonical) | (reg(canonical - 0x1000000) & 0x100u);
        return reg(canonical);
    }
    if (reset_tag_array(address, width))
        return 0; // cache not modeled
    if (boot_latch(address, width))
        return reg(address);
    return std::nullopt;
}
bool Machine::write_sh3_boot_mmio(u32 address, unsigned width, u32 value) {
    if (dma_register(address, width)) {
        const auto previous = reg(address);
        if (address == dmaor)
            value = (value & ~6u) | (previous & value & 6u);
        else if (address < dmaor && (address & 15u) == 12u)
            value = (value & ~2u) | (previous & value & 2u);
        else if (address < dmaor && (address & 15u) == 8u)
            value &= 0xffffffu;
        regs_[address] = value;
        service_sh3_sd_dma();
        sync_sh3_dma_irq();
        return true;
    }
    if (width == 2 && address == 0xa4000114) {
        regs_[address] = value & (profile.id == fx_sh3_gii_boot.id ? 0x0fffu : 0x00ffu);
        return true;
    }
    if (profile.id == fx_sh3_gii_boot.id && address >= 0xa4480000 && address < 0xa4480200) {
        if (usb_ && address < 0xa4480100 && address != 0xa4480010 && address != 0xa4480012 &&
            address != 0xa44800c0) {
            if (address == 0xa4480000 && (value & 0x40u))
                throw Fault("USB host mode is not implemented");
            usb_->write(address - 0xa4480000, width, value);
            sync_usb_irq();
            return true;
        }
        if (auto mask = gii_usb_mask(address, width)) {
            if (value & ~*mask)
                throw Fault("unsupported SH7355 offline USB configuration");
            regs_[address] = value;
            return true;
        }
        if (width == 2 && address == 0xa4480040)
            return true; // no bus events to acknowledge
        if (width == 2 && address == 0xa4480060 && !(value & ~0x100u))
            return true; // DCP NAK, optional SQCLR
        if (width == 2 && address == 0xa4480022 && value == 0x4000)
            return true; // clear the already empty FIFO
        return false;
    }
    if (width == 4 && (address == 0xa44c0014 || address == 0xa44c0018)) {
        regs_[address] = value;
        return true;
    }
    if (width == 2 && address == 0xa44c0010) {
        if (value & ~7u)
            throw Fault("unsupported SH3 BCD command");
        const auto a = reg(0xa44c0014), b = reg(0xa44c0018);
        int carry = (value & 4u) || ((value & 2u) && (reg(address) & 0x1000u));
        u32 result = 0;
        for (unsigned i = 0; i < 8; ++i) {
            const int x = int((a >> (4 * i)) & 15u), y = int((b >> (4 * i)) & 15u);
            if (x > 9 || y > 9)
                throw Fault("unsupported non-decimal SH3 BCD operand");
            int digit = x + ((value & 1u) ? y + carry : -y - carry);
            carry = (value & 1u) ? digit >= 10 : digit < 0;
            if (carry)
                digit += (value & 1u) ? -10 : 10;
            result |= u32(digit) << (4 * i);
        }
        regs_[0xa44c001c] = result;
        regs_[address] = carry ? 0x1000u : 0u;
        return true;
    }
    if (width == 4 && (address == 0xa4000004 || address == 0xa4000008)) {
        write_sh3_boot_mmio(address, 1, value >> 24);
        if (address == 0xa4000004)
            write_sh3_boot_mmio(address + 2, 1, (value >> 8) & 0xffu);
        return true;
    }
    if (address >= 0xa4480000 && address < 0xa4480100) {
        if (!usb_)
            enable_usb();
        usb_->write(address - 0xa4480000, width, value);
        sync_usb_irq();
        return true;
    }
    if (auto alias = timer_alias(address, width)) {
        if (address >= 0xfffffe94 && (address - 0xfffffe94) % 12 == 8 && (value & 7u) > 3u)
            throw Fault("SH3 external TMU clock is not implemented");
        timer_write(*alias, value);
        return true;
    }
    if (auto alias = scif_alias(address, width)) {
        if (*alias == 0x1c)
            throw Fault("SH3 SCIF FIFO count is read-only");
        serial_->write(*alias, width, value, cpu.cycles);
        sync_serial_irq();
        return true;
    }
    if (address >= SdController::sh3_base && address < SdController::sh3_base + 0x100) {
        if (!sd_)
            sd_ = std::make_unique<SdController>(std::span<const u8>{});
        sd_->write(address - SdController::sh3_base, width, value);
        service_sh3_sd_dma();
        return true;
    }
    // The SH7337/SH7355 ADC uses 16-bit, left-aligned sample registers.
    // Model software-triggered single conversions only. Input voltage and
    // conversion duration are nominal, pending physical measurements.
    if (width == 2 && address == 0xa4000088) {
        if ((value & 0x3000u) == 0x3000u)
            throw Fault("SH3 ADC scan mode is not implemented");
        const auto previous = reg(address);
        regs_[address] = (value & 0x7fffu) | (previous & value & 0x8000u);
        if ((value & 0x2000u) && !adc_sw_) {
            adc_sw_ = true;
            adc_sw_done_ = cpu.cycles + profile.model_ips / 10000;
        } else if (!(value & 0x2000u))
            adc_sw_ = false;
        return true;
    }
    if (width == 2 && (address == 0xa400008a || address == 0xa400008c || address == 0xa400008e)) {
        regs_[address] = value;
        return true;
    }
    // UCLKCR accepts a keyed 16-bit write. The low byte is the clock setting;
    // USB operation itself remains unsupported in this research profile.
    if (width == 2 && address == 0xa40a0008) {
        if ((value & 0xff00u) == 0xa500u)
            regs_[address] = value & 0xffu;
        return true;
    }
    if (width == 2 && (address == 0xffffff84 || address == 0xffffff86)) {
        const u32 key = address == 0xffffff84 ? 0x5a00u : 0xa500u;
        if ((value & 0xff00u) == key) {
            update_sh3_wdt();
            if (address == 0xffffff86) {
                // Overflow flags can be cleared, but not set by software.
                regs_[address] = (value & 0xe7u) | (reg(address) & value & 0x18u);
            } else
                regs_[address] = value & 0xffu;
            timer_next_ = cpu.cycles + wdt_divisors[reg(0xffffff86) & 7u];
        }
        return true;
    }
    if (width == 4 && !(address & 3u) && address >= 0xf2000000 && address < 0xf4000000) {
        const auto canonical = sh3_tlb_array_address(address);
        if (address >= 0xf3000000)
            regs_[canonical] = value & 0x1ffffc7eu;
        else
            regs_[canonical] = value & 0xfffe0dffu;
        return true;
    }
    if (reset_tag_array(address, width)) {
        if (value & 3u)
            throw Fault("SH3 valid cache tags are not implemented");
        return true;
    }
    if (!boot_latch(address, width))
        return false;
    if (address == 0xa4000004 || address == 0xa4000006 || address == 0xa4000008)
        value = ((width == 2 ? value >> 8 : value) & reg(address)) |
                (address == 0xa4000004 ? reg(address) & 0xc0u : 0u);
    if (address == 0xffffffe0) {
        sh3_mmu_control(value);
        return true;
    }
    if (address == 0xfffffff0)
        value &= 0xfffffcffu;
    if (address == 0xfffffff4)
        value &= 0x1ffffd7eu;
    regs_[address] = value;
    if (address == 0xa400001a)
        sync_sh3_dma_irq();
    return true;
}
} // namespace emu98
