#include "emu98/machine.hpp"

#include <algorithm>
#include <limits>

namespace emu98 {
namespace {
constexpr u64 never = std::numeric_limits<u64>::max();
// RTC and DMA share one priority field per group. Within each group
// ATI precedes PRI then CUI, and lower DMA channels precede higher ones.
// Preserve the existing order between unrelated sources.
constexpr u32 interrupt_order(u32 event) {
    switch (event) {
    case 0x480:
    case 0x4c0:
    case 0xa80:
    case 0xac0:
        return event ^ 0x40u;
    case 0x800:
    case 0x820:
    case 0x840:
    case 0x860:
        return event ^ 0x60u;
    case 0xb80:
    case 0xba0:
        // 0xbe0 is KEYSC, outside the two-channel DMA group.
        return event ^ 0x20u;
    default:
        return event;
    }
}
} // namespace
void Machine::set_sr(u32 value) {
    sh4_set_sr(cpu, value);
}
void Machine::record_mmu_fault(const MmuFault& fault) {
    if (profile.architecture == CpuArchitecture::sh3) {
        regs_[0xfffffffc] = fault.va;
        regs_[0xfffffff0] = (reg(0xfffffff0) & 255u) | (fault.va & 0xfffffc00u);
        return;
    }
    write(0xff00000c, 4, fault.va);
    write(0xff000000, 4, (reg(0xff000000) & 0xff) | (fault.va & 0xfffffc00));
}
void Machine::raise_irq(u32 event, u32 level) {
    for (auto p : pending_)
        if (p.event == event)
            return;
    pending_.push_back({event, level});
}
bool Machine::deep_standby() const noexcept {
    // The original GII OFF routine writes 0x20 before SLEEP. 0x80 is
    // also used by its normal interruptible idle path; do not conflate them.
    return profile.architecture == CpuArchitecture::sh4a && cpu.sleeping &&
           (reg(0xa4150020) & 0x20u);
}
bool Machine::standby_wake_event(u32 event) const noexcept {
    if (!deep_standby())
        return true;
    // Native OFF leaves the RTC-clock timer 3 running for examination
    // indication. It must be able to resume the saved standby context;
    // disabled or acknowledged timers must not wake it.
    const bool rtc_timer = event == 0x900 && etmu_[3].active && (etmu_[3].control & 3u) == 3u;
    return rtc_timer || event == 0xa80 || event == 0xaa0 || event == 0xac0 ||
           (event == 0xbe0 && (keys_[0] & 1u));
}
int Machine::best_irq() {
    int best = -1;
    for (unsigned i = 0; i < pending_.size();) {
        bool masked = false;
        int pri = irq_priority(pending_[i].event, masked);
        if (pri == 0) {
            pending_.erase(pending_.begin() + i);
            if (best >= int(i))
                --best;
            continue;
        }
        if (pri > 0)
            pending_[i].level = u32(pri);
        if (!masked && standby_wake_event(pending_[i].event) &&
            (best < 0 || pending_[i].level > pending_[best].level ||
             (pending_[i].level == pending_[best].level &&
              interrupt_order(pending_[i].event) > interrupt_order(pending_[best].event))))
            best = int(i);
        ++i;
    }
    return best;
}
bool Machine::accept_irq() {
    // The INTC checks IMASK in all modes. BL only blocks an awake
    // core, so keep the saved BL value intact when taking a sleep IRQ.
    if (pending_.empty() || ((cpu.sr & BL) && !cpu.sleeping))
        return false;
    int i = best_irq();
    if (i < 0 || pending_[i].level <= ((cpu.sr & IMASK) >> 4))
        return false;
    const auto p = pending_[i];
    cpu.sleeping = false;
    pending_.erase(pending_.begin() + i);
    // A level-sensitive peripheral may still assert after vector entry.
    dirty_ = true;
    cpu.ssr = cpu.sr;
    cpu.spc = cpu.pc;
    cpu.sgr = cpu.r[15];
    cpu.reservation = false;
    if (profile.architecture == CpuArchitecture::sh3) {
        regs_[0xa4000000] = p.event;
        regs_[0xffffffd8] = p.event < 0x600 ? p.event : 0x200u + (15u - p.level) * 0x20u;
    } else
        write(0xff000028, 4, p.event);
    u32 sr = cpu.sr | MD | RB | BL;
    if (profile.architecture == CpuArchitecture::sh4a && (reg(0xff2f0000) & 8))
        sr = (sr & ~IMASK) | (p.level << 4);
    set_sr(sr);
    cpu.pc = cpu.vbr + 0x600;
    ++cpu.interrupts;
    if (trace_calls_)
        push_call_frame({cpu.spc, cpu.pc, cpu.spc, cpu.sgr, CallFrameKind::interrupt});
    return true;
}
struct Machine::WatchPort {
    Machine& machine;
    u32 instruction = 0;
    std::optional<u16> first_opcode;
    void cache_op(u8 op, u32 address) {
        machine.cache_op(op, address);
    }
    unsigned fetched = 0, attempts = 0;
    std::optional<u32> fault_address{};
    u16 fetch_extension(u32 address) {
        const auto value = machine.fetch(address);
        if (machine.trace_instructions_)
            machine.instruction_trace_.back().extension = value;
        return value;
    }
    u16 fetch(u32 address) {
        ++attempts;
        instruction = address;
        machine.trace_pc_.reset();
        const auto opcode = machine.fetch(address);
        ++fetched;
        if (machine.trace_calls_ && !first_opcode)
            first_opcode = opcode;
        if (machine.trace_instructions_)
            machine.record_instruction(address, opcode);
        if (machine.trace_ports_)
            machine.trace_pc_ = address;
        return opcode;
    }
    u32 read(u32 address, unsigned width) {
        const auto value = machine.read(address, width);
        machine.observe_access(instruction, address, width, value, WatchAccess::read);
        return value;
    }
    void write(u32 address, unsigned width, u32 value) {
        machine.write(address, width, value);
        const auto masked = width == 4 ? value : value & ((u32{1} << (8 * width)) - 1);
        machine.observe_access(instruction, address, width, masked, WatchAccess::write);
    }
    bool translation_enabled() const noexcept {
        return machine.translation_enabled();
    }
    void load_tlb() {
        machine.load_tlb();
    }
    void record_mmu_fault(const MmuFault& fault) {
        fault_address = fault.va;
        machine.record_mmu_fault(fault);
    }
};
void Machine::step() {
    if (wait_cycles_)
        run(wait_cycles_);
    run(1);
    if (wait_cycles_)
        run(wait_cycles_);
}
void Machine::sleep_cycles(u64 cycles) {
    // The SH7305 idle trigger makes no progress in a busy loop. Bus
    // waits do not count as SLEEP, even after issuing the SLEEP opcode.
    if (adc_armed_ && !deep_standby() && adc_clock_enabled())
        adc_idle_left_ -= std::min(adc_idle_left_, cycles);
    cpu.idle += cycles;
    cpu.cycles += cycles;
}
void Machine::step_cpu() {
    if (!freezes_.empty())
        apply_debug_freezes();
    auto finish_nor = [&] {
        if (erase_end_)
            finish_erase();
        if (timed_nor_ && timed_nor_->deadline() <= cpu.cycles)
            timed_nor_->advance(memory_.flash_, cpu.cycles);
    };
    if (cpu.sleeping) {
        sleep_cycles(1);
        finish_nor();
        accept_irq();
        if (!freezes_.empty())
            apply_debug_freezes();
        return;
    }
    if (accept_irq()) {
        if (!freezes_.empty())
            apply_debug_freezes();
        if (at_breakpoint())
            return;
    }
    struct Issue {
        bool& active;
        ~Issue() {
            active = false;
        }
    } guard{issuing_};
    issuing_ = true;
    const auto at = cpu.pc;
    if (watchpoints_.empty() && !trace_instructions_ && !trace_ports_ && !trace_calls_)
        Sh4Executor(cpu, pipeline_, *this, profile.architecture).execute_next();
    else {
        WatchPort port{*this, 0, std::nullopt};
        const auto sp = cpu.r[15];
        const auto exceptions = cpu.exceptions;
        try {
            Sh4Executor(cpu, pipeline_, port, profile.architecture).execute_next();
        } catch (...) {
            trace_pc_.reset();
            throw;
        }
        trace_pc_.reset();
        if (trace_instructions_) {
            std::optional<ExceptionTrace> fault;
            if (exceptions != cpu.exceptions)
                fault = ExceptionTrace{cpu.cycles - 1,
                                       port.attempts ? port.instruction : at,
                                       cpu.spc,
                                       cpu.last_exception,
                                       port.fetched != 0 && port.fetched == port.attempts,
                                       port.attempts == 2,
                                       port.fault_address};
            finish_instruction_trace(port.fetched, fault);
        }
        if (trace_calls_)
            record_call_transition(at, sp, port.first_opcode, exceptions);
    }
    if (!freezes_.empty())
        apply_debug_freezes();
    if (basic_binding_)
        observe_basic_execution();
    // The validated MicroPython dispatch sequence stores the bytecode IP
    // immediately before fetching its opcode. Count that edge once. An
    // interrupt can return to the fetch without a new dispatch, whereas a
    // real single-opcode loop repeats the store even at the same IP.
    if (python_ && ((cpu.pc == python_->dispatch && at + 2 == cpu.pc) ||
                    cpu.pc == python_->return_pc || python_->state.stopped))
        observe_python_execution();
    finish_nor();
}
void Machine::tick() {
    advance_alarm();
    if (dma_next_ && cpu.cycles >= dma_next_)
        service_sh4a_dma();
    if (erase_end_)
        finish_erase();
    if (timed_nor_)
        timed_nor_->advance(memory_.flash_, cpu.cycles);
    if (profile.architecture == CpuArchitecture::sh3) {
        update_sh3_wdt();
        auto& t = etmu_[0];
        t.advance(cpu.cycles, timer_clock(t, true), 2);
        if (adc_sw_ && cpu.cycles >= adc_sw_done_)
            complete_adc();
        for (unsigned i = 0; i < tmu_.size(); ++i) {
            auto& timer = tmu_[i];
            timer.advance(cpu.cycles, timer_clock(timer, false), 0x100);
            sync_irq_source(0x400 + i * 0x20, (timer.control & 0x120u) == 0x120u);
        }
        sync_irq_source(0xf00, (t.control & 3u) == 3u);
        sync_irq_source(0x980, (reg(0xa4000088) & 0xc000u) == 0xc000u);
        rtc_latch_periodic();
        sync_irq_source(0x480, (rtc1_ & 9u) == 9u);
        sync_irq_source(0x4c0, (rtc1_ & 0x90u) == 0x90u);
        sync_irq_source(0x4a0, rtc_events_per_two_seconds() && (rtc2_ & 0x80u));
        update_sh3_key_irq();
        sync_sh3_dma_irq();
        if (usb_)
            sync_usb_irq();
        if (serial_->deadline() <= cpu.cycles || serial_->irq()) {
            serial_->advance(cpu.cycles);
            sync_serial_irq();
        }
        return;
    }
    tick_timers();
    sync_sh4a_dma_irq();
    scan_keys();
    if (usb_)
        sync_usb_irq();
    if (serial_->deadline() <= cpu.cycles || serial_->irq()) {
        serial_->advance(cpu.cycles);
        sync_serial_irq();
    }
    if (deep_standby() && (key_flags_ & 8) && (keys_[0] & 1u))
        cpu.sleeping = false;
    rtc_latch_periodic();
    sync_irq_source(0xa80, (rtc1_ & 9u) == 9u);
    sync_irq_source(0xac0, (rtc1_ & 0x90u) == 0x90u);
    sync_irq_source(0xaa0, rtc_events_per_two_seconds() && (rtc2_ & 0x80u));
    sync_irq_source(0xbe0, (key_ctrl_ & 0x8000u) && (key_flags_ & key_ie_));
    advance_adc();
    // Conversion completion is latched even if the module clock stops later.
    sync_irq_source(0x560, (reg(0xa4610088) & 0x8000u) != 0);
}
u64 Machine::next_event() const {
    const bool wait_carry = (rtc1_ & 0x90u) == 0x10u && (rtc2_ & 9u) == 9u;
    if (profile.architecture == CpuArchitecture::sh3) {
        u64 d = timed_nor_ ? timed_nor_->deadline() : never;
        if (wait_carry)
            d = std::min(d, rtc_carry_edge());
        if (erase_end_)
            d = std::min(d, erase_end_);
        if (alarm_next_)
            d = std::min(d, alarm_next_);
        if (reg(0xffffff86) & 0x80u)
            d = std::min(d, timer_next_);
        if (adc_sw_)
            d = std::min(d, adc_sw_done_);
        d = std::min({d, next_timer_event(), serial_->deadline()});
        if (rtc_events_per_two_seconds())
            d = std::min(d, rtc_next_);
        if (tap_active_)
            d = std::min(d, tap_release_ ? tap_release_ - 1 : 0);
        else if (!tap_queue_.empty())
            d = std::min(d, tap_next_ ? tap_next_ - 1 : 0);
        for (auto [k, t] : key_release_at_)
            d = std::min(d, t);
        return d;
    }
    u64 d = std::min(scan_next_, next_timer_event());
    if (wait_carry)
        d = std::min(d, rtc_carry_edge());
    if (dma_next_)
        d = std::min(d, dma_next_);
    if (erase_end_)
        d = std::min(d, erase_end_);
    if (alarm_next_)
        d = std::min(d, alarm_next_);
    if (timed_nor_)
        d = std::min(d, timed_nor_->deadline());
    if (serial_)
        d = std::min(d, serial_->deadline());
    if (rtc_events_per_two_seconds())
        d = std::min(d, rtc_next_);
    if (!deep_standby() && adc_clock_enabled()) {
        if (adc_sw_)
            d = std::min(d, adc_sw_done_);
        if (adc_armed_ && cpu.sleeping && d > cpu.cycles && adc_idle_left_ < d - cpu.cycles)
            d = cpu.cycles + adc_idle_left_;
    }
    if (tap_active_)
        d = std::min(d, tap_release_ ? tap_release_ - 1 : 0);
    else if (!tap_queue_.empty())
        d = std::min(d, tap_next_ ? tap_next_ - 1 : 0);
    for (auto [k, t] : key_release_at_)
        d = std::min(d, t);
    return d;
}
void Machine::run(u64 n) {
    if (n > never - cpu.cycles)
        throw Fault("cycle overflow");
    const auto end = cpu.cycles + n;
    if (!freezes_.empty())
        apply_debug_freezes();
    dirty_ = true;
    while (cpu.cycles < end && !at_breakpoint()) {
        if (wait_cycles_) {
            if (dirty_ || cpu.cycles >= next_event()) {
                dirty_ = false;
                tick();
                drive_keys();
            }
            const auto edge = next_event();
            const auto cycles = std::min(
                {wait_cycles_, end - cpu.cycles, edge <= cpu.cycles ? u64{1} : edge - cpu.cycles});
            wait_cycles_ -= cycles;
            cpu.cycles += cycles;
            continue;
        }
        if (dirty_ || cpu.cycles >= next_event()) {
            dirty_ = false;
            tick();
            step_cpu();
            drive_keys();
            continue;
        }
        auto stop = std::min(end, next_event());
        const auto irq = cpu.sleeping ? best_irq() : -1;
        const bool wake = irq >= 0 && pending_[irq].level > ((cpu.sr & IMASK) >> 4);
        if (cpu.sleeping && !wake) {
            sleep_cycles(stop - cpu.cycles);
            continue;
        }
        while (cpu.cycles < stop && !wait_cycles_ && !dirty_ && !cpu.sleeping && !at_breakpoint())
            step_cpu();
        if (cpu.cycles < stop && !wait_cycles_ && !dirty_ && cpu.sleeping && !pending_.empty() &&
            !at_breakpoint())
            step_cpu();
    }
    if (dma_next_ && cpu.cycles >= dma_next_)
        service_sh4a_dma();
    if (erase_end_)
        finish_erase();
    if (timed_nor_)
        timed_nor_->advance(memory_.flash_, cpu.cycles);
    advance_alarm();
    rtc_latch_periodic();
    advance_adc();
    advance_delay();
    if (serial_) {
        serial_->advance(cpu.cycles);
        sync_serial_irq();
    }
}
} // namespace emu98
