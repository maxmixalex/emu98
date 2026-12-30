#include "emu98/session.hpp"
#include "emu98/mmu.hpp"

#include <iostream>

using namespace emu98;
namespace {
void require(bool value, const char* message) {
    if (!value)
        throw Fault(message);
}
template <typename F> void fault(F operation, u32 va, u32 code, u32 vector) {
    try {
        operation();
    } catch (const MmuFault& error) {
        require(error.va == va && error.code == code && error.vector == vector,
                "MMU fault metadata");
        return;
    }
    throw Fault("Expected MMU fault");
}
void standalone() {
    Sh4Mmu mmu;
    constexpr u32 va = 0x00234000, pa = 0x08004000, asid = 17;
    require(mmu.translate(va + 4, false, false, 0, 0) == va + 4, "Disabled MMU");
    require(mmu.write_control(1) == 1 && mmu.enabled(), "Address translation enabled");
    fault([&] { mmu.translate(va, false, false, asid, 1); }, va, 0x40, 0x400);
    fault([&] { mmu.translate(va, true, true, asid, 1); }, va, 0x60, 0x400);
    // 4 KiB, valid, user read/write, dirty.
    mmu.load_entry(5u << 10, va | asid, pa | 0x174, 0x55);
    require(mmu.translate(va + 0xffc, false, false, asid, 1) == 0xa8004ffc &&
                mmu.translate(va + 8, true, false, asid, 1) == 0xa8004008,
            "Page translation and cached hit");
    require(mmu.instruction_miss() && !mmu.instruction_miss(), "Instruction TLB fill and reuse");
    require(mmu.translate(0xa8004008, false, false, 0, 1) == 0xa8004008, "Untranslated P2 segment");
    fault([&] { mmu.translate(va, false, false, asid + 1, 1); }, va, 0x40, 0x400);
    require(mmu.translate(va, false, true, asid + 1, 0x101) == 0xa8004000,
            "Supervisor ASID bypass");
    require(mmu.read_array(0xf6000500) == (va | asid | 0x300) &&
                mmu.read_array(0xf7000500) == (pa | 0x174) && mmu.read_array(0xf7800500) == 0x55,
            "Indexed UTLB arrays");
    mmu.write_array(0xf7000500, pa | 0x154, 1);
    fault([&] { mmu.translate(va, true, false, asid, 1); }, va, 0xc0, 0x100);
    mmu.write_array(0xf7000500, pa | 0x170, 1);
    fault([&] { mmu.translate(va, true, false, asid, 1); }, va, 0x80, 0x100);
    mmu.write_array(0xf6000080, va | asid | 0x300, 1);
    require(mmu.translate(va, true, false, asid, 1) == 0xa8004000,
            "Associative dirty/valid update");
    require(mmu.instruction_miss(), "Invalidate instruction hit on UTLB rewrite");
    mmu.write_array(0xf7000500, pa | 0x116, 1);
    require(mmu.translate(va, false, true, asid + 1, 1) == 0xa8004000, "Shared page");
    fault([&] { mmu.translate(va, false, false, asid, 1); }, va, 0xa0, 0x100);
    require(mmu.write_control(5) == 1, "Self-clearing invalidate bit");
    fault([&] { mmu.translate(va, false, true, asid, 1); }, va, 0x40, 0x400);
    require(mmu.write_control(0) == 0 && !mmu.enabled(), "Disable address translation");
}
void protection_matrix() {
    constexpr u32 va = 0x00234000, pa = 0x08004000, asid = 17;
    for (u32 protection = 0; protection < 4; ++protection) {
        for (bool privileged : {false, true}) {
            for (bool write : {false, true}) {
                Sh4Mmu mmu;
                mmu.write_control(1);
                mmu.load_entry(0, va | asid, pa | 0x114 | (protection << 5), 0);
                if ((privileged || protection >= 2) && (!write || (protection & 1)))
                    require(mmu.translate(va, write, privileged, asid, 1) == 0xa8004000,
                            "SH4A protection matrix permits access");
                else
                    fault([&] { mmu.translate(va, write, privileged, asid, 1); }, va,
                          write ? 0xc0 : 0xa0, 0x100);
            }
        }
    }
}
void overlaps() {
    Sh4Mmu mmu;
    constexpr u32 va = 0x00234000, pa = 0x08004000;
    mmu.write_control(1);
    mmu.load_entry(0, va | 1, pa | 0x174, 0);
    require(mmu.translate(va, false, true, 1, 1) == 0xa8004000, "Warm translation");
    mmu.load_entry(1 << 10, (va + 0x400) | 2, pa | 0x164, 0);
    require(mmu.translate(va + 0x400, false, true, 1, 1) == 0xa8004400, "Disjoint ASIDs");
    fault([&] { mmu.translate(va + 0x400, false, true, 1, 0x101); }, va + 0x400, 0x140, 0xa0000000);
    mmu.write_array(0xf7000100, pa | 0x166, 1);
    require(mmu.translate(va, false, true, 1, 1) == 0xa8004000, "Unique part of larger page");
    fault([&] { mmu.translate(va + 0x400, true, true, 1, 1); }, va + 0x400, 0x140, 0xa0000000);
    mmu.write_array(0xf7000100, 0, 1);
    require(mmu.translate(va + 0x400, false, true, 1, 1) == 0xa8004400, "Removing conflict");
}
void fetch_breakpoint() {
    std::vector<u8> rom(gii_sh4a.flash_bytes, u8{0xff});
    std::copy_n("CASIOWIN", 8, rom.begin() + 0x10000);
    Machine m(rom);
    constexpr u32 va = 0x00234000, vbr = 0x88001000;
    require(m.read(0xff000024, 4) == 0, "Power-on EXPEVT");
    m.cpu.pc = va;
    m.cpu.sr = MD;
    m.cpu.vbr = vbr;
    m.write(0xa8004000, 2, 0x7001);      // ADD #1,R0
    m.write(0xa8004002, 4, 0xaffd0009);  // BRA va / NOP
    m.write(vbr + 0x400, 2, 0x0038);     // LDTLB
    m.write(vbr + 0x402, 4, 0x002b0009); // RTE / NOP
    m.write(0xff000004, 4, 0x08004174);
    m.write(0xff000010, 4, 1);
    m.configure_trace(true, false);
    m.add_breakpoint(va);
    require(!m.at_breakpoint() && !m.cpu.exceptions && m.read(0xff00000c, 4) == 0,
            "Pure refill probe");
    m.run(10);
    require(m.at_breakpoint() && m.cpu.pc == va && m.cpu.r[0] == 0 && m.cpu.exceptions == 1,
            "Stop after refill before instruction");
    auto t = m.inspect_trace();
    require(t.exceptions.size() == 1 && t.exceptions.front().code == 0x40 &&
                t.exceptions.front().pc == va && !t.exceptions.front().fetched &&
                t.exceptions.front().fault_address == va && t.instructions.size() == 3 &&
                t.instructions.back().delay_slot && t.instructions.back().completed,
            "Fetch miss trace without fake opcode");
    m.clear_breakpoint();
    m.step();
    m.add_breakpoint(va);
    m.run(5);
    require(m.at_breakpoint() && m.cpu.r[0] == 1, "Real loop still stops immediately");
    m.clear_breakpoint();
    m.clear_trace();
    m.write(0xa8004000, 4, 0x422bd208);
    m.step();
    t = m.inspect_trace();
    require(t.exceptions.size() == 1 && t.exceptions.front().pc == va + 2 &&
                t.exceptions.front().spc == va && t.exceptions.front().fetched &&
                t.exceptions.front().delay_slot && t.instructions.size() == 2 &&
                !t.instructions.front().completed && !t.instructions.back().completed &&
                t.instructions.back().exception == 0x1a0,
            "Rejected slot trace");
    // The failed fetch selected slot 1 for the handler's LDTLB.
    require(m.read(0xf6000100, 4) == (va | 0x300), "Refill uses URC after miss");
    m.write(0xf7000200, 4, 0x08004174);
    m.write(0xf6000200, 4, va | 0x300);
    m.cpu.pc = va;
    m.step();
    require(m.cpu.pc == 0xa0000000 && m.cpu.vbr == 0 && m.cpu.last_exception == 0x140 &&
                m.read(0xff00000c, 4) == va && m.read(0xff000024, 4) == 0x140 &&
                !m.read(0xff000010, 4),
            "Multiple hit enters reset instead of VBR");
}
void cache_instructions() {
    std::vector<u8> rom(gii_sh4a.flash_bytes, 0xff);
    std::copy_n("CASIOWIN", 8, rom.begin() + 0x10000);
    constexpr u32 va = 0x00234000, pc = 0xa8000100;
    const auto execute = [&](u16 op, u32 ptel, u32 ccr, u32 fault_code, bool user = false) {
        Machine m(rom);
        m.write(0xff00001c, 4, ccr);
        m.cpu.r[1] = user ? 0x88000001 : va;
        m.cpu.pc = user ? 0x08000100 : pc;
        m.cpu.sr = user ? 0 : MD;
        m.write(pc, 2, op);
        if (!user) {
            m.write(0xf7000100, 4, ptel);
            m.write(0xf6000100, 4, va | (ptel & 0x100));
            m.write(0xff000010, 4, 1);
        }
        m.step();
        require(m.cpu.last_exception == fault_code && m.cpu.exceptions == unsigned(fault_code != 0),
                "Cache operation address or permission check");
        if (fault_code)
            require(m.read(0xff00000c, 4) == (user ? 0x88000001 : va), "Cache fault address");
    };
    for (u32 ccr : {0u, 0x101u}) {
        execute(0x0193, 0, ccr, 0x60); // OCBI is a write even with no resident line.
        execute(0x0193, 0x08004150, ccr, 0xc0);
        execute(0x0193, 0x08004170, ccr, 0x80);
        execute(0x0193, 0, ccr, 0x100, true);
        for (u16 op : std::array<u16, 3>{0x01a3, 0x01b3, 0x01e3}) {
            execute(op, 0, ccr, 0x40);
            execute(op, 0x08004150, ccr, 0); // Read-only page.
            execute(op, 0, ccr, 0xe0, true);
        }
        execute(0x0183, 0, ccr, 0);
        execute(0x01d3, 0, ccr, 0);
        for (u16 op : std::array<u16, 2>{0x0183, 0x01d3}) {
            Machine guest(rom);
            guest.write(0xff00001c, 4, ccr);
            guest.write(pc, 2, op);
            guest.cpu.pc = pc;
            guest.cpu.r[1] = va;
            for (u32 offset : {0u, 0x100u}) {
                guest.write(0xf7000000 + offset, 4, 0x08004174);
                guest.write(0xf6000000 + offset, 4, va | 0x300);
            }
            guest.write(0xff000010, 4, 1);
            guest.step();
            require(guest.cpu.last_exception == (op == 0x0183 ? 0x140u : 0u),
                    "Only data prefetch reports a multiple TLB hit");
        }
    }
    Machine m(rom);
    m.write(0xff00001c, 4, 1);
    const auto address = [](unsigned i) { return 0x88000000 + i * 0x2000; };
    for (unsigned i : {0, 1, 2, 3, 0, 1, 3})
        (void)m.read(address(i), 4);
    m.cpu.pc = pc;
    m.cpu.r[1] = address(3);
    m.write(pc, 2, 0x0193);
    m.step();
    m.write(0xa8000000, 4, 0x11223344);
    m.write(0xa8004000, 4, 0x55667788);
    (void)m.read(address(4), 4);
    (void)m.read(address(5), 4);
    require(m.read(address(0), 4) == 0 && m.read(address(2), 4) == 0x55667788,
            "After invalidation, replacement evicts oldest line, not lowest-numbered way");
}
void instruction_replacement() {
    Sh4Mmu mmu;
    auto control = mmu.write_control(1);
    for (unsigned i = 0; i < 5; ++i)
        mmu.load_entry(i << 10, i << 12, 0x174, 0);
    const auto access = [&](unsigned page, bool miss, unsigned lrui) {
        (void)mmu.translate(page << 12, false, true, 0, control);
        require(mmu.instruction_miss(&control) == miss && control >> 26 == lrui,
                "ITLB victim selection and use order");
    };
    // Slots 3, 2, 1, 0 fill in that order. Reusing slot 2 makes it newest.
    access(0, true, 0x0b);
    access(1, true, 0x1e);
    access(2, true, 0x38);
    access(3, true, 0);
    access(1, false, 0x14);
    access(4, true, 0x1f);
    access(0, true, 0x39);
    // Reset the ranking from software. Slot 1 still contains page 0.
    control = mmu.write_control(1, control);
    access(0, false, 0x20);
}
void replacement_state() {
    std::vector<u8> rom(gii_sh4a.flash_bytes, 0xff);
    std::copy_n("CASIOWIN", 8, rom.begin() + 0x10000);
    Machine m(rom);
    constexpr u32 va = 0x00234000, pc = 0xa8001000, control = 0xff000010;
    m.cpu.sr = MD;
    m.write(0xa8004000, 4, 0x00090009); // NOP / NOP
    m.write(pc, 4, 0x61226222);         // MOV.L @R2,R1 / MOV.L @R2,R2
    m.write(pc + 4, 2, 0x0038);         // LDTLB
    m.write(0xf7000500, 4, 0x08004174);
    m.write(0xf6000500, 4, va | 0x300);
    m.write(control, 4, (3 << 18) | 1);
    const auto urc = [&] { return (m.read(control, 4) >> 10) & 63u; };
    m.cpu.pc = va;
    m.add_breakpoint(va);
    require(m.at_breakpoint() && m.read(va, 2) == 9 && !urc(),
            "Debugger reads and breakpoint probes leave URC unchanged");
    m.clear_breakpoint();
    m.step();
    require(urc() == 1 && m.read(control, 4) >> 26 == 0x0b, "ITLB miss uses UTLB and fills slot 3");
    auto restored = SnapshotCodec::load(SnapshotCodec::save(m, rom), rom);
    restored->step();
    require(((restored->read(control, 4) >> 10) & 63) == 1,
            "ITLB survives snapshot without bus timing");
    m.step();
    require(urc() == 1, "ITLB hit bypasses UTLB");
    m.cpu.r[2] = va;
    m.cpu.pc = pc;
    m.step();
    require(urc() == 2, "Data load uses UTLB");
    m.step();
    require(urc() == 0 && m.cpu.r[2] == 0x00090009, "Cached data lookup still reaches URB");
    m.write(control, 4, (3 << 18) | (62 << 10) | 1);
    m.cpu.pc = pc;
    m.cpu.r[2] = va;
    m.step();
    require(urc() == 63, "URC initialized above URB increments normally");
    m.step();
    require(!urc(), "URC wraps at 64");
    m.cpu.pc = va + 0x1000;
    m.step();
    require(m.cpu.last_exception == 0x40 && urc() == 1, "Missing page advances URC");
    m.cpu.pc = pc + 4;
    m.write(0xff000004, 4, 0x08005174);
    m.step();
    require(urc() == 1 && m.read(0xf6000100, 4) == ((va + 0x1000) | 0x300),
            "LDTLB consumes the selected slot without advancing URC");
}
void integration() {
    std::vector<u8> rom(gii_sh4a.flash_bytes, u8{0xff});
    std::copy_n("CASIOWIN", 8, rom.begin() + 0x10000);
    Machine m(rom);
    m.write(0xa8004000, 4, 0x12345678);
    m.write(0xff000000, 4, 0x00234011);
    m.write(0xff000004, 4, 0x08004174);
    m.write(0xff000010, 4, 5 << 10);
    m.write(0xf7000500, 4, 0x08004174);
    m.write(0xf6000500, 4, 0x00234311);
    m.write(0xff000010, 4, 1);
    require(m.read(0x00234000, 4) == 0x12345678, "MMU routes into physical bus");
    m.write(0x00234004, 4, 0x87654321);
    require(m.peek(0xa8004004, 4) == 0x87654321, "Translated write and physical peek");
    m.write(0xff000010, 4, 5);
    require(m.read(0xff000010, 4) == 1, "MMU control readback");
    fault([&] { m.read(0x00234000, 4); }, 0x00234000, 0x40, 0x400);
}
} // namespace
int main() {
    try {
        cache_instructions();
        standalone();
        protection_matrix();
        overlaps();
        fetch_breakpoint();
        integration();
        instruction_replacement();
        replacement_state();
        std::cout << "SH4A MMU translation, protection and bus routing passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
