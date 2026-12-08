#pragma once
#include "emu98/cpu_state.hpp"

namespace emu98 {
// A CPU port supplies fetch(address), read(address,width), write(address,width,value),
// load_tlb(), translation_enabled() and record_mmu_fault(fault). Concrete ports are
// selected at compile time so fetch and memory access need no virtual dispatch.
void sh4_set_sr(CpuState& cpu, u32 value);

struct CpuPipeline {
    bool in_slot = false, slot_exception = false;
    u32 slot_pc = 0;
};

// Shared integer interpreter, with a compile-time SH3 reference policy.
// No dependency on Machine, a physical bus, devices or host I/O.
// The scheduler handles interrupts, idle cycles and device deadlines. One execute_next
// call consumes one model cycle, including the existing atomic delayed-branch model.
template <class Port, bool Sh3 = false> class Sh4Executor {
  public:
    Sh4Executor(CpuState& state, CpuPipeline& pipeline, Port& bus)
        : cpu(state), pipeline_(pipeline), bus_(bus) {}

    void execute_next();

  private:
    CpuState& cpu;
    CpuPipeline& pipeline_;
    Port& bus_;
    void execute_instruction();
    void execute_translated();
    void handle_address_fault(const MmuFault& fault, u32 at);
    void execute(u16 op);
    void branch(u32 target);
    void branch_slot(u32 target, u16 op);
    void set_status(u32 value) {
        if constexpr (Sh3)
            value &= 0x700003f3u;
        sh4_set_sr(cpu, value);
    }
    void write_event(u32 sh4_address, u32 sh3_address, u32 value) {
        if constexpr (Sh3)
            bus_.write_exception_register(sh3_address, value);
        else
            bus_.write(sh4_address, 4, value);
    }
    void exception(u32 code, u32 address, u32 vector = 0x100);
    void illegal(u16 op);
    void set_t(bool on) {
        cpu.sr = (cpu.sr & ~T) | u32(on);
    }
};

template <class Port> using Sh3Executor = Sh4Executor<Port, true>;
} // namespace emu98

#include "emu98/detail/sh4_executor.hpp"
