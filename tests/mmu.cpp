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
        integration();
        std::cout << "SH4A MMU translation, protection and bus routing passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
