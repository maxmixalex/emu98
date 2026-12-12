#include "emu98/machine.hpp"
#include "emu98/session.hpp"
#include <algorithm>
#include <iostream>
#include <limits>
using namespace emu98;
void check(bool v, const char* message) {
    if (!v)
        throw Fault(message);
}
template <class F> void fails(F f) {
    try {
        f();
    } catch (const Fault&) {
        return;
    }
    throw Fault("expected fault");
}
std::vector<u8> fixture() {
    std::vector<u8> rom(0x400000, 0xff);
    std::copy_n("CASIOWIN", 8, rom.begin() + 0x10000);
    return rom;
}
void loop(Machine& m) {
    m.cpu.pc = 0x88001000;
    m.cpu.sr = MD | IMASK;
    m.write(0x88001000, 2, 0xaffe);
    m.write(0x88001002, 2, 0x0009);
}
void unlock(Machine& m) {
    m.write(0xa0000aaa, 2, 0xaa);
    m.write(0xa0000554, 2, 0x55);
}
void program(Machine& m, u32 addr, u16 data) {
    unlock(m);
    m.write(0xa0000aaa, 2, 0xa0);
    m.write(addr, 2, data);
}
void erase(Machine& m, u32 addr) {
    unlock(m);
    m.write(0xa0000aaa, 2, 0x80);
    unlock(m);
    m.write(addr, 2, 0x30);
}
int main() {
    try {
        auto rom = fixture();
        constexpr u32 a = 0xa0270000;
        NorProfile profile;
        Machine cache(rom, false, profile);
        cache.write(0xff00001c, 4, 0x90d);
        check(cache.read(0xff00001c, 4) == 0x105, "Cache invalidation commands self-clear");
        const auto rejected_store = [&](u32 address, bool expected_context) {
            try {
                cache.write(address, 4, 0x00800000);
            } catch (const Fault& fault) {
                check((std::string_view(fault.what()).find("operand cache not modeled") !=
                       std::string_view::npos) == expected_context,
                      "NOR rejection reports cache limitation only on copy-back aliases");
                return;
            }
            throw Fault("Expected rejected flash store");
        };
        rejected_store(0x0000000c, true);
        rejected_store(0x8000000c, true);
        rejected_store(0xa000000c, false);
        cache.write(0xff00001c, 4, 3);
        rejected_store(0x0000000c, false);
        check(cache.nor_status()->rejected == 4 && std::ranges::equal(cache.flash_image(), rom),
              "Cache diagnostics preserve strict NOR rejection and original flash");
        Machine m(rom, false, profile);
        loop(m);
        program(m, a, 0x00f0);
        check(m.nor_status()->busy && m.peek(a, 2) == 0xffff, "program pending");
        auto x = m.read(a, 2), y = m.read(a, 2);
        check((x ^ y) == 0x40 && !(x & 0x80), "program toggle, inverted DQ7");
        m.run(63);
        check(m.nor_status()->remaining == 1 && m.peek(a, 2) == 0xffff, "not committed early");
        m.run(1);
        check(m.read(a, 2) == 0xf0 && m.nor_status()->programs == 1, "commit exact deadline");
        fails([&] { program(m, a, 0xffff); });
        check(m.nor_status()->rejected == 1 && m.peek(a, 2) == 0xf0, "reject 0->1");
        erase(m, a);
        x = m.read(a, 2);
        y = m.read(a, 2);
        check((x ^ y) == 0x44 && (x & 8) && (y & 8), "erase toggle");
        fails([&] { m.write(a, 2, 0xf0); });
        fails([&] { m.cold_restart(); });
        m.run(4096);
        check(m.peek(a, 2) == 0xffff && m.nor_status()->erases == 1, "erase deadline");
        check(rom[0x270000] == 255, "owned image unchanged");
        for (auto outcome : {CutOutcome::unchanged, CutOutcome::partial, CutOutcome::complete}) {
            Machine p(rom, false, profile);
            loop(p);
            program(p, a, 0);
            auto fresh = p.cold_restart(outcome);
            u32 wanted = outcome == CutOutcome::unchanged ? 0xffff
                         : outcome == CutOutcome::partial ? 0xaaaa
                                                          : 0;
            check(fresh->peek(a, 2) == wanted && fresh->cpu.cycles == 0 &&
                      fresh->cpu.pc == gii_sh4a.reset_pc && !fresh->nor_status()->busy,
                  "program power cut and fresh CPU");
        }
        // Unlock bypass allows repeated x16 writes without a new AA/55 pair.
        Session bypass(std::make_unique<Machine>(rom, false, profile));
        auto& bm = bypass.machine();
        loop(bm);
        unlock(bm);
        bm.write(0xa0000aaa, 2, 0x20);
        bm.write(a, 2, 0xa0);
        bm.write(a, 2, 0x00f0);
        auto fork = bypass.fork();
        fork.run(64);
        check(fork.machine().peek(a, 2) == 0xf0 && bm.peek(a, 2) == 0xffff,
              "Busy unlock bypass snapshot isolates data");
        fork.machine().write(a + 2, 2, 0xa0);
        fork.machine().write(a + 2, 2, 0x1234);
        fork.run(64);
        fork.machine().write(a, 2, 0x90);
        fork.machine().write(a, 2, 0);
        check(fork.machine().peek(a + 2, 2) == 0x1234, "Repeated bypass programming");
        program(fork.machine(), a + 4, 0x55aa);
        fork.run(64);
        check(fork.machine().peek(a + 4, 2) == 0x55aa, "Normal program after bypass exit");
        // An erased OS signature must not prevent an in-memory power-cut restart.
        auto damaged = fixture();
        std::fill_n(damaged.begin() + 0x10000, 0x10000, u8{0});
        std::copy_n("CASIOWIN", 8, damaged.begin() + 0x10000);
        Machine d(damaged, false, profile);
        loop(d);
        erase(d, 0xa0010000);
        auto fresh = d.cold_restart(CutOutcome::partial);
        check(fresh->peek(0xa0010000, 4) == 0xffffffff && fresh->peek(0xa0018000, 4) == 0,
              "partial erase");
        // Fetch must observe busy status, even through the interpreter's fast path.
        auto code = rom;
        code[0x270000] = 0;
        code[0x270001] = 9;
        Machine f(code, false, profile);
        program(f, a, 0);
        f.cpu.pc = a;
        f.cpu.sr = MD | IMASK;
        f.step();
        check(f.cpu.illegal == 1, "busy fetch did not use array fast path");
        // Query mode is opt-in, no fabricated defaults.
        Machine noid(rom, false, profile);
        fails([&] { noid.write(0xa00000aa, 2, 0x98); });
        NorIdentification id;
        id.source = "synthetic uniform x16 fixture";
        id.cfi.resize(33);
        auto set = [&](unsigned w, u8 v) { id.cfi[w - 0x10] = v; };
        set(0x10, 'Q');
        set(0x11, 'R');
        set(0x12, 'Y');
        set(0x13, 2);
        set(0x27, 22);
        set(0x28, 1);
        set(0x2c, 1);
        set(0x2d, 63);
        set(0x30, 1);
        id.autoselect = {{0, u16{1}}, {1, u16{0x1234}}, {2, u16{1}}};
        id.protected_sectors = {0};
        profile.identification = id;
        Machine q(rom, false, profile);
        q.write(0xa00000aa, 2, 0x98);
        check(q.read(0xa0000020, 2) == 'Q' && q.read(0xa0000022, 4) == 0x00520059,
              "CFI lane packing");
        fails([&] { q.read(0xa0000062, 2); });
        q.write(0xa0000000, 2, 0xf0);
        unlock(q);
        q.write(0xa0000aaa, 2, 0x90);
        check(q.read(0xa0000000, 4) == 0x00011234, "autoselect");
        q.write(0xa0000000, 2, 0xf0);
        fails([&] { program(q, 0xa0000200, 0); });
        fails([&] { erase(q, 0xa0000200); });
        profile.identification->cfi[0] = 0;
        fails([&] { Machine invalid(rom, false, profile); });
        std::cout << "timed NOR tests passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
