#pragma once
#include "emu98/cpu_state.hpp"
#include "emu98/profile.hpp"

namespace emu98 {
// A CPU port supplies fetch(address), read(address,width), write(address,width,value),
// load_tlb(), translation_enabled() and record_mmu_fault(fault). Concrete ports are
// selected at compile time so fetch and memory access need no virtual dispatch.
void sh4_set_sr(CpuState& cpu, u32 value);

struct CpuPipeline {
    bool in_slot = false, slot_exception = false;
    u32 slot_pc = 0;
};

// Shared integer interpreter. The architecture comes from the running board. No dependency on
// Machine, a physical bus, devices or host I/O. The scheduler handles interrupts, idle cycles and
// device deadlines. One execute_next call consumes one model cycle, including the existing atomic
// delayed-branch model.
template <class Port> class Sh4Executor {
  public:
    Sh4Executor(CpuState& state, CpuPipeline& pipeline, Port& bus,
                CpuArchitecture architecture = CpuArchitecture::sh4a)
        : cpu(state), pipeline_(pipeline), bus_(bus), sh3_(architecture == CpuArchitecture::sh3) {}

    void execute_next();

  private:
    CpuState& cpu;
    CpuPipeline& pipeline_;
    Port& bus_;
    void execute_instruction();
    void execute_translated();
    void handle_address_fault(const MmuFault& fault, u32 at);
    const bool sh3_;
    bool dsp_control(u16 op);
    void dsp_packet(u16 op);
    void execute(u16 op, u32 relative_pc);
    void branch(u32 target, bool restore_sr = false);
    u16 fetch(u32 address);
    void check_address(u32 address, unsigned width, bool write, bool instruction = false) const;
    u32 read(u32 address, unsigned width);
    void write(u32 address, unsigned width, u32 value);
    void exception(u32 code, u32 address, u32 vector = 0x100);
    void illegal(u16 op);
    void set_t(bool on) {
        cpu.sr = (cpu.sr & ~T) | u32(on);
    }
};
} // namespace emu98

#include "emu98/detail/sh4_executor.hpp"
