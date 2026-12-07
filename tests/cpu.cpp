// This suite links only the CPU interpreter, not Machine or any devices.
#include "emu98/cpu.hpp"

#include <iostream>
#include <map>
#include <optional>

using namespace emu98;
namespace {
void require(bool condition, const char* message) {
    if (!condition)
        throw Fault(message);
}
class FlatPort {
  public:
    std::array<u8, 4096> bytes{};
    std::map<u32, u32> registers;
    std::optional<MmuFault> fault;
    std::optional<MmuFault> reported;
    bool translated = false;
    unsigned tlb_loads = 0;

    u16 fetch(u32 address) {
        return u16(read(address, 2));
    }
    u32 read(u32 address, unsigned width) {
        check(address, width);
        if (address >= 0xff000000)
            return registers[address];
        u32 value = 0;
        for (unsigned i = 0; i < width; ++i)
            value = (value << 8) | bytes[address + i];
        return value;
    }
    void write(u32 address, unsigned width, u32 value) {
        check(address, width);
        if (address >= 0xff000000) {
            registers[address] = value;
            return;
        }
        for (unsigned i = 0; i < width; ++i)
            bytes[address + i] = u8(value >> (8 * (width - i - 1)));
    }
    void load_tlb() {
        ++tlb_loads;
    }
    bool translation_enabled() const noexcept {
        return translated;
    }
    void record_mmu_fault(const MmuFault& error) {
        reported = error;
    }

  private:
    void check(u32 address, unsigned width) const {
        if (fault && fault->va == address)
            throw *fault;
        if (width != 1 && width != 2 && width != 4)
            throw Fault("Fixture bus width");
        if (address < 0xff000000 && u64(address) + width > bytes.size())
            throw Fault("Fixture address out of bounds");
    }
};
struct Fixture {
    FlatPort bus;
    CpuState cpu;
    CpuPipeline pipeline;
    Sh4Executor<FlatPort> executor{cpu, pipeline, bus};

    Fixture() {
        reset();
    }
    void reset() {
        cpu = CpuState{};
        cpu.pc = 0;
        cpu.sr = MD;
        cpu.vbr = 0x400;
        pipeline = CpuPipeline{};
        bus = FlatPort{};
    }
    void op(u16 opcode) {
        bus.write(cpu.pc, 2, opcode);
        executor.execute_next();
    }
};
void arithmetic() {
    Fixture f;
    struct Case {
        u16 op;
        u32 left, right, initial_t, result, final_t;
    };
    constexpr Case cases[] = {
        {0x301e, 0xffffffff, 0, 1, 0, 1},          // ADDC
        {0x301e, 7, 5, 0, 12, 0},
        {0x301a, 0, 0, 1, 0xffffffff, 1},          // SUBC
        {0x301a, 7, 5, 1, 1, 0},
        {0x301f, 0x7fffffff, 1, 0, 0x80000000, 1}, // ADDV
        {0x301f, 0xffffffff, 1, 1, 0, 0},
        {0x301b, 0x80000000, 1, 0, 0x7fffffff, 1}, // SUBV
        {0x301b, 0, 1, 1, 0xffffffff, 0},
        {0x3012, 0xffffffff, 1, 0, 0xffffffff, 1}, // CMP/HS
        {0x3013, 0xffffffff, 1, 1, 0xffffffff, 0}, // CMP/GE
        {0x3010, 123, 123, 0, 123, 1},             // CMP/EQ
        {0x201c, 0x11223344, 0x11225566, 0, 0x11223344, 1}, // CMP/STR
        {0x201c, 0x11223344, 0xaabbccdd, 1, 0x11223344, 0},
        {0x601a, 0, 0, 0, 0, 0},                  // NEGC
        {0x601a, 0, 0, 1, 0xffffffff, 1},
    };
    for (const auto& test : cases) {
        f.reset();
        f.cpu.r[0] = test.left;
        f.cpu.r[1] = test.right;
        f.cpu.sr |= test.initial_t;
        f.op(test.op);
        require(f.cpu.r[0] == test.result && (f.cpu.sr & T) == test.final_t &&
                    f.cpu.pc == 2 && f.cpu.cycles == 1 && !f.cpu.illegal,
                "Integer arithmetic and flags");
    }
    f.reset();
    f.op(0xe080); // MOV #-128,R0
    require(f.cpu.r[0] == 0xffffff80u, "Sign-extended immediate");
    f.op(0x707f); // ADD #127,R0
    require(f.cpu.r[0] == 0xffffffffu, "Sign-extended addition");
    f.cpu.r[0] = 0x80000001;
    f.op(0x4021); // SHAR R0
    require(f.cpu.r[0] == 0xc0000000u && (f.cpu.sr & T), "Arithmetic shift");
    f.cpu.r[0] = 0x80000000;
    f.cpu.r[1] = 2;
    f.op(0x301d); // DMULS.L R1,R0
    require(f.cpu.mach == 0xffffffffu && f.cpu.macl == 0, "Signed long product");
}
void memory() {
    Fixture f;
    f.cpu.r[1] = 0x200;
    f.bus.write(0x200, 4, 0x80ffabcd);
    f.op(0x6014); // MOV.B @R1+,R0
    require(f.cpu.r[0] == 0xffffff80 && f.cpu.r[1] == 0x201, "Signed byte load and increment");
    f.cpu.r[1] = 0x202;
    f.op(0x6015); // MOV.W @R1+,R0
    require(f.cpu.r[0] == 0xffffabcd && f.cpu.r[1] == 0x204, "Signed word load and increment");
    f.cpu.r[0] = 0x10203040;
    f.op(0x2106); // MOV.L R0,@-R1
    require(f.cpu.r[1] == 0x200 && f.bus.read(0x200, 4) == 0x10203040, "Predecrement store");
    f.op(0x6116); // MOV.L @R1+,R1: same register does not postincrement
    require(f.cpu.r[1] == 0x10203040, "Postincrement register alias");
    f.cpu.r[0] = 0x200;
    f.op(0x0063); // MOVLI.L @R0,R0
    require(f.cpu.reservation && f.cpu.r[0] == 0x10203040, "Load linked");
    f.cpu.r[1] = 0x200;
    f.cpu.r[0] = 0x55667788;
    f.op(0x0173); // MOVCO.L R0,@R1
    require(!f.cpu.reservation && (f.cpu.sr & T) && f.bus.read(0x200, 4) == 0x55667788,
            "Store conditional success");
    f.cpu.r[0] = 0;
    f.op(0x0173);
    require(!(f.cpu.sr & T) && f.bus.read(0x200, 4) == 0x55667788, "Store conditional refusal");
    f.op(0x0038); // LDTLB: not a direct dependency on the SH4A MMU
    require(f.bus.tlb_loads == 1, "TLB operation delegated to port");
}
void control_flow() {
    Fixture f;
    f.bus.write(2, 2, 0x7001);
    f.op(0xb002); // BSR to 8, ADD #1 in the delay slot
    require(f.cpu.pc == 8 && f.cpu.pr == 4 && f.cpu.r[0] == 1 && f.cpu.cycles == 1 &&
                !f.pipeline.in_slot,
            "Atomic delayed subroutine branch");
    f.bus.write(10, 2, 0x7002);
    f.op(0x000b); // RTS
    require(f.cpu.pc == 4 && f.cpu.r[0] == 3, "Delayed return");
    f.reset();
    f.cpu.r[0] = 0x1234;
    f.cpu.bank[0] = 0x5678;
    f.cpu.r[15] = 0x888;
    f.op(0xc307); // TRAPA #7
    require(f.cpu.pc == 0x500 && f.cpu.spc == 2 && f.cpu.ssr == MD && f.cpu.sgr == 0x888 &&
                f.cpu.r[0] == 0x5678 && f.cpu.bank[0] == 0x1234 &&
                f.bus.registers.at(0xff000020) == 28 && f.bus.registers.at(0xff000024) == 0x160,
            "Trap and banked register transition");
    f.bus.write(0x502, 2, 0x0009);
    f.op(0x002b); // RTE
    require(f.cpu.pc == 2 && f.cpu.sr == MD && f.cpu.r[0] == 0x1234, "Exception return");
    f.reset();
    f.bus.write(2, 2, 0xa001);
    f.op(0xa001);
    require(f.cpu.spc == 0 && f.cpu.pc == 0x500 && f.cpu.last_exception == 0x1a0 &&
                f.cpu.illegal == 1,
            "Forbidden delay-slot exception");
}
void translation_faults() {
    Fixture f;
    f.bus.translated = true;
    f.op(0xe02a);
    require(f.cpu.r[0] == 42 && f.cpu.cycles == 1 && !f.bus.reported,
            "Successful translated execution");
    f.reset();
    f.bus.translated = true;
    f.cpu.r[0] = 0x11223344;
    f.cpu.r[15] = 0x300;
    f.bus.fault = MmuFault{0x2fc, 0x60, 0x400};
    f.op(0x2f06); // MOV.L R0,@-R15; store fails after predecrement
    require(f.cpu.r[15] == 0x300 && f.cpu.sgr == 0x300 && f.cpu.spc == 0 && f.cpu.pc == 0x800 &&
                f.bus.reported && f.bus.reported->va == 0x2fc && f.cpu.last_exception == 0x60 &&
                f.cpu.cycles == 1,
            "MMU fault rolls back CPU predecrement and records address");
    f.reset();
    f.bus.translated = true;
    f.cpu.r[15] = 0x300;
    f.bus.fault = MmuFault{0x2fc, 0x60, 0x400};
    f.bus.write(2, 2, 0x2f06);
    f.op(0xb002);
    require(f.cpu.spc == 0 && f.cpu.pr == 0 && f.cpu.r[15] == 0x300 && !f.pipeline.in_slot &&
                !f.pipeline.slot_exception && f.cpu.last_exception == 0x60,
            "Delay-slot MMU fault retains branch PC and rolls back PR");
}
} // namespace
int main() {
    try {
        arithmetic();
        memory();
        control_flow();
        translation_faults();
        std::cout << "Standalone SH4A CPU port and instruction semantics passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
