#include "emu98/machine.hpp"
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
    m.write(0xf7000100, 4, 0x08004174);
    m.write(0xf6000100, 4, va | 0x300);
    m.cpu.pc = va;
    m.step();
    require(m.cpu.pc == 0xa0000000 && m.cpu.vbr == 0 && m.cpu.last_exception == 0x140 &&
                m.read(0xff00000c, 4) == va && m.read(0xff000024, 4) == 0x140 &&
                !m.read(0xff000010, 4),
            "Multiple hit enters reset instead of VBR");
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
        standalone();
        protection_matrix();
        overlaps();
        fetch_breakpoint();
        integration();
        std::cout << "SH4A MMU translation, protection and bus routing passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
