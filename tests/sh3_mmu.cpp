#include "emu98/sh3_mmu.hpp"

#include <iostream>

using namespace emu98;
namespace {
void require(bool value, const char* message) {
    if (!value)
        throw Fault(message);
}

template <class F> void expect_fault(F operation, u32 va, u32 code, u32 vector) {
    try {
        operation();
    } catch (const MmuFault& e) {
        require(e.va == va && e.code == code && e.vector == vector, "SH3 fault metadata");
        return;
    }
    throw Fault("Expected SH3 MMU exception");
}

template <class F> void expect_rejection(F operation) {
    try {
        operation();
    } catch (const Fault&) {
        return;
    }
    throw Fault("Expected model rejection");
}

void install(Sh3Mmu& mmu, u32 va, u32 pa_flags, u32 asid, unsigned way, u32 control = 1) {
    mmu.write_register(Sh3Mmu::mmucr_address, control | (way << 4));
    mmu.write_register(Sh3Mmu::pteh_address, va | asid);
    mmu.write_register(Sh3Mmu::ptel_address, pa_flags);
    mmu.load_entry();
}

void registers_and_faults() {
    Sh3Mmu mmu;
    constexpr u32 va = 0x00234000, pa = 0x08004000, asid = 17;
    require(mmu.translate(va + 4, false, false) == va + 4, "Disabled MMU");
    require(mmu.translate(0xa8004000, false, true) == 0xa8004000, "P2 direct access");
    expect_fault([&] { mmu.translate(0xa8004000, false, false); }, 0xa8004000, 0xe0, 0x100);
    expect_fault([&] { mmu.translate(0xfffffffc, true, false); }, 0xfffffffc, 0x100, 0x100);
    mmu.write_register(Sh3Mmu::ttb_address, 0x12345678);
    require(mmu.read_register(Sh3Mmu::ttb_address) == 0x12345678, "TTB readback");
    mmu.write_register(Sh3Mmu::pteh_address, 0xffffffff);
    require(mmu.read_register(Sh3Mmu::pteh_address) == 0xfffffcff, "PTEH reserved bits");
    mmu.write_register(Sh3Mmu::ptel_address, 0xffffffff);
    require(mmu.read_register(Sh3Mmu::ptel_address) == 0x1ffffd7e, "PTEL reserved bits");
    mmu.write_register(Sh3Mmu::mmucr_address, 0xffffffff);
    require(mmu.read_register(Sh3Mmu::mmucr_address) == 0x133, "Control reserved and flush bits");
    mmu.write_register(Sh3Mmu::pteh_address, asid);
    mmu.write_register(Sh3Mmu::mmucr_address, 1);
    expect_fault([&] { mmu.translate(va + 8, false, false); }, va + 8, 0x40, 0x400);
    require(mmu.read_register(Sh3Mmu::tea_address) == va + 8 &&
                mmu.read_register(Sh3Mmu::pteh_address) == (va | asid),
            "Miss updates TEA and preserves ASID");
    install(mmu, va, pa | 0x174, asid, 2);
    require(mmu.translate(va + 0xfff, false, false) == 0xa8004fff, "4 KiB read");
    require(mmu.translate(va + 4, true, false) == 0xa8004004, "4 KiB write");
    mmu.write_register(Sh3Mmu::mmucr_address, 5);
    require(mmu.read_register(Sh3Mmu::mmucr_address) == 1, "Self-clearing flush");
    expect_fault([&] { mmu.translate(va, false, true); }, va, 0x40, 0x100);
    require((mmu.read_register(Sh3Mmu::mmucr_address) & 0x30) == 0x20,
            "Invalid tag records matching way");
    expect_rejection([&] { mmu.read_register(0xff000010); });
    expect_rejection([&] { mmu.write_entry(32, 0, 0, 0); });
}

void permissions() {
    constexpr u32 va = 0x00408000, pa = 0x08008000, asid = 5;
    for (u32 protection = 0; protection < 4; ++protection) {
        for (bool privileged : {false, true}) {
            for (bool write : {false, true}) {
                Sh3Mmu mmu;
                install(mmu, va, pa | 0x114 | (protection << 5), asid, 3);
                if ((privileged || protection >= 2) && (!write || (protection & 1))) {
                    require(mmu.translate(va, write, privileged) == 0xa8008000,
                            "Protection matrix permits access");
                } else {
                    expect_fault([&] { mmu.translate(va, write, privileged); }, va,
                                 write ? 0xc0 : 0xa0, 0x100);
                    require((mmu.read_register(Sh3Mmu::mmucr_address) & 0x30) == 0x30,
                            "Protection records faulting way");
                }
            }
        }
    }
    Sh3Mmu mmu;
    install(mmu, va, pa | 0x170, asid, 0);
    expect_fault([&] { mmu.translate(va, true, false); }, va, 0x80, 0x100);
    require(mmu.translate(va, false, false) == 0xa8008000, "Clean page remains readable");
    mmu.write_register(Sh3Mmu::pteh_address, asid + 1);
    expect_fault([&] { mmu.translate(va, false, false); }, va, 0x40, 0x400);
    mmu.write_register(Sh3Mmu::mmucr_address, 0x101);
    require(mmu.translate(va, false, true) == 0xa8008000, "Supervisor SV bypass");
    expect_fault([&] { mmu.translate(va, false, false); }, va, 0x40, 0x400);
    install(mmu, va, pa | 0x172, asid, 0);
    mmu.write_register(Sh3Mmu::pteh_address, asid + 1);
    require(mmu.translate(va, false, false) == 0xa8008000, "Shared page with IX disabled");
}

void indexing_and_replacement() {
    Sh3Mmu mmu;
    constexpr u32 va = 0x00408400, pa = 0x08008400, asid = 5;
    constexpr unsigned index = 8 ^ asid;
    install(mmu, va, pa | 0x164, asid, 1, 3);
    require(mmu.entry(index, 1).initialized && !mmu.entry(8, 1).initialized, "IX XOR index");
    require(mmu.translate(va + 0x3ff, false, false) == 0xa80087ff, "1 KiB page boundary");
    expect_fault([&] { mmu.translate(va + 0x400, true, false); }, va + 0x400, 0x60, 0x400);
    mmu.write_register(Sh3Mmu::pteh_address, asid + 1);
    expect_fault([&] { mmu.translate(va, false, false); }, va, 0x40, 0x400);
    // Four unrelated 4 KiB pages collide in the same set. A fifth miss must
    // advance RC when no invalid way remains; replacing one way leaves others intact.
    Sh3Mmu collision;
    constexpr u32 base = 0x00208000;
    for (unsigned way = 0; way < 4; ++way)
        install(collision, base + way * 0x20000, 0x08000000 | (way << 12) | 0x174, asid, way);
    expect_fault([&] { collision.translate(base + 0x80000, false, true); }, base + 0x80000, 0x40,
                 0x400);
    require((collision.read_register(Sh3Mmu::mmucr_address) & 0x30) == 0, "RC wraps on full set");
    collision.write_register(Sh3Mmu::ptel_address, 0x08009174);
    collision.load_entry();
    require(collision.translate(base + 0x80000, false, false) == 0xa8009000, "Miss refill");
    require(collision.translate(base + 0x20000, false, false) == 0xa8001000, "Other way retained");
    expect_fault([&] { collision.translate(base, false, false); }, base, 0x40, 0x400);
    install(collision, base + 0x20000, 0x0800a174, asid, 0);
    expect_rejection([&] { collision.translate(base + 0x20000, false, false); });
}
} // namespace

int main() {
    try {
        registers_and_faults();
        permissions();
        indexing_and_replacement();
        std::cout << "SH3 reference MMU: register, TLB, access and refill tests passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    } catch (const MmuFault& e) {
        std::cerr << "Unexpected MMU exception: " << std::hex << e.va << ' ' << e.code << '\n';
        return 1;
    }
}
