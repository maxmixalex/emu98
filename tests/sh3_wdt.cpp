#include "emu98/sh3_board.hpp"

#include <array>
#include <iostream>
#include <limits>

using namespace emu98;
namespace {
void require(bool value, const char* message) {
    if (!value)
        throw Fault(message);
}
template <class F> void fails(F action) {
    try {
        action();
    } catch (const Fault&) {
        return;
    }
    throw Fault("Expected WDT/standby fault");
}
void timer() {
    Sh3Wdt wdt;
    require(wdt.read(Sh3Wdt::wtcsr, 1) == 0 && wdt.read(Sh3Wdt::wtcnt, 1) == 0,
            "WDT reset values");
    wdt.write(Sh3Wdt::wtcnt, 2, 0x00ff);
    wdt.write(Sh3Wdt::wtcsr, 2, 0x0080);
    require(wdt.read(Sh3Wdt::wtcnt, 1) == 0 && wdt.read(Sh3Wdt::wtcsr, 1) == 0,
            "Incorrect keys have no effect");
    fails([&] { wdt.write(Sh3Wdt::wtcsr, 1, 0x80); });
    fails([&] { wdt.read(Sh3Wdt::wtcnt, 2); });
    constexpr std::array<unsigned, 8> divisors{1, 4, 16, 32, 64, 256, 1024, 4096};
    for (unsigned i = 0; i < divisors.size(); ++i) {
        wdt = Sh3Wdt{};
        wdt.write(Sh3Wdt::wtcnt, 2, 0x5aff);
        wdt.write(Sh3Wdt::wtcsr, 2, 0xa580 | i);
        wdt.advance(divisors[i] - 1);
        require(wdt.read(Sh3Wdt::wtcnt, 1) == 255 && !wdt.pending(), "No early overflow");
        wdt.advance(1);
        require(wdt.read(Sh3Wdt::wtcnt, 1) == 0 && wdt.pending(), "All eight clock divisions");
        wdt.write(Sh3Wdt::wtcsr, 2, 0xa580 | i);
        require(!wdt.pending(), "ACK clears IOVF");
        wdt.write(Sh3Wdt::wtcsr, 2, 0xa588 | i);
        require(!wdt.pending(), "Software cannot set IOVF");
    }
    wdt = Sh3Wdt{};
    wdt.write(Sh3Wdt::wtcsr, 2, 0xa580);
    wdt.advance(std::numeric_limits<u64>::max());
    require(wdt.read(Sh3Wdt::wtcnt, 1) == 255 && wdt.pending(), "Maximum interval");
    wdt.write(Sh3Wdt::wtcsr, 2, 0xa500);
    wdt.advance(1024);
    require(wdt.read(Sh3Wdt::wtcnt, 1) == 255, "Disabled timer preserves count");
    for (const bool manual : {false, true}) {
        wdt = Sh3Wdt{};
        wdt.write(Sh3Wdt::wtcnt, 2, 0x5aff);
        wdt.write(Sh3Wdt::wtcsr, 2, manual ? 0xa5e0u : 0xa5c0u);
        wdt.advance(1);
        require(wdt.reset_request() == (manual ? Sh3Wdt::Reset::manual : Sh3Wdt::Reset::power_on) &&
                    (wdt.read(Sh3Wdt::wtcsr, 1) & 0x10) && !wdt.pending(),
                "Watchdog reset class and overflow latch");
    }
}
void integrated() {
    std::vector<u8> rom(Sh3BoardMemory::flash_bytes, 0xff);
    rom[0] = 0;
    rom[1] = 0x1b; // SLEEP
    Sh3Board board(rom, std::nullopt, 256);
    auto& system = board.system();
    auto& cpu = system.cpu();
    cpu.state().sr = MD;
    cpu.state().vbr = 0xa0000000;
    cpu.write(Sh3Wdt::iprb, 2, 0x5000);
    cpu.write(Sh3Wdt::wtcnt, 2, 0x5afe);
    cpu.write(Sh3Wdt::wtcsr, 2, 0xa580);
    board.step(1);
    require(cpu.state().sleeping, "Guest sleep before interval overflow");
    board.step(1);
    require(!cpu.state().sleeping && cpu.state().pc == 0xa0000600 &&
                cpu.read(Sh3Tmu::intevt2, 4) == Sh3Wdt::interval_event &&
                cpu.read(0xffffffd8, 4) == Sh3Wdt::interval_event,
            "WDT interval interrupts wake CPU through IPRB");
    cpu.write(Sh3Wdt::wtcsr, 2, 0xa500);
    cpu.state().sr = MD;
    cpu.write(Sh3Tmu::tcnt(0), 4, 7);
    cpu.write(Sh3Tmu::tstr, 1, 1);
    cpu.write(system.stbcr, 1, 6);
    require(cpu.read(Sh3Tmu::tstr, 1) == 0, "Module standby stops TMU channels");
    fails([&] { cpu.read(Sh3Rtc::rseccnt, 1); });
    system.advance(256);
    require(cpu.read(Sh3Tmu::tcnt(0), 4) == 7, "Stopped TMU preserves counter");
    cpu.write(system.stbcr, 1, 0);
    require(cpu.read(Sh3Rtc::rseccnt, 1) == 1, "RTC calendar advances during module standby");
    cpu.write(Sh3Wdt::wtcnt, 2, 0x5aff);
    cpu.write(Sh3Wdt::wtcsr, 2, 0xa5c0);
    fails([&] { system.advance(1); });
    require(system.wdt().reset_request() == Sh3Wdt::Reset::power_on,
            "Unsupported full reset is reported, not fabricated");
    system.reset();
    require(system.wdt().reset_request() == Sh3Wdt::Reset::none && system.standby_control() == 0,
            "Explicit reference reset clears WDT request and standby control");
    cpu.write(system.stbcr, 1, 0x80);
    fails([&] { board.step(1); });
    require(cpu.state().sleeping, "Deep standby stops at explicit diagnostic boundary");
}
void arbitration() {
    std::vector<u8> rom(Sh3BoardMemory::flash_bytes, 0xff);
    for (const unsigned level : {0u, 5u, 6u}) {
        Sh3Board board(rom);
        auto& system = board.system();
        auto& cpu = system.cpu();
        cpu.state().sr = MD;
        cpu.write(Sh3Tmu::ipra, 2, 0x5000);
        cpu.write(Sh3Tmu::tcnt(0), 4, 0);
        cpu.write(Sh3Tmu::tcr(0), 2, 0x20);
        cpu.write(Sh3Tmu::tstr, 1, 1);
        cpu.write(Sh3Wdt::iprb, 2, level << 12);
        cpu.write(Sh3Wdt::wtcnt, 2, 0x5afc);
        cpu.write(Sh3Wdt::wtcsr, 2, 0xa580);
        require(system.advance(4), "At least the TMU interrupt is enabled");
        require(cpu.read(Sh3Tmu::intevt2, 4) == (level > 5 ? 0x560u : 0x400u),
                "WDT priority and TMU-before-WDT tie break");
        require(!system.advance(0), "BL masks pending interrupt");
        if (level > 5)
            cpu.write(Sh3Wdt::wtcsr, 2, 0xa500);
        else
            cpu.write(Sh3Tmu::tcr(0), 2, 0x20);
        cpu.state().sr = MD;
        require(system.advance(0) == (level != 0), "Unselected enabled source remains pending");
    }
}
} // namespace

int main() {
    try {
        timer();
        integrated();
        arbitration();
        std::cout << "SH3 reference watchdog, interval interrupt and standby tests passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
