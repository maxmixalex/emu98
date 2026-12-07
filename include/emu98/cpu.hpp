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

// SH4A interpreter. No dependency on Machine, a physical bus, devices or host I/O.
// The scheduler handles interrupts, idle cycles and device deadlines. One execute_next
// call consumes one model cycle, including the existing atomic delayed-branch model.
template <class Port> class Sh4Executor {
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
    void exception(u32 code, u32 address, u32 vector = 0x100);
    void illegal(u16 op);
    void set_t(bool on) {
        cpu.sr = (cpu.sr & ~T) | u32(on);
    }
};
} // namespace emu98

#include "emu98/detail/sh4_executor.hpp"
