// Experimental SH7337/SH7355 reset-peripheral model. Register locations are
// distinct from SH7305; this file does not implement a complete SH3 SoC.
#include "emu98/machine.hpp"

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
// SCIF2 has a different register arrangement from SH7305 SCIF0. Only
// disconnected, empty-FIFO control/status accesses are modeled at this stage.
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
    default:
        break;
    }
    return std::nullopt;
}
bool boot_latch(u32 address, unsigned width) {
    switch (address) {
    case 0xa44c0000: // external clock configuration
    case 0xa44c0002:
    case 0xa44c0004:
    case 0xa441000c: // SCTDSR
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
    case 0xffffffe0: // MMUCR, translation-off only
    case 0xfffffff0: // PTEH
    case 0xfffffff4: // PTEL
    case 0xfffffff8: // TTB
    case 0xfffffffc: // TEA
    case 0xffffffd0: // TRA
    case 0xffffffd4: // EXPEVT (power-on reset = 0)
    case 0xffffffd8: // INTEVT
    case 0xa4000000: // INTEVT2
        return width == 4;
    case 0xa4000004: // IRR0, no external interrupt sources yet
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
    // Port direction/control and data latches, not yet an electrical keyboard model.
    return (width == 2 && address >= 0xa4000100 && address <= 0xa400011a &&
            !(address & 1u)) ||
           (width == 1 && address >= 0xa4000120 && address <= 0xa400013a &&
            !(address & 1u));
}
// The boot code sweeps invalid tags before enabling caches or translation.
// Cache/TLB contents cannot become valid in this reset-only model.
bool reset_tag_array(u32 address, unsigned width) {
    return width == 4 && !(address & 3u) &&
           ((address >= 0xf0000000 && address < 0xf1000000) ||
            (address >= 0xf2000000 && address < 0xf3000000));
}
} // namespace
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
std::optional<u32> Machine::read_sh3_boot_mmio(u32 address, unsigned width) {
    if (auto alias = timer_alias(address, width))
        return timer_read(*alias);
    if (auto alias = scif_alias(address, width))
        return serial_->read(*alias, width, cpu.cycles);
    // SH3 SDHI is mapped at a4550000. Only the absent-card state is admitted.
    if (address >= 0xa4550000 && address < 0xa4550100) {
        if (!sd_)
            sd_ = std::make_unique<SdController>(std::span<const u8>{});
        return sd_->read(address - 0xa4550000, width);
    }
    if (width == 2 && address >= 0xa4000080 && address <= 0xa400008e &&
        !(address & 1u))
        return reg(address);
    if (width == 1 && address == 0xa40a0008)
        return reg(address);
    if (width == 1 && (address == 0xffffff84 || address == 0xffffff86)) {
        update_sh3_wdt();
        return reg(address);
    }
    if (reset_tag_array(address, width))
        return 0; // all tags invalid; no cache or TLB is populated
    if (boot_latch(address, width))
        return reg(address);
    return std::nullopt;
}
bool Machine::write_sh3_boot_mmio(u32 address, unsigned width, u32 value) {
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
        if (serial_->irq())
            throw Fault("SH3 SCIF interrupt is not implemented");
        return true;
    }
    if (address >= 0xa4550000 && address < 0xa4550100) {
        if (!sd_)
            sd_ = std::make_unique<SdController>(std::span<const u8>{});
        sd_->write(address - 0xa4550000, width, value);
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
    if (width == 2 && (address == 0xa400008a || address == 0xa400008c ||
                       address == 0xa400008e)) {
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
    if (reset_tag_array(address, width)) {
        const u32 valid = address < 0xf1000000 ? 3u : 0x100u;
        if (value & valid)
            throw Fault("SH3 valid cache/TLB tags are not implemented");
        return true;
    }
    if (!boot_latch(address, width))
        return false;
    if (address == 0xa4000004 || address == 0xa4000006 || address == 0xa4000008)
        value = (width == 2 ? value >> 8 : value) & reg(address);
    if (address == 0xffffffe0) {
        if (value & 1u)
            throw Fault("SH3 address translation is not implemented");
        value &= ~4u; // TI invalidates all entries and self-clears
    }
    regs_[address] = value;
    return true;
}
} // namespace emu98
