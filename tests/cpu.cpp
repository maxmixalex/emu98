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
        {0x301e, 0xffffffff, 0, 1, 0, 1}, // ADDC
        {0x301e, 7, 5, 0, 12, 0},
        {0x301a, 0, 0, 1, 0xffffffff, 1}, // SUBC
        {0x301a, 7, 5, 1, 1, 0},
        {0x301f, 0x7fffffff, 1, 0, 0x80000000, 1}, // ADDV
        {0x301f, 0xffffffff, 1, 1, 0, 0},
        {0x301b, 0x80000000, 1, 0, 0x7fffffff, 1}, // SUBV
        {0x301b, 0, 1, 1, 0xffffffff, 0},
        {0x3012, 0xffffffff, 1, 0, 0xffffffff, 1},          // CMP/HS
        {0x3013, 0xffffffff, 1, 1, 0xffffffff, 0},          // CMP/GE
        {0x3010, 123, 123, 0, 123, 1},                      // CMP/EQ
        {0x201c, 0x11223344, 0x11225566, 0, 0x11223344, 1}, // CMP/STR
        {0x201c, 0x11223344, 0xaabbccdd, 1, 0x11223344, 0},
        {0x601a, 0, 0, 0, 0, 0}, // NEGC
        {0x601a, 0, 0, 1, 0xffffffff, 1},
    };
    for (const auto& test : cases) {
        f.reset();
        f.cpu.r[0] = test.left;
        f.cpu.r[1] = test.right;
        f.cpu.sr |= test.initial_t;
        f.op(test.op);
        require(f.cpu.r[0] == test.result && (f.cpu.sr & T) == test.final_t && f.cpu.pc == 2 &&
                    f.cpu.cycles == 1 && !f.cpu.illegal,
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
void mac_saturation() {
    for (const auto arch : {CpuArchitecture::sh3, CpuArchitecture::sh4a}) {
        Fixture f;
        Sh4Executor exec(f.cpu, f.pipeline, f.bus, arch);
        const auto accumulate = [&](u16 op, u32 high, u32 low, u32 x, u32 y) {
            f.reset();
            f.cpu.sr |= S;
            f.cpu.mach = high;
            f.cpu.macl = low;
            f.cpu.r[0] = 0x100;
            f.cpu.r[1] = 0x200;
            f.bus.write(0, 2, op);
            const unsigned width = (op == 0x401f ? 2u : 4u);
            f.bus.write(0x100, width, x);
            f.bus.write(0x200, width, y);
            exec.execute_next();
            require(f.cpu.r[0] == 0x100 + width && f.cpu.r[1] == 0x200 + width, "MAC increments");
        };
        accumulate(0x401f, 0x12340000, 0x7fffffff, 1, 1);
        require(f.cpu.mach == 0x12340000 && f.cpu.macl == 0x7fffffff,
                "MAC.W overflow leaves MACH unchanged on SH3/SH4A");
        accumulate(0x001f, 0x1234ffff, 0xffffffff, 1, 1);
        require(f.cpu.mach == 0x12340000 && f.cpu.macl == 0,
                "MAC.L sign-extends only the 48-bit accumulator");
        accumulate(0x001f, 0x12348000, 1, 0xffffffff, 2);
        require(f.cpu.mach == 0x12348000 && f.cpu.macl == 0,
                "MAC.L negative saturation preserves upper MACH bits");
        accumulate(0x001f, 0xaaaa0000, 0, 0x80000000, 0x80000000);
        require(f.cpu.mach == 0xaaaa7fff && f.cpu.macl == 0xffffffff,
                "MAC.L positive saturation at signed 48-bit maximum");
    }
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
void architecture_slots() {
    for (bool sh3 : {false, true}) {
        Fixture f;
        Sh4Executor exec(f.cpu, f.pipeline, f.bus,
                         sh3 ? CpuArchitecture::sh3 : CpuArchitecture::sh4a);
        f.cpu.r[3] = 5;
        f.cpu.r[8] = 1;
        f.bus.write(0, 2, 0x483d);
        exec.execute_next();
        require(f.cpu.r[8] == 32 && !f.cpu.exceptions, "SHLD R3,R8 is not an SGR transfer");
        for (u32 target : {0x200u, 0x202u}) {
            for (u16 op : std::array<u16, 3>{0xd208, 0x9208, 0xc708}) {
                f.reset();
                f.cpu.r[2] = target;
                f.cpu.r[0] = 7;
                f.bus.write(0, 2, 0x422b);
                f.bus.write(2, 2, op);
                const auto rel = target + 2;
                const auto addr = op == 0x9208 ? rel + 16 : (rel & ~3u) + 32;
                f.bus.write(addr, 4, 0x89abcdef);
                // Any read from the sequential literal pool must fail.
                const u32 seq = op == 0x9208 ? 22 : 36;
                f.bus.fault = MmuFault{seq, 0x40, 0x400};
                exec.execute_next();
                if (sh3) {
                    const auto expected = op == 0xd208   ? 0x89abcdefu
                                          : op == 0x9208 ? 0xffff89abu
                                                         : target;
                    require(f.cpu.pc == target && f.cpu.r[2] == expected && !f.cpu.exceptions &&
                                f.cpu.r[0] == (op == 0xc708 ? addr : 7),
                            "SH3 slot uses latched target plus two");
                } else {
                    require(f.cpu.pc == 0x500 && f.cpu.spc == 0 && f.cpu.last_exception == 0x1a0 &&
                                f.cpu.bank[2] == target && f.cpu.bank[0] == 7 && !f.bus.reported,
                            "SH4A slot rejected before literal access or register write");
                }
                f.reset();
                f.bus.write(0, 2, op);
                f.bus.write(op == 0x9208 ? 20 : 36, 4, 0x89abcdef);
                exec.execute_next();
                require(f.cpu.pc == 2 && !f.cpu.exceptions &&
                            (op == 0xc708
                                 ? f.cpu.r[0] == 36
                                 : f.cpu.r[2] == (op == 0x9208 ? 0xffff89abu : 0x89abcdefu)),
                        "Non-slot PC-relative operand");
            }
        }
        for (u16 branch : std::array<u16, 2>{0x8d03, 0x8f03}) {
            f.reset();
            if (branch == 0x8f03)
                f.cpu.sr |= T;
            f.bus.write(0, 2, branch);
            f.bus.write(2, 2, 0x7001);
            exec.execute_next();
            require(f.cpu.pc == (sh3 ? 2u : 4u) && f.cpu.r[0] == (sh3 ? 0u : 1u),
                    "Untaken delayed condition");
        }
        f.reset();
        f.cpu.r[3] = 0x222;
        f.cpu.r[15] = 0x100;
        f.bus.write(0, 4, 0x432b63f6);
        f.bus.write(0x100, 4, 0xdeadbeef);
        exec.execute_next();
        require(f.cpu.pc == 0x222 && f.cpu.r[3] == 0xdeadbeef && f.cpu.r[15] == 0x104,
                "Legal register restore in slot");
        for (u16 op : std::array<u16, 5>{0x00ab, 0x01c3, 0x0163, 0x0173, 0x41a9}) {
            f.reset();
            f.cpu.r[1] = 0x200;
            f.bus.write(0, 2, op);
            exec.execute_next();
            require(f.cpu.last_exception == (sh3 ? 0x180u : 0u), "SH4A-only opcode on SH3");
        }
    }
    for (u16 op : std::array<u16, 4>{0x410e, 0x4107, 0x01d3, 0x01e3}) {
        Fixture f;
        f.bus.write(2, 2, op);
        f.op(0xa002);
        require(f.cpu.last_exception == 0x1a0 && !f.cpu.spc, "SH4A system instruction in slot");
    }
}
void status_fields() {
    for (auto arch : {CpuArchitecture::sh3, CpuArchitecture::sh4a}) {
        Fixture f;
        Sh4Executor exec(f.cpu, f.pipeline, f.bus, arch);
        const auto mask = arch == CpuArchitecture::sh3 ? 0x700003f3u : 0x7fff1fffu;
        for (bool saved : {false, true}) {
            for (bool indirect : {false, true}) {
                f.reset();
                f.cpu.r[8] = indirect ? 0x100 : 0xffffffffu;
                f.bus.write(0x100, 4, 0xffffffffu);
                f.bus.write(0, 2, (indirect ? 0x4807 : 0x480e) | (saved ? 0x30 : 0));
                f.bus.write(2, 2, saved ? 0x0932 : 0x0902);
                exec.execute_next();
                exec.execute_next();
                require(f.cpu.r[9] == mask && (!indirect || f.cpu.r[8] == 0x104),
                        "LDC/LDC.L discard unsupported SR and SSR fields");
            }
        }
    }
}
void dsp_control() {
    Fixture f;
    for (u16 op : std::array<u16, 9>{0x015a, 0x4152, 0x4156, 0x415a, 0x016a, 0x4162, 0x4166, 0x416a,
                                     0xf000}) {
        f.reset();
        f.cpu.r[1] = 0x205;
        f.op(op);
        require(f.cpu.last_exception == 0x180 && f.cpu.bank[1] == 0x205 && !f.bus.reported,
                "Disabled DSP and absent FPU trap before access");
    }
    f.reset();
    f.bus.write(2, 2, 0xf000);
    f.op(0xa001);
    require(f.cpu.last_exception == 0x1a0 && f.cpu.spc == 0, "Disabled DSP in delay slot");
    f.reset();
    f.cpu.sr = MD | DSP;
    f.cpu.r[1] = 0xfedc1234;
    f.op(0x416a);
    f.op(0x026a);
    require(f.cpu.r[2] == 0x1234, "DSR reserved bits read zero");
    f.cpu.r[1] = 0x204;
    f.op(0x4162);
    require(f.cpu.r[1] == 0x200 && f.bus.read(0x200, 4) == 0x1234, "STS.L DSR");
    f.bus.write(0x200, 4, 0xaaaafedc);
    f.op(0x4166);
    require(f.cpu.r[1] == 0x204 && f.cpu.dsr == 0xfedc, "LDS.L DSR");
    f.cpu.sr = DSP | T;
    f.cpu.r[1] = 0xffffffff;
    f.op(0x410e);
    f.op(0x0202);
    require(f.cpu.r[2] == (DSP | T | 0x0fff0c0cu) && f.cpu.sr == f.cpu.r[2],
            "User DSP SR write preserves privilege and flags");
}
void dsp_conditions() {
    Fixture f;
    auto& c = f.cpu;
    auto& r = c.dsp.reg;
    auto packet = [&](u16 alu) {
        f.bus.write(c.pc + 2, 2, alu);
        f.op(0xf800);
    };
    // SH4AL-DSP Software Manual, fig. 6.6. A 32-bit overflow is not a
    // 40-bit over-range. Comparison and accumulation must see both.
    c.sr = MD | DSP;
    c.dsr = 0x200;
    r[8] = r[10] = 0x7fffffff;
    packet(0xb107); // PADD X0,Y0,A0
    require(r[7] == 0xfffffffe && !r[15] && c.dsr == 0x9290, "PADD guard bits and GT");
    packet(0x8d07); // PCLR A0
    require(c.dsr == 0xd240, "PCLR accumulates AZ without losing AGT or AV");
    c.dsr = 0x200;
    packet(0xb108); // PADD X0,Y0,X0
    require(r[8] == 0xfffffffe && c.dsr == 0x9290, "PADD flags precede 32-bit writeback");
    c.dsr = 0;
    r[7] = 0xffffffff;
    r[10] = 1;
    packet(0xb188); // PADD A0,Y0,X0
    require(!r[8] && c.dsr == 0x91, "Nonzero guard prevents Z when low word wraps");
    r[15] = 0x7f;
    c.dsr = 8;
    packet(0xb187); // PADD A0,Y0,A0
    require(!r[7] && r[15] == 0x80 && c.dsr == 0xb9, "GT corrects signed 40-bit wrap");

    c.sr |= S;
    c.dsr = 0x706;
    r[8] = r[10] = 0x7fffffff;
    packet(0xb107);
    require(r[7] == 0x7fffffff && !r[15] && c.dsr == 0x9786 && (c.sr & T),
            "Saturation clears V and DC but preserves overflow for AV and T");
    c.sr = MD | DSP;
    c.dsr = 0;
    for (auto op : std::array<u16, 5>{0x8807, 0xc907, 0x9907, 0x8907, 0x9807}) {
        r[8] = op == 0x8907 ? 0 : 0xffff8000;
        packet(op);
        require(c.dsr & 1, "PABS/PNEG/PINC/PDEC/PRND carry or borrow");
    }
}
void dsp_logic_and_shifts() {
    Fixture f;
    auto& c = f.cpu;
    auto& r = c.dsp.reg;
    auto packet = [&](u16 alu) {
        f.bus.write(c.pc + 2, 2, alu);
        f.op(0xf800);
    };
    c.sr = MD | DSP;
    r[8] = 0x8001ffff;
    r[10] = 0x003f0000; // Signed six-bit -1, upper bits ignored.
    packet(0x8107);     // PSHL X0,Y0,A0
    require(!c.last_exception && r[7] == 0x40000000 && !r[15] && c.dsr == 1,
            "PSHL ignores bit 22 and shifts bit 16 into DC");
    f.reset();
    c.sr = MD | DSP;
    r[7] = 0x8001ffff;
    packet(0x07f7); // PSHL #-1,A0
    require(r[7] == 0x40000000 && c.dsr == 1, "PSHL immediate right carry");
    r[7] = 0x4000ffff;
    c.dsr = 2;
    packet(0x0017); // PSHL #1,A0
    require(r[7] == 0x80000000 && !r[15] && c.dsr == 0x23, "PSHL N uses bit 31 with zero guard");
    for (auto op : std::array<u16, 3>{0x9507, 0xa507, 0xb507}) {
        r[8] = 0x8001ffff;
        r[10] = op == 0xa507 ? 0 : 0xffffffff;
        c.dsr = 2;
        packet(op);
        require(!r[15] && !(r[7] & 0xffff) && c.dsr == 0x23,
                "Logical operations clear guard and LSW");
    }
    c.dsr = 0xb0a;
    c.sr |= T;
    r[8] = 1;
    r[10] = 0;
    packet(0x9507); // PAND X0,Y0,A0
    require(c.dsr == 0x4b4a && !(c.sr & T), "PAND does not assert GE for zero");
    c.dsr = 8;
    r[7] = 1;
    packet(0x1017); // PSHA #1,A0
    require(r[7] == 2 && c.dsr == 8, "PSHA clears GT and signed comparison");
    c.dsr = 0x5555;
    c.sr |= T;
    r[8] = 0x8001ffff;
    packet(0xb607); // DCT POR X0,Y0,A0
    require(r[7] == 0x80010000 && !r[15] && c.dsr == 0x5555 && (c.sr & T),
            "Conditional logical write clears guard but preserves DSR and T");
    // Reference PSHL by shifting a 16-bit word a bit at a time, including
    // both endpoints. All bits outside Sy[21:16] are deliberately set.
    for (int count = -16; count <= 16; ++count) {
        f.reset();
        c.sr = MD | DSP;
        r[8] = 0x9669ffff;
        r[10] = 0xffc0ffff | ((u32(count) & 63u) << 16);
        u16 word = 0x9669;
        bool carry = false;
        for (int n = count; n != 0; n += n < 0 ? 1 : -1) {
            carry = n < 0 ? (word & 1u) != 0 : (word & 0x8000u) != 0;
            word = n < 0 ? u16(word >> 1) : u16(word << 1);
        }
        packet(0x8107);
        const u32 expected = u32(carry) | (word == 0 ? 0x40u : (word & 0x8000u) ? 0x20u : 0u);
        require(!c.last_exception && !r[15] && r[7] == (u32(word) << 16) && c.dsr == expected,
                "PSHL valid count domain");
    }
}
void dsp_packets() {
    Fixture f;
    auto& c = f.cpu;
    c.sr = MD | DSP;
    auto packet = [&](u16 alu, u16 prefix = 0xf800) {
        f.bus.write(c.pc + 2, 2, alu);
        f.op(prefix);
    };
    c.r[1] = 0x40000000;
    f.op(0x418a);
    f.op(0x41aa);
    f.op(0x028a);
    require(c.r[2] == c.r[1], "DSP register transfer");
    packet(0x4000);
    require(c.dsp.reg[12] == 0x20000000, "Fractional PMULS");
    c.r[4] = 0x200;
    c.r[6] = 0x206;
    f.bus.write(0x200, 2, 0x9000);
    f.bus.write(0x206, 2, 0x1000);
    packet(0xb107, 0xf80a);
    require(c.dsp.reg[7] == 0x80000000 && !c.dsp.reg[15] && (c.dsr & 16) &&
                c.dsp.reg[8] == 0x90000000 && c.dsp.reg[10] == 0x10000000 && c.r[4] == 0x202 &&
                c.r[6] == 0x208,
            "ALU reads pre-packet X and Y");
    packet(0x7002);
    require(c.dsp.reg[7] == 0xa0000000 && c.dsp.reg[15] == 255 && c.dsp.reg[12] == 0xf2000000,
            "Parallel addition and signed fractional product");
    c.sr |= S;
    c.dsp.reg[8] = c.dsp.reg[10] = 0x80000000;
    packet(0xb107);
    require(c.dsp.reg[7] == 0x80000000 && c.dsp.reg[15] == 255, "Negative saturation");
    c.r[1] = 0x02020200;
    f.op(0x415e); // LDC R1,MOD. End address in high half, start in low half.
    f.op(0x0098);
    f.op(0xf008);
    require(c.r[4] == 0x200 && (c.sr & 0xc00) == 0x400, "X modulo addressing");
    f.op(0xf008);
    require(c.r[4] == 0x202, "Modulo start advances normally");
    c.r[6] = 0x202;
    c.sr |= 0x800;
    f.op(0xf00a);
    require(c.r[4] == 0x204 && c.r[6] == 0x200,
            "DMY wins over DMX on simultaneous X and Y accesses");
    c.r[4] = 0x210;
    f.op(0xf47b);
    require(f.bus.read(0x210, 4) == 0x80000000 && c.r[4] == 0x214, "MOVS.L postincrement store");
    c.r[6] = 0x201;
    const auto old = c.dsp;
    const auto fault_pc = c.pc;
    packet(0xb107, 0xf80a);
    require(c.dsp == old && c.spc == fault_pc && c.last_exception == 0xe0 && c.bank[4] == 0x214,
            "Second address fault cancels packet");
    f.reset();
    c.sr = MD | DSP;
    f.op(0x8c02);
    f.op(0x8e01);
    f.op(0x8a03);
    f.op(9);
    for (int i = 0; i < 3; ++i)
        f.op(0x7001);
    require(c.r[0] == 3 && c.pc == 10 && !(c.sr & 0xfff0000), "Extended single-instruction repeat");
    f.reset();
    c.sr = MD | DSP;
    c.dsp.rs = c.dsp.re = 12;
    f.bus.write(8, 2, 0xf800);
    f.op(0x8202);
    require(c.dsp.rs == 8 && c.dsp.re == 15, "SETRC includes both halves of 32-bit packet");
    packet(0xffff);
    require(c.last_exception == 0x180 && c.spc == 2, "Reserved DSP arithmetic traps");
}
void precise_faults() {
    Fixture f;
    f.cpu.r[15] = 0x303;
    f.bus.write(2, 2, 0x2f06);
    f.op(0xb002);
    require(f.cpu.last_exception == 0x100 && f.cpu.sgr == 0x303 && f.cpu.pr == 0 &&
                f.cpu.spc == 0 && f.bus.reported && f.bus.reported->va == 0x2ff,
            "Unaligned slot store preserves SP and PR");
    f.reset();
    f.op(0xfffd);
    require(f.cpu.last_exception == 0x180 && f.cpu.spc == 0, "Reserved instruction exception");
    f.reset();
    f.bus.write(2, 2, 0xfffd);
    f.op(0xa001);
    require(f.cpu.last_exception == 0x1a0 && f.cpu.spc == 0, "Reserved instruction in slot");
    f.reset();
    f.cpu.sr |= BL;
    f.op(0xfffd);
    require(f.cpu.pc == 0xa0000000 && f.cpu.vbr == 0 && f.cpu.last_exception == 0x20 &&
                f.bus.registers.at(0xff000024) == 0x20 && f.cpu.illegal == 1,
            "Blocked exception takes manual reset");
    f.reset();
    f.cpu.pc = 3;
    f.executor.execute_next();
    require(f.cpu.last_exception == 0xe0 && f.cpu.spc == 3, "Odd instruction address");
    for (u16 op : std::array<u16, 7>{0x001b, 0x002b, 0x0038, 0x0102, 0x4187, 0x410e, 0x41fa}) {
        f.reset();
        f.cpu.sr = 0;
        f.cpu.r[1] = 0x300;
        f.op(op);
        require(f.cpu.last_exception == 0x180 && f.cpu.bank[1] == 0x300 && !f.bus.tlb_loads &&
                    !f.cpu.sleeping,
                "User privileged instruction");
    }
    f.reset();
    f.cpu.sr = 0;
    f.cpu.gbr = 7;
    f.op(0x0112);
    require(f.cpu.r[1] == 7, "User GBR read");
    f.cpu.r[1] = 0x80001000;
    f.op(0x6016);
    require(f.cpu.last_exception == 0xe0 && f.cpu.bank[1] == 0x80001000, "User access to P1");
    f.reset();
    f.cpu.r[1] = 0x200;
    f.cpu.bank[1] = 0x555;
    f.bus.write(0x200, 4, MD | RB);
    f.op(0x4107);
    require(f.cpu.bank[1] == 0x204 && f.cpu.r[1] == 0x555, "LDC.L increments original bank");
    f.reset();
    f.cpu.r[1] = 0x3ff;
    f.bus.write(0x3ff, 4, 0x12345678);
    f.op(0x41e9);
    require(f.cpu.r[0] == 0x12345678 && f.cpu.r[1] == 0x403, "Explicit unaligned load");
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
        mac_saturation();
        memory();
        control_flow();
        architecture_slots();
        status_fields();
        dsp_control();
        dsp_packets();
        dsp_conditions();
        dsp_logic_and_shifts();
        precise_faults();
        translation_faults();
        std::cout << "Standalone SH4A CPU port and instruction semantics passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
