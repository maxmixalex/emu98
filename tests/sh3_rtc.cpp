#include "emu98/sh3_board.hpp"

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
    throw Fault("Expected RTC fault");
}
void set_calendar(Sh3Rtc& rtc, const std::array<u8, 7>& fields) {
    rtc.write(Sh3Rtc::rcr2, 1, 8);
    for (unsigned i = 0; i < fields.size(); ++i)
        rtc.write(Sh3Rtc::rseccnt + 2 * i, 1, fields[i]);
    rtc.write(Sh3Rtc::rcr2, 1, 11);
}
void calendar_and_controls() {
    Sh3Rtc rtc;
    require(rtc.read(Sh3Rtc::rcr2, 1) == 9 && rtc.read(Sh3Rtc::rdaycnt, 1) == 1,
            "Deterministic initial calendar");
    fails([&] { rtc.write(Sh3Rtc::rseccnt, 1, 1); });
    fails([&] { rtc.read(Sh3Rtc::rcr1, 2); });
    fails([&] { rtc.read(Sh3Rtc::rcr1 + 1, 1); });
    set_calendar(rtc, {0x59, 0x59, 0x23, 3, 0x28, 2, 0x24});
    rtc.advance_ticks(255);
    require(rtc.read(Sh3Rtc::r64cnt, 1) == 127 && rtc.read(Sh3Rtc::rseccnt, 1) == 0x59,
            "Fractional RTC second");
    rtc.advance_ticks(1);
    require(rtc.read(Sh3Rtc::rseccnt, 1) == 0 && rtc.read(Sh3Rtc::rdaycnt, 1) == 0x29 &&
                rtc.read(Sh3Rtc::rwkcnt, 1) == 4,
            "Leap day and weekday rollover");
    rtc.advance_ticks(86400u * 256u);
    require(rtc.read(Sh3Rtc::rdaycnt, 1) == 1 && rtc.read(Sh3Rtc::rmoncnt, 1) == 3,
            "Leap February ends on 29th");
    set_calendar(rtc, {0x59, 0x59, 0x23, 5, 0x28, 2, 0x25});
    rtc.advance_ticks(256);
    require(rtc.read(Sh3Rtc::rdaycnt, 1) == 1 && rtc.read(Sh3Rtc::rmoncnt, 1) == 3,
            "Non-leap February");
    set_calendar(rtc, {0x59, 0x59, 0x23, 6, 0x31, 0x12, 0x99});
    rtc.advance_ticks(256);
    require(rtc.read(Sh3Rtc::ryrcnt, 1) == 0 && rtc.read(Sh3Rtc::rmoncnt, 1) == 1 &&
                rtc.read(Sh3Rtc::rdaycnt, 1) == 1 && rtc.read(Sh3Rtc::rwkcnt, 1) == 0,
            "Two-digit year and weekday wrap");
    rtc.write(Sh3Rtc::rcr2, 1, 8);
    rtc.advance_ticks(10);
    require(rtc.read(Sh3Rtc::r64cnt, 1) == 5 && rtc.read(Sh3Rtc::rseccnt, 1) == 0,
            "START stops calendar, not divider");
    rtc.write(Sh3Rtc::rcr2, 1, 0);
    rtc.advance_ticks(200);
    require(rtc.read(Sh3Rtc::r64cnt, 1) == 5, "RTCEN stops oscillator");
    rtc.write(Sh3Rtc::rcr2, 1, 10);
    require(rtc.read(Sh3Rtc::r64cnt, 1) == 0 && rtc.read(Sh3Rtc::rcr2, 1) == 8,
            "RESET clears divider and self-clears");
    rtc.write(Sh3Rtc::rseccnt, 1, 0x30);
    rtc.write(Sh3Rtc::rcr2, 1, 12);
    require(rtc.read(Sh3Rtc::rseccnt, 1) == 0 && rtc.read(Sh3Rtc::rmincnt, 1) == 1,
            "ADJ rounds up at 30 seconds");
    rtc.write(Sh3Rtc::rseccnt, 1, 0x29);
    rtc.write(Sh3Rtc::rcr2, 1, 12);
    require(rtc.read(Sh3Rtc::rseccnt, 1) == 0 && rtc.read(Sh3Rtc::rmincnt, 1) == 1,
            "ADJ rounds down at 29 seconds");
    fails([&] { rtc.write(Sh3Rtc::rseccnt, 1, 0x6a); });
    rtc.write(Sh3Rtc::rmoncnt, 1, 2);
    rtc.write(Sh3Rtc::rdaycnt, 1, 0x31);
    fails([&] { rtc.write(Sh3Rtc::rcr2, 1, 9); });
    require(rtc.read(Sh3Rtc::rcr2, 1) == 8, "Invalid date cannot start");
    fails([&] { rtc.advance_ticks(std::numeric_limits<u64>::max()); });
}
void interrupts_and_clock() {
    Sh3Rtc rtc;
    constexpr std::array<unsigned, 7> periods{1, 4, 16, 64, 128, 256, 512};
    for (unsigned i = 0; i < periods.size(); ++i) {
        rtc.write(Sh3Rtc::rcr2, 1, ((i + 1) << 4) | 11);
        rtc.advance_ticks(periods[i] - 1);
        require(!rtc.pending(), "No premature periodic interrupt");
        rtc.advance_ticks(1);
        require(rtc.pending() == 0x4a0, "All seven periodic rates");
    }
    set_calendar(rtc, {0, 0, 0, 1, 1, 1, 0});
    rtc.write(Sh3Rtc::rcr1, 1, 0x18);
    rtc.write(Sh3Rtc::rsecar, 1, 0x81);
    rtc.write(Sh3Rtc::rsecar + 2, 1, 0x80);
    rtc.write(Sh3Rtc::rcr2, 1, 0x69);
    rtc.advance_ticks(256);
    require(rtc.pending() == 0x480, "Alarm precedes periodic and carry");
    rtc.write(Sh3Rtc::rcr1, 1, 0x98);
    require(rtc.pending() == 0x4a0, "AF clears on zero");
    rtc.write(Sh3Rtc::rcr2, 1, 0x69);
    require(rtc.pending() == 0x4c0, "Carry follows periodic");
    rtc.write(Sh3Rtc::rcr1, 1, 0x19);
    require(!rtc.pending(), "AF cannot be software-set, CF cleared");
    rtc.advance_ticks(256);
    rtc.power_on_reset();
    require(rtc.read(Sh3Rtc::rseccnt, 1) == 2 && rtc.read(Sh3Rtc::rcr2, 1) == 9 &&
                rtc.read(Sh3Rtc::rsecar, 1) == 1 && !rtc.pending(),
            "Reset preserves battery calendar and clears interrupt enables");
    Sh3Rtc clock(1001), partition(1001);
    clock.advance(1001 * 3);
    for (unsigned i = 0; i < 1001; ++i)
        partition.advance(3);
    require(clock.read(Sh3Rtc::rseccnt, 1) == 3 && partition.read(Sh3Rtc::rseccnt, 1) == 3 &&
                clock.read(Sh3Rtc::r64cnt, 1) == partition.read(Sh3Rtc::r64cnt, 1),
            "Rational clock conversion is partition invariant");
    fails([] { Sh3Rtc invalid(255); });
}
void guest_wakeup() {
    // Synthetic guest sleep and RTE with MMIO setup through the CPU port.
    // No host-injected interrupt. This fixture is not an original ROM boot.
    std::vector<u8> rom(Sh3BoardMemory::flash_bytes, 0xff);
    rom[0] = 0x00;
    rom[1] = 0x1b; // SLEEP
    rom[2] = 0x00;
    rom[3] = 0x09; // NOP
    rom[0x600] = 0x00;
    rom[0x601] = 0x2b; // RTE
    rom[0x602] = 0x00;
    rom[0x603] = 0x09; // NOP
    Sh3Board board(rom, std::nullopt, 256);
    auto& cpu = board.system().cpu();
    cpu.state().sr = MD;
    cpu.state().vbr = 0xa0000000;
    cpu.write(Sh3Tmu::ipra, 2, 5);
    cpu.write(Sh3Rtc::rcr2, 1, 0x2b);
    board.step(1);
    require(cpu.state().sleeping, "Guest sleeps before RTC event");
    board.step(3);
    require(!cpu.state().sleeping && cpu.state().interrupts == 1 &&
                cpu.state().pc == 0xa0000600 &&
                cpu.read(0xffffffd8, 4) == 0x4a0 && cpu.read(Sh3Tmu::intevt2, 4) == 0x4a0,
            "RTC wakes CPU with both event latches");
    cpu.write(Sh3Rtc::rcr2, 1, 9);
    board.step(1);
    require(cpu.state().pc == 0xa0000002 && cpu.state().sr == MD, "RTE from RTC ISR");
}
void arbitration() {
    std::vector<u8> rom(Sh3BoardMemory::flash_bytes, 0xff);
    for (const bool higher_rtc : {false, true}) {
        Sh3Board board(rom, std::nullopt, 256);
        auto& system = board.system();
        auto& cpu = system.cpu();
        cpu.state().sr = MD;
        cpu.write(Sh3Tmu::ipra, 2, higher_rtc ? 0x5006u : 0x5005u);
        cpu.write(Sh3Tmu::tcnt(0), 4, 0);
        cpu.write(Sh3Tmu::tcr(0), 2, 0x20);
        cpu.write(Sh3Tmu::tstr, 1, 1);
        cpu.write(Sh3Rtc::rcr2, 1, 0x2b);
        require(system.advance(4) &&
                    cpu.read(Sh3Tmu::intevt2, 4) == (higher_rtc ? 0x4a0u : 0x400u),
                "Shared IPRA priority and TMU-before-RTC tie break");
        require(!system.advance(0), "BL masks pending interrupt");
        if (higher_rtc)
            cpu.write(Sh3Rtc::rcr2, 1, 9);
        else
            cpu.write(Sh3Tmu::tcr(0), 2, 0x20);
        cpu.state().sr = MD;
        require(system.advance(0) &&
                    cpu.read(Sh3Tmu::intevt2, 4) == (higher_rtc ? 0x400u : 0x4a0u),
                "Unselected interrupt remains pending");
    }
}
} // namespace

int main() {
    try {
        calendar_and_controls();
        interrupts_and_clock();
        guest_wakeup();
        arbitration();
        std::cout << "SH3 RTC calendar, controls, interrupts and clock-domain tests passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
