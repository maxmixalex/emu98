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
        Machine compat(rom);
        for (auto bad : {0x10aau, 0x100aau}) {
            compat.write(0xa0000aaa, bad > 0xffff ? 4 : 2, bad);
            compat.write(0xa0000554, 2, 0x55);
            compat.write(0xa0000aaa, 2, 0xa0);
            compat.write(a, 2, 0x1234);
            check(compat.peek(a, 2) == 0xffff, "Invalid x16 unlock cannot program");
        }
        for (u32 other : {a + 0x10000, a}) {
            unlock(compat);
            compat.write(a, 2, 0x25);
            compat.write(a, 2, 1);
            compat.write(a, 2, 0x1234);
            compat.write(other + 2, 2, 0x5678);
            compat.write(a, 2, 0x29);
            check(compat.peek(a, 4) == (other == a ? 0x12345678u : 0xffffffffu) &&
                      compat.peek(a + 0x10002, 2) == 0xffff,
                  "Buffered writes must stay within the selected sector");
        }
        Machine cache(rom, false, profile);
        check(!compat.nor_profile() && cache.nor_profile() &&
                  !cache.nor_profile()->identification &&
                  cache.status_json().find("\"identification_source\":null") != std::string::npos,
              "Do not infer chip identity");
        cache.write(0xff00001c, 4, 0x90d);
        check(cache.read(0xff00001c, 4) == 0x105, "Cache invalidation commands self-clear");
        cache.write(0x0000000c, 4, 0x00800000);
        check(cache.read(0x8000000c, 4) == 0x00800000 && cache.read(0xa000000c, 4) == 0xffffffff &&
                  !cache.nor_status()->rejected,
              "Dirty NOR alias remains private to OC");
        fails([&] { cache.write(0xa000000c, 4, 0x00800000); });
        cache.write(0xff00001c, 4, 0xb);
        check(cache.read(0x0000000c, 4) == 0xffffffff,
              "OCI discards dirty data without programming NOR");
        fails([&] { cache.write(0x0000000c, 4, 0x00800000); });
        check(cache.nor_status()->rejected == 2 && std::ranges::equal(cache.flash_image(), rom),
              "Uncached and write-through stores obey NOR command checks");
        // Force eviction with four other physical tags in the same set.
        // The chip observes bus commands, not a direct store into the array.
        const auto evict = [](Machine& guest, u32 address) {
            for (u32 i = 1; i <= 4; ++i)
                (void)guest.read(address + i * 0x2000, 2);
        };
        Machine evicted(rom);
        for (auto* target : {&cache, &evicted}) {
            target->write(0xff00001c, 4, 0x0d);
            target->write(a - 0x20000000, 4, 0x12345678);
            evict(*target, a - 0x20000000);
            check(target->read(a - 0x20000000, 4) == 0xffffffff &&
                      std::ranges::equal(target->flash_image(), rom),
                  "Dirty NOR eviction without unlock completes without programming");
        }
        check(cache.nor_status()->rejected == 18, "Decode all sixteen x16 writeback cycles");
        evicted.write(a - 0x20000000, 4, 0x56781234);
        unlock(evicted);
        evicted.write(0xa0000aaa, 2, 0xa0);
        evict(evicted, a - 0x20000000);
        check(evicted.peek(a, 4) == 0x5678ffff, "An armed x16 program consumes only one beat");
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
        auto tagged = profile;
        tagged.identification->source = "fixture \"A\"\n";
        tagged.program_cycles = 97;
        Machine tagged_machine(rom, false, tagged);
        const auto info = tagged_machine.status_json();
        check(info.find(R"("identification_source":"fixture \"A\"\u000a")") != std::string::npos &&
                  info.find(R"("protected_sector_count":1)") != std::string::npos &&
                  info.find(R"("program_cycles":97)") != std::string::npos &&
                  tagged_machine.nor_profile()->identification->autoselect == id.autoselect,
              "NOR provenance and timing");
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
        // Explicit CFI buffer capacity, not an assumed feature of every NOR.
        profile.identification->cfi[0x2a - 0x10] = 8;
        const auto start_buffer = [](Machine& m, u32 where, u32 count_minus_one) {
            unlock(m);
            m.write(where, 2, 0x25);
            m.write(where, 2, count_minus_one);
        };
        Session buffered(std::make_unique<Machine>(rom, false, profile));
        auto& bm2 = buffered.machine();
        loop(bm2);
        constexpr u32 page = a + 0x100;
        unlock(bm2);
        bm2.write(page + 8, 2, 0x25);
        auto count_fork = buffered.fork();
        count_fork.machine().write(page, 2, 3);
        count_fork.machine().write(page, 2, 0x00f0); // Data, not reset.
        auto load_fork = count_fork.fork();
        auto& lm = load_fork.machine();
        lm.write(page + 4, 2, 0x1234);
        lm.write(page, 2, 0x0f0f);     // Duplicate consumes a slot, final value wins.
        lm.write(page + 2, 2, 0x0029); // Data, not confirmation.
        auto confirm_fork = load_fork.fork();
        auto& cm = confirm_fork.machine();
        cm.write(page + 8, 2, 0x29);
        check(cm.nor_status()->busy && cm.nor_status()->operation == "buffer-program" &&
                  cm.nor_status()->offset == ((page + 2) & 0x1fffffffu) &&
                  cm.peek(page, 4) == 0xffffffffu,
              "Buffered data is invisible until deadline");
        const auto poll1 = cm.read(page + 2, 2), poll2 = cm.read(page + 2, 2);
        check((poll1 ^ poll2) == 0x40 && (poll1 & 0x80), "Buffer polls last loaded word");
        auto busy_fork = confirm_fork.fork();
        busy_fork.run(191);
        check(busy_fork.machine().peek(page, 4) == 0xffffffffu, "No early buffer commit");
        busy_fork.run(1);
        check(busy_fork.machine().peek(page, 4) == 0x0f0f0029u &&
                  busy_fork.machine().peek(page + 4, 2) == 0x1234 &&
                  busy_fork.machine().nor_status()->programs == 3 &&
                  cm.peek(page, 4) == 0xffffffffu && bm2.peek(page, 4) == 0xffffffffu,
              "Buffered snapshot forks and repeated address programming");
        for (auto outcome : {CutOutcome::unchanged, CutOutcome::partial, CutOutcome::complete}) {
            auto copy = confirm_fork.fork();
            auto reset = copy.machine().cold_restart(outcome);
            check(!reset->nor_status()->busy, "Buffer power cut clears device state");
            check(reset->peek(page + 4, 2) ==
                      (outcome == CutOutcome::unchanged ? 0xffffu : 0x1234u),
                  "Buffer power cut outcome");
            check(reset->peek(page + 2, 2) == (outcome == CutOutcome::complete ? 0x0029u : 0xffffu),
                  "Unfinished buffer words are not committed");
        }
        Machine limits(rom, false, profile);
        fails([&] { start_buffer(limits, page, 128); });
        start_buffer(limits, page, 1);
        limits.write(page + 254, 2, 0);
        fails([&] { limits.write(page + 256, 2, 0); });
        check(limits.peek(page + 254, 2) == 0xffff, "Cross-page buffer rejected without write");
        start_buffer(limits, page, 0);
        fails([&] { limits.write(page + 0x10000, 2, 0); });
        start_buffer(limits, page, 0);
        limits.write(page, 2, 0x1234);
        fails([&] { limits.write(page + 0x10000, 2, 0x29); });
        fails([&] { start_buffer(limits, 0xa0000200, 0); });
        start_buffer(limits, page, 127);
        for (u32 i = 0; i < 128; ++i)
            limits.write(page + 2 * i, 2, i);
        limits.write(page, 2, 0x29);
        loop(limits);
        limits.run(128 * profile.program_cycles);
        check(limits.peek(page, 2) == 0 && limits.peek(page + 254, 2) == 127 &&
                  limits.peek(page + 256, 2) == 0xffff && limits.nor_status()->programs == 128,
              "Full 256-byte write buffer");
        start_buffer(limits, page, 0);
        limits.write(page, 2, 0xffff);
        fails([&] { limits.write(page, 2, 0x29); });
        check(limits.peek(page, 2) == 0, "Buffer rejects 0-to-1 before committing any word");
        fails([&] { start_buffer(noid, page, 0); });
        profile.identification->cfi[0] = 0;
        fails([&] { Machine invalid(rom, false, profile); });
        std::cout << "timed NOR tests passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
