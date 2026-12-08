#include "emu98/sh3_cpu.hpp"

#include <iostream>

using namespace emu98;
namespace {
void require(bool value, const char* message) {
    if (!value)
        throw Fault(message);
}
class Memory {
  public:
    std::array<u8, 0x4000> bytes{};
    u32 read(u32 address, unsigned width) const {
        const auto offset = address & 0x1fffffffu;
        if (u64(offset) + width > bytes.size())
            throw Fault("Reference physical read out of range");
        u32 value = 0;
        for (unsigned i = 0; i < width; ++i)
            value = (value << 8) | bytes[offset + i];
        return value;
    }
    void write(u32 address, unsigned width, u32 value) {
        const auto offset = address & 0x1fffffffu;
        if (u64(offset) + width > bytes.size())
            throw Fault("Reference physical write out of range");
        for (unsigned i = 0; i < width; ++i)
            bytes[offset + i] = u8(value >> (8 * (width - i - 1)));
    }
};
struct Fixture {
    Memory memory;
    Sh3Cpu<Memory> core{memory};
    CpuState& cpu = core.state();
    void reset() {
        core.power_on_reset();
        cpu.sr = MD;
        cpu.vbr = 0xa0001000;
    }
    void op(u16 instruction) {
        memory.write(cpu.pc, 2, instruction);
        core.execute_next();
    }
    u32 event() {
        return core.read(Sh3Cpu<Memory>::expevt_address, 4);
    }
};
void arithmetic_and_legality() {
    Fixture f;
    require(f.cpu.pc == 0xa0000000 && f.cpu.sr == (MD | RB | BL | IMASK),
            "Power-on register defaults");
    require(!f.core.translation_enabled() && f.event() == 0, "Power-on MMU and event");
    f.reset();
    f.op(0xe07f); // MOV #127,R0
    f.op(0x7001); // ADD #1,R0
    f.cpu.r[1] = 3;
    f.op(0x401c); // SHAD R1,R0
    require(f.cpu.r[0] == 1024 && f.cpu.cycles == 3, "Shared integer semantics");
    for (const u16 opcode : {u16(0x0063), u16(0x0073), u16(0x00c3), u16(0x00ab), u16(0x003a),
                             u16(0x40a9), u16(0x405a), u16(0x40fa), u16(0xf000), u16(0x404a)}) {
        f.reset();
        f.cpu.sgr = 0x1234;
        f.op(opcode);
        require(f.event() == 0x180 && f.cpu.spc == 0xa0000000 && f.cpu.pc == 0xa0001100 &&
                    f.cpu.sgr == 0x1234 && f.cpu.illegal == 1,
                "Reject later architecture encodings without SH4 SGR side effects");
    }
    f.reset();
    f.cpu.sr = 0;
    f.cpu.pc = 0;
    f.cpu.gbr = 0x4567;
    f.op(0x0012); // STC GBR,R0 is legal from user mode.
    require(f.cpu.r[0] == 0x4567 && f.cpu.pc == 2, "User GBR read");
    f.op(0x0002); // STC SR,R0 is privileged.
    require(f.event() == 0x180 && f.cpu.spc == 2 && f.cpu.bank[0] == 0x4567,
            "User control register protection and bank switch");
}
void trap_and_return() {
    Fixture f;
    f.reset();
    f.cpu.sr = 0;
    f.cpu.pc = 0;
    f.cpu.r[0] = 0x12;
    f.cpu.bank[0] = 0x34;
    f.op(0xc307); // User TRAPA #7 writes TRA internally.
    require(f.event() == 0x160 && f.core.read(Sh3Cpu<Memory>::tra_address, 4) == 28 &&
                f.cpu.ssr == 0 && f.cpu.spc == 2 && f.cpu.pc == 0xa0001100 && f.cpu.r[0] == 0x34,
            "SH3 TRAPA entry and event addresses");
    // Handler in privileged P2; the delay slot fetch must precede the user-mode return.
    f.memory.write(0xa0001102, 2, 0x7001);
    f.op(0x002b);
    require(f.cpu.pc == 2 && f.cpu.sr == 0 && f.cpu.r[0] == 0x13 && f.cpu.bank[0] == 0x34,
            "RTE slot fetch privilege and restored bank execution");
}
void interrupt_and_sleep() {
    Fixture f;
    f.reset();
    f.cpu.sr |= 0x50;
    f.op(0x001b); // SLEEP
    require(f.cpu.sleeping && !f.core.accept_interrupt(0x320, 5), "Masked interrupt");
    f.core.execute_next();
    require(f.cpu.pc == 0xa0000002 && f.cpu.cycles == 1, "Sleeping core does not execute");
    require(f.core.accept_interrupt(0x320, 6), "Higher-priority interrupt accepted");
    require(!f.cpu.sleeping && f.cpu.pc == 0xa0001600 && f.cpu.spc == 0xa0000002 &&
                f.cpu.ssr == (MD | 0x50) && f.cpu.interrupts == 1 &&
                f.core.read(Sh3Cpu<Memory>::intevt_address, 4) == 0x320 &&
                !f.core.accept_interrupt(0x340, 15),
            "Interrupt entry, event register, and BL mask");
    f.reset();
    f.cpu.sr |= BL | 0x50;
    f.op(0x001b);
    require(!f.core.accept_interrupt(0x320, 5), "Sleep cancellation still respects IMASK");
    require(f.core.accept_interrupt(0x320, 6) && (f.cpu.ssr & BL),
            "SH3 sleep accepts higher-priority interrupt despite BL");
}
void guest_tlb_and_faults() {
    Fixture f;
    f.reset();
    constexpr u32 virtual_page = 0x12345000;
    constexpr u32 physical_page = 0x2000;
    // Guest-visible MMU registers, populated with MOV.L rather than direct entry injection.
    f.cpu.r[0] = virtual_page;
    f.cpu.r[1] = Sh3Mmu::pteh_address;
    f.op(0x2102);
    f.cpu.r[0] = physical_page | 0x174; // Valid, 4 KiB, user read/write, dirty.
    f.cpu.r[1] = Sh3Mmu::ptel_address;
    f.op(0x2102);
    f.op(0x0038); // LDTLB
    f.op(0x0009);
    f.cpu.r[0] = 1;
    f.cpu.r[1] = Sh3Mmu::mmucr_address;
    f.op(0x2102);
    f.cpu.r[1] = virtual_page;
    f.memory.write(physical_page, 4, 0x11223344);
    f.op(0x6012); // MOV.L @R1,R0
    require(f.cpu.r[0] == 0x11223344 && f.core.translation_enabled(), "Guest-loaded TLB data");
    f.cpu.pc = virtual_page + 4;
    f.memory.write(physical_page + 4, 2, 0xe255);
    f.core.execute_next();
    require(f.cpu.r[2] == 0x55 && f.cpu.pc == virtual_page + 6, "Translated instruction fetch");
    f.cpu.pc = 0xa0000040;
    f.cpu.r[15] = 0x34567004;
    f.op(0x2f06); // Predecrement into an unmapped page.
    require(f.cpu.pc == 0xa0001400 && f.cpu.spc == 0xa0000040 && f.event() == 0x60 &&
                f.cpu.r[15] == 0x34567004 && f.core.read(Sh3Mmu::tea_address, 4) == 0x34567000,
            "TLB miss vector and precise CPU rollback");
    f.reset();
    f.cpu.r[15] = 0x301;
    f.op(0x2f06);
    require(f.event() == 0x100 && f.cpu.r[15] == 0x301 && f.cpu.pc == 0xa0001100 &&
                f.core.read(Sh3Mmu::tea_address, 4) == 0x2fd,
            "Alignment fault rolls back even with MMU disabled");
    f.reset();
    f.cpu.r[1] = Sh3Mmu::pteh_address + 1;
    f.op(0x6010); // MOV.B from a subword MMU register address.
    require(f.event() == 0xe0 && f.core.read(Sh3Mmu::tea_address, 4) == f.cpu.bank[1],
            "Invalid subword MMU register read");
    f.reset();
    f.cpu.pc = 0xa0000001;
    f.core.execute_next();
    require(f.event() == 0xe0 && f.cpu.spc == 0xa0000001, "Unaligned instruction fetch");
}
} // namespace
int main() {
    try {
        arithmetic_and_legality();
        trap_and_return();
        interrupt_and_sleep();
        guest_tlb_and_faults();
        std::cout << "Standalone plain-SH3 CPU and MMU integration passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
