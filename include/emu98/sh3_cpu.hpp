#pragma once
#include "emu98/cpu.hpp"
#include "emu98/sh3_mmu.hpp"

namespace emu98 {
// SH7709S-class plain-integer reference CPU. The bus provides big-endian
// physical read/write (including canonical P2 aliases), not guest addresses.
// No device topology, cache, DSP, interrupt controller or ROM profile is implied.
template <class Bus> class Sh3Cpu {
  public:
    explicit Sh3Cpu(Bus& bus) : bus_(bus) {}

    static constexpr u32 tra_address = 0xffffffd0;
    static constexpr u32 expevt_address = 0xffffffd4;
    static constexpr u32 intevt_address = 0xffffffd8;

    CpuState& state() noexcept {
        return cpu_;
    }
    const CpuState& state() const noexcept {
        return cpu_;
    }
    Sh3Mmu& mmu() noexcept {
        return mmu_;
    }
    void power_on_reset() {
        cpu_ = CpuState{};
        pipeline_ = CpuPipeline{};
        mmu_ = Sh3Mmu{};
        tra_ = expevt_ = intevt_ = 0;
    }
    void execute_next() {
        if (!cpu_.sleeping)
            Sh3Executor<Sh3Cpu>(cpu_, pipeline_, *this).execute_next();
    }
    // Maskable interrupt entry at an instruction boundary. The SoC's INTC must
    // supply the event code and priority; NMI and INTEVT2 are not modeled here.
    bool accept_interrupt(u32 event, unsigned level) {
        if (level == 0 || level > 15 || event > 0xfff || (event & 31) != 0)
            throw Fault("Invalid reference SH3 interrupt request");
        // SH7709S sleep cancellation permits an interrupt despite BL; IMASK still applies.
        if (((cpu_.sr & BL) && !cpu_.sleeping) || level <= ((cpu_.sr & IMASK) >> 4))
            return false;
        intevt_ = event;
        cpu_.ssr = cpu_.sr;
        cpu_.spc = cpu_.pc;
        sh4_set_sr(cpu_, (cpu_.sr | MD | RB | BL) & 0x700003f3u);
        cpu_.pc = cpu_.vbr + 0x600;
        cpu_.sleeping = false;
        ++cpu_.interrupts;
        return true;
    }
    // The CPU raises the event internally even when TRAPA starts in user mode.
    void write_exception_register(u32 address, u32 value) {
        switch (address) {
        case tra_address:
            tra_ = value & 0x3fc;
            break;
        case expevt_address:
            expevt_ = value & 0xfff;
            break;
        case intevt_address:
            intevt_ = value & 0xfff;
            break;
        default:
            throw Fault("Unknown SH3 exception register");
        }
    }
    u16 fetch(u32 address) {
        return u16(read(address, 2));
    }
    u32 read(u32 address, unsigned width) {
        const auto physical = resolve(address, width, false);
        if (is_mmu_register(physical & ~3u)) {
            require_long(address, width, false);
            return mmu_.read_register(physical);
        }
        if (is_event_register(physical & ~3u)) {
            require_long(address, width, false);
            if (physical == tra_address)
                return tra_;
            return physical == expevt_address ? expevt_ : intevt_;
        }
        return bus_.read(physical, width);
    }
    void write(u32 address, unsigned width, u32 value) {
        const auto physical = resolve(address, width, true);
        if (is_mmu_register(physical & ~3u)) {
            require_long(address, width, true);
            mmu_.write_register(physical, value);
        } else if (is_event_register(physical & ~3u)) {
            require_long(address, width, true);
            write_exception_register(physical, value);
        } else {
            bus_.write(physical, width, value);
        }
    }
    void load_tlb() noexcept {
        mmu_.load_entry();
    }
    bool translation_enabled() const {
        return (mmu_.read_register(Sh3Mmu::mmucr_address) & 1) != 0;
    }
    void record_mmu_fault(const MmuFault& fault) {
        // The MMU itself records VPN/ASID metadata on translation faults.
        // Alignment faults also update TEA but must not change PTEH.
        mmu_.write_register(Sh3Mmu::tea_address, fault.va);
    }

  private:
    Bus& bus_;
    CpuState cpu_{};
    CpuPipeline pipeline_{};
    Sh3Mmu mmu_{};
    u32 tra_ = 0, expevt_ = 0, intevt_ = 0;
    static bool is_mmu_register(u32 address) noexcept {
        return address == Sh3Mmu::mmucr_address || address == Sh3Mmu::pteh_address ||
               address == Sh3Mmu::ptel_address || address == Sh3Mmu::ttb_address ||
               address == Sh3Mmu::tea_address;
    }
    static bool is_event_register(u32 address) noexcept {
        return address == tra_address || address == expevt_address || address == intevt_address;
    }
    static void require_long(u32 address, unsigned width, bool write) {
        if (width != 4)
            throw MmuFault{address, write ? 0x100u : 0xe0u, 0x100};
    }
    u32 resolve(u32 address, unsigned width, bool write) {
        if (width != 1 && width != 2 && width != 4)
            throw Fault("Invalid SH3 access width");
        if ((address & (width - 1)) != 0)
            throw MmuFault{address, write ? 0x100u : 0xe0u, 0x100};
        return mmu_.translate(address, write, (cpu_.sr & MD) != 0);
    }
};
} // namespace emu98
