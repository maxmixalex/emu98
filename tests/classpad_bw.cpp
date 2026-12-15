#include "emu98/classpad_bw.hpp"

#include <iostream>
#include <set>

using namespace emu98;
using namespace emu98::classpad_bw;
namespace {
void require(bool ok, const char* message) {
    if (!ok)
        throw Fault(message);
}
template <class F> void rejects(F operation, const char* message) {
    try {
        operation();
    } catch (const Fault&) {
        return;
    }
    throw Fault(message);
}
void frame_test() {
    Frame frame;
    frame.set_pixel(0, 0, true);
    frame.set_pixel(159, 239, true);
    frame.set_pixel(8, 0, true);
    require(frame.bytes.front() == 0x80 && frame.bytes[1] == 0x80 && frame.bytes.back() == 1 &&
                !frame.pixel(1, 0),
            "canonical framebuffer order");
    frame.set_pixel(0, 0, false);
    require(!frame.pixel(0, 0), "clear pixel");
    rejects([&] { frame.set_pixel(160, 0, true); }, "out of range pixel accepted");
    std::vector<u8> rows(24 * lcd_height);
    rows[0] = 1;
    rows[239 * 24 + 19] = 128;
    auto decoded = Frame::from_rows(rows, 24, true);
    require(decoded.pixel(0, 0) && decoded.pixel(159, 239) && !decoded.pixel(1, 0),
            "padded, reversed guest rows");
    auto inverted = Frame::from_rows(rows, 24, true, true);
    require(!inverted.pixel(0, 0) && inverted.pixel(1, 0), "inverted guest rows");
    rejects([&] { (void)Frame::from_rows(rows, 19); }, "short stride accepted");
    rejects([&] { (void)Frame::from_rows(std::span<const u8>(rows).first(30), 24); },
            "truncated framebuffer accepted");
}
void pen_test() {
    Digitizer pen, other;
    // Synthetic host geometry including an extra icon strip below the LCD.
    constexpr PanelRect panel{10, 20, 320, 540};
    require(!pen.press(panel, 9, 20) && !pen.move(panel, 100, 100), "outside/hover press");
    require(pen.press(panel, 10, 20) && pen.state().down && pen.state().x == 0 &&
                pen.state().y == 0,
            "top left contact");
    require(pen.sample(false, 10) == 0 && pen.sample(false, 10, true) == 1023, "ADC endpoints");
    require(!pen.press(panel, 20, 30) && !pen.move(panel, 10, 20), "duplicate contact");
    require(pen.move(panel, 329, 559) && pen.state().x == 65535 && pen.state().y == 65535,
            "icon strip and far corner");
    require(pen.sample(true, 12) == 4095 && !other.state().down, "ADC and instance isolation");
    require(pen.release(panel, 10000, -10000) && !pen.state().down && pen.state().x == 65535 &&
                pen.state().y == 0 && !pen.sample(true, 10),
            "release outside panel");
    require(pen.state().generation == 3 && !pen.release(panel, 10, 20), "ordered events");
    require(pen.contact(32768, 32768, true) && pen.sample(false, 10) == 512,
            "normalized headless input");
    require(pen.release({0, 0, 0, 0}, 0, 0) && !pen.state().down && pen.state().x == 32768,
            "lost capture");
    rejects([&] { (void)pen.sample(false, 17); }, "invalid ADC width");
    rejects([&] { (void)pen.press({0, 0, 1, 1}, 0, 0); }, "invalid panel");
}
void probe_test() {
    // MOV #0x7f,R0; MOV.L literal,R1; MOV.B R0,@R1; SLEEP.
    // MOV.L at 2 uses aligned (PC+4) + 4 = 8.
    constexpr std::array<u8, 12> code{0xe0, 0x7f, 0xd1, 0x01, 0x21, 0x00,
                                      0x00, 0x1b, 0xa8, 0x00, 0x00, 0x00};
    constexpr Map map{0, 0xa0000000, 0x08000000, 8192, 0xa8002000, false, {}};
    std::set<std::string_view> ids;
    for (const auto& info : models()) {
        ids.insert(info.id);
        require(model_info(info.id).model == info.model, "model lookup");
        Probe probe(info.model, code, map);
        require(probe.cpu().r[15] == 0xa8002000, "explicit stack");
        require(probe.run(2).stop == Stop::budget, "budget");
        const auto end = probe.run(10);
        require(end.stop == Stop::sleep && end.executed == 2 && probe.cpu().cycles == 4,
                "shared CPU native instruction execution");
        require(probe.capture(0x88000000).bytes.front() == 0x7f, "guest write and RAM alias");
        require(probe.run(2).executed == 0, "sleep is not execution");
        Probe isolated(info.model, code, map);
        require(isolated.capture(0x08000000).bytes.front() == 0, "independent RAM");
    }
    require(ids.size() == 4, "four distinct ClassPad identities");
    rejects([&] { (void)model_info("classpad-400"); }, "unrelated model admitted");
    rejects([&] { Probe bad(Model::cp300, code, {0, 0xa0000000, 0, 8192, {}, false, {}}); },
            "overlapping regions");
    rejects(
        [&] { Probe bad(Model::cp300, code, {0, 0xa0000001, 0x08000000, 8192, {}, false, {}}); },
        "unaligned entry");
    // MOV.L literal,R1; MOV.L @R1,R0; literal at 4 = 0xffe00000.
    constexpr std::array<u8, 8> unknown{0xd1, 0x00, 0x60, 0x12, 0xff, 0xe0, 0x00, 0x00};
    Probe stopped(Model::cp300, unknown, map);
    const auto fault = stopped.run(9);
    require(fault.stop == Stop::bus && fault.executed == 1 && fault.instruction_pc == 0xa0000002 &&
                fault.bus && fault.bus->access == Access::read &&
                fault.bus->address == 0xffe00000 && fault.bus->width == 4,
            "first unknown MMIO diagnostic");
    require(stopped.run(9).executed == 0, "faulted instruction is never silently retried");
    constexpr std::array<u8, 8> rom_write{0xd1, 0x00, 0x21, 0x00, 0xa0, 0x00, 0x00, 0x00};
    Probe immutable(Model::cp330_plus, rom_write, map);
    const auto denied = immutable.run(9);
    require(denied.bus && denied.bus->access == Access::write &&
                denied.bus->reason == "ROM is read-only",
            "guest ROM write must stop");
}
void reset_hardware_test() {
    constexpr std::array<u8, 12> code{0xe0, 0x42, 0xd1, 0x01, 0x21, 0x02,
                                      0x00, 0x1b, 0xfe, 0xc1, 0x00, 0x00};
    constexpr Map map{0, 0xa0000000, 0x08000000, 8192, {}, true, {}};
    Probe probe(Model::cp330_plus, code, map);
    require(probe.run(10).stop == Stop::sleep, "BSC configuration write from guest");
    require(probe.read(0xfec10000, 4) == 0x42, "BSC readback");
    probe.write(0xff00001c, 4, 0x80b);
    require(probe.read(0xff00001c, 4) == 3, "CCR invalidation bits self-clear");
    probe.write(0xfd800ffc, 4, 0x11223344);
    require(probe.read(0xfd800ffd, 1) == 0x22 && probe.read(0xfd800ffe, 2) == 0x3344,
            "RS RAM big-endian access");
    // Drive strength is latched as a 16-bit PFC register, not GPIO data.
    probe.write(0xa4050186, 2, 0xabcd5555);
    probe.write(0xa4050190, 1, 0x123456a5);
    require(probe.read(0xa4050186, 2) == 0x5555 && probe.read(0xa4050190, 1) == 0xa5,
            "PFC configuration widths");
    rejects([&] { probe.write(0xa4050186, 4, 0); }, "unaligned/wrong PFC width");
    rejects([&] { probe.write(0xa40501f3, 1, 0); }, "unknown touch register not guessed");
    // RWDT uses keyed word writes and byte reads; it may remain disabled.
    probe.write(0xa4520004, 2, 0xa507);
    probe.write(0xa4520004, 2, 0x0001);
    probe.write(0xa4520000, 2, 0x5a3b);
    require(probe.read(0xa4520004, 1) == 7 && probe.read(0xa4520000, 1) == 0x3b,
            "keyed stopped watchdog");
    rejects([&] { probe.write(0xa4520004, 2, 0xa587); }, "active watchdog not fabricated");
    rejects([&] { probe.write(0xa4520004, 1, 0); }, "wrong watchdog width");
    Probe second(Model::cp330_plus, code, map);
    require(second.read(0xfd800ffc, 4) == 0, "RS RAM isolated per instance");
    rejects([&] { (void)second.read(0xa4050186, 2); }, "PFC reset not invented");
    rejects([&] { (void)second.read(0xfec10000, 4); }, "unknown register reset read");
    rejects([&] { second.write(0xfec10054, 4, 0); }, "unknown BSC register write");
    rejects([&] { second.write(0xfec10000, 2, 0); }, "wrong BSC access width");
    rejects([&] { Probe wrong(Model::cp330, code, map); }, "wrong SoC configuration");
    auto array_map = map;
    array_map.sh7305_reset = false;
    Probe strict(Model::cp330_plus, code, array_map);
    require(strict.run(10).stop == Stop::bus, "strict array-only probe remains available");
}
void reset_mmu_test() {
    // Guest LDTLB, MOV.L literal,R1, MOV.L @R1,R0, SLEEP.
    constexpr std::array<u8, 12> code{0x00, 0x38, 0xd1, 0x01, 0x60, 0x12,
                                      0x00, 0x1b, 0x01, 0x00, 0x00, 0x00};
    constexpr Map map{0, 0xa0000000, 0x08000000, 8192, {}, true, {}};
    const auto configure = [](Probe& probe) {
        probe.write(0xff000000, 4, 0x01000000);
        probe.write(0xff000004, 4, 0x08000174);
        probe.write(0xff000034, 4, 0);
        probe.write(0xff000010, 4, 4);
        require(probe.read(0xff000010, 4) == 0 && !probe.translation_enabled(),
                "MMUCR invalidate command self-clears");
        probe.write(0x08000000, 4, 0x12345678);
        probe.write(0xff000010, 4, 1);
    };
    Probe probe(Model::cp330_plus, code, map);
    configure(probe);
    require(probe.run(10).stop == Stop::sleep && probe.cpu().r[0] == 0x12345678,
            "guest LDTLB and virtual read use shared SH4 MMU");
    probe.write(0x01000000, 4, 0x87654321);
    require(probe.read(0xa8000000, 4) == 0x87654321, "translated write and P2 alias");
    probe.write(0xff000010, 4, 5);
    bool missed = false;
    try {
        (void)probe.read(0x01000000, 4);
    } catch (const MmuFault& fault) {
        missed = fault.va == 0x01000000 && fault.code == 0x40;
    }
    require(missed, "MMU invalidation removes guest mapping");
    Probe missing(Model::cp330_plus, code, map);
    configure(missing);
    missing.write(0xff000004, 4, 0); // no valid entry
    const auto fault = missing.run(10);
    require(fault.stop == Stop::cpu_fault && fault.detail.find("VA=0x1000000") != std::string::npos,
            "unhandled guest MMU fault stops with virtual address");
}

void ram_entry_test() {
    // Execute original bytes from writable RAM, with a PC-relative literal
    // and a P2-aliased RAM store, then stop in SLEEP.
    constexpr std::array<u8, 12> code{0xe0, 0x7f, 0xd1, 0x01, 0x21, 0x00,
                                      0x00, 0x1b, 0xac, 0x00, 0x10, 0x00};
    constexpr Map map{0, 0x8c000000, 0x0c000000, 8192, 0x8c002000, false, 0x8c000000};
    for (const auto model : {Model::cp300, Model::cp300_plus, Model::cp330}) {
        Probe probe(model, code, map);
        require(probe.run(10).stop == Stop::sleep && probe.cpu().cycles == 4,
                "native RAM-entry execution");
        require(probe.read(0x8c001000, 1) == 0x7f, "RAM image writes share physical alias");
        rejects([&] { (void)probe.read(0, 2); }, "no fake flash at zero");
        rejects([&] { probe.initialize_ram(0x8c000000, code); }, "no reload after execution");
    }
    // RAM calls actual caller-supplied ROM instructions, not a service shim.
    constexpr std::array<u8, 12> caller{0xd1, 0x01, 0x41, 0x0b, 0x00, 0x09,
                                        0x00, 0x1b, 0xa0, 0x00, 0x00, 0x00};
    constexpr std::array<u8, 6> boot{0xe0, 0x42, 0x00, 0x0b, 0x00, 0x09};
    Probe attached(Model::cp300, caller, map);
    rejects([&] { attached.attach_boot_rom(0x0c000000, boot); }, "Boot ROM overlaps RAM");
    attached.attach_boot_rom(0, boot);
    require(attached.run(10).stop == Stop::sleep && attached.cpu().r[0] == 0x42,
            "actual ROM subroutine returns into RAM caller");
    rejects([&] { attached.write(0xa0000000, 2, 0); }, "Boot ROM remains read-only");
    rejects([&] { attached.attach_boot_rom(0, boot); }, "Boot ROM cannot be replaced");
    auto bad = map;
    bad.entry += 0x1000;
    rejects([&] { Probe probe(Model::cp300, code, bad); }, "entry outside loaded image");
    bad = map;
    bad.ram_load = 0x8c001ff8;
    rejects([&] { Probe probe(Model::cp300, code, bad); }, "image exceeds RAM");
}
void sh7291_init_test() {
    constexpr std::array<u8, 16> code{0xd1, 0x02, 0x60, 0x11, 0xcb, 0x03, 0x21, 0x01,
                                      0x00, 0x1b, 0x00, 0x09, 0xa4, 0x00, 0x00, 0x16};
    constexpr Map map{0, 0xa0000000, 0x0c000000, 8192, {}, false, {}, true};
    Probe probe(Model::cp300, code, map);
    require(probe.read(0xa4000016, 2) == 0, "IPRC reset");
    require(probe.run(10).stop == Stop::sleep && probe.read(0xa4000016, 2) == 3,
            "guest read-modify-write IPRC");
    require(probe.read(0xa4000018, 2) == 0, "IPRD independent");
    for (u32 address : {0xa4000004u, 0xa4000006u, 0xa4000008u}) {
        require(probe.read(address, 1) == 0, "IRR no pending sources");
        probe.write(address, 1, 0xff);
        require(probe.read(address, 1) == 0, "IRR write cannot set a request");
        probe.write(address, 1, 0);
        require(probe.read(address, 1) == 0, "IRR clear while idle");
        rejects([&] { (void)probe.read(address, 2); }, "IRR width");
    }
    rejects([&] { probe.write(0xa4000016, 1, 0); }, "IPR width");
    require(probe.read(0xa4000088, 2) == 0x40, "ADC control reset");
    Probe second(Model::cp330, code, map);
    require(second.read(0xa4000016, 2) == 0, "IPR isolated");
    rejects([&] { Probe wrong(Model::cp330_plus, code, map); }, "SH7291 model gate");
}
void sh7291_gpio_test() {
    // Guest reads PHCR, then reads PHDR through ordinary MOV instructions.
    constexpr std::array<u8, 20> code{0xd1, 0x02, 0x60, 0x11, 0xd2, 0x02, 0x63, 0x20, 0x00, 0x1b,
                                      0x00, 0x09, 0xa4, 0x00, 0x01, 0x0e, 0xa4, 0x00, 0x01, 0x2e};
    constexpr Map map{0, 0xa0000000, 0x0c000000, 8192, {}, false, {}, true};
    Probe probe(Model::cp330, code, map);
    require(probe.read(0xa400010e, 2) == 0x3c00 && probe.read(0xa4000118, 2) == 0x20aa,
            "reference GPIO reset values");
    probe.write(0xa400010e, 2, 0xffff);
    require(probe.read(0xa400010e, 2) == 0x3fff, "PHCR reserved bits");
    rejects([&] { (void)probe.read(0xa400012e, 1); }, "unknown floating pin not fabricated");
    probe.gpio_inputs('H', 0x7f, 0x02);
    require(probe.run(10).stop == Stop::sleep && probe.cpu().r[0] == 0x3fff &&
                probe.cpu().r[3] == 2,
            "guest GPIO input and mode register read");
    probe.write(0xa400010e, 2, 0x1555);
    probe.write(0xa400012e, 1, 0xff);
    require(probe.read(0xa400012e, 1) == 0x7f, "GPIO output latch and valid pin mask");
    probe.gpio_inputs('M', 0x0f, 0);
    probe.write(0xa4000118, 2, 0xffff);
    require(probe.read(0xa4000118, 2) == 0x33ff, "PMCR valid bits");
    rejects([&] { probe.gpio_inputs('M', 0x20, 0); }, "nonexistent pin");
    probe.write(0xa4000114, 2, 0x55);
    probe.write(0xa4000134, 1, 0xff);
    require(probe.read(0xa4000134, 1) == 0, "PLDR has no output latch");
    probe.write(0xa4000114, 2, 0xaa);
    probe.gpio_inputs('L', 0xf, 0xa);
    probe.connect_pen_detect('L', 0, true);
    require(probe.read(0xa4000134, 1) == 0xb, "pen-up GPIO level");
    probe.digitizer().contact(12000, 42000, true);
    require(probe.read(0xa4000134, 1) == 0xa, "pen-down GPIO level");
    probe.digitizer().cancel();
    require(probe.read(0xa4000134, 1) == 0xb, "pen release GPIO level");
    rejects([&] { probe.connect_pen_detect('L', 4, false); }, "invalid pen wiring");
    probe.write(0xffffff84, 2, 0x5a42);
    probe.write(0xffffff86, 2, 0xa503);
    probe.write(0xffffff86, 2, 0x0000);
    require(probe.read(0xffffff84, 2) == 0x42 && probe.read(0xffffff86, 2) == 3,
            "SH7291 keyed stopped watchdog");
    probe.write(0xffffff86, 2, 0xa580);
    require(probe.read(0xffffff86, 1) == 0x80, "WDT active mode");
    probe.write(0xffffff86, 2, 0xa500);
    require(probe.read(0xffffff80, 2) == 0x1003, "SH7291 FRQCR reset");
    probe.write(0xffffff80, 2, 0xffff);
    require(probe.read(0xffffff80, 2) == 0x1333, "SH7291 FRQCR mask");
    probe.write(0xa4000010, 2, 0xffff);
    require(probe.read(0xa4000010, 2) == 0xefff, "ICR1 mask");
    Probe other(Model::cp330, code, map);
    require(other.read(0xa400010e, 2) == 0x3c00, "GPIO isolated");
    rejects([&] { (void)other.read(0xa400010e, 1); }, "GPIO wrong access width");
}
void timed_sh7291_test() {
    constexpr std::array<u8, 4> loop{0xaf, 0xfe, 0x00, 0x09};
    constexpr Map map{0, 0xa0000000, 0x0c000000, 8192, {}, false, {}, true};
    Probe probe(Model::cp300, loop, map);
    probe.write(0xffffff84, 2, 0x5afe);
    probe.write(0xffffff86, 2, 0xa581); // interval /4
    require(probe.run(7).stop == Stop::budget && probe.read(0xffffff84, 1) == 0xff &&
                probe.read(0xffffff86, 1) == 0x81,
            "interval WDT count");
    require(probe.run(1).stop == Stop::budget && probe.read(0xffffff84, 1) == 0 &&
                probe.read(0xffffff86, 1) == 0x89,
            "interval WDT overflow");
    probe.write(0xffffff86, 2, 0xa581);
    require(probe.read(0xffffff86, 1) == 0x81, "WDT overflow W0C");
    probe.write(0xffffff86, 2, 0xa500);
    probe.connect_pen_axis(0, false, false, 1023);
    probe.connect_pen_axis(1, true, true, 0);
    probe.digitizer().contact(16384, 49151, true);
    probe.write(0xa4000088, 2, 0x2011); // scan channels 0..1, divider 4
    require(probe.run(127).stop == Stop::budget && probe.read(0xa4000088, 2) == 0x2011,
            "ADC has nonzero conversion latency");
    require(probe.run(129).stop == Stop::budget && probe.read(0xa4000088, 2) == 0x8011 &&
                probe.read(0xa4000080, 2) == (256 << 6) && probe.read(0xa4000082, 2) == (256 << 6),
            "10-bit left-aligned pen scan");
    probe.digitizer().cancel();
    probe.write(0xa4000088, 2, 0x2000);
    require(probe.run(128).stop == Stop::budget && probe.read(0xa4000080, 2) == (1023 << 6),
            "explicit open-circuit analog level");
    // Guest starts a conversion, polls ADF through MOV.W, and reads ADDRA.
    constexpr std::array<u8, 32> poll{0xd1, 0x05, 0x90, 0x07, 0x21, 0x01, 0x60, 0x11,
                                      0x40, 0x11, 0x89, 0xfc, 0xd2, 0x03, 0x63, 0x21,
                                      0x00, 0x1b, 0x00, 0x09, 0x20, 0x00, 0x00, 0x00,
                                      0xa4, 0x00, 0x00, 0x88, 0xa4, 0x00, 0x00, 0x80};
    Probe guest_adc(Model::cp300, poll, map);
    guest_adc.connect_pen_axis(0, false, false, 0);
    guest_adc.digitizer().contact(32768, 0, true);
    const auto outcome = guest_adc.run(1000);
    require(outcome.stop == Stop::sleep && guest_adc.cpu().r[3] == 0xffff8000,
            "guest polls real ADF and loads left-aligned 10-bit sample");
    Probe missing(Model::cp330, loop, map);
    missing.write(0xa4000088, 2, 0x2002);
    require(missing.run(128).stop == Stop::cpu_fault,
            "unconnected analog input does not invent a voltage");
    Probe wdt_reset(Model::cp330, loop, map);
    wdt_reset.write(0xffffff84, 2, 0x5aff);
    wdt_reset.write(0xffffff86, 2, 0xa5c0);
    require(wdt_reset.run(2).stop == Stop::cpu_fault,
            "watchdog reset request is not silently ignored");
}
void sh7305_gpio_reference_test() {
    constexpr std::array<u8, 4> code{0xaf, 0xfe, 0x00, 0x09};
    Map map{0, 0xa0000000, 0x08000000, 8192, {}, true, {}};
    Probe strict(Model::cp330_plus, code, map);
    rejects([&] { (void)strict.read(0xa405010a, 2); }, "PFC reference must be opted in");
    map.sh7724_pfc = true;
    Probe unseeded(Model::cp330_plus, code, map);
    rejects([&] { (void)unseeded.read(0xa4050195, 1); }, "SH7305 pull reset remains unknown");
    map.pull_seed = 0xff;
    map.rtc_hz = 1280;
    Probe probe(Model::cp330_plus, code, map);
    require(probe.read(0xa4050195, 1) == 0xff, "explicit pull reset");
    probe.write(0xa4050195, 1, 0xc1);
    require(probe.read(0xa4050195, 1) == 0xc1 && probe.read(0xa4050194, 1) == 0xff,
            "pull latches are independent");
    require(probe.read(0xa413fec0, 1) == 0, "RTC initial phase");
    require(probe.run(9).stop == Stop::budget && probe.read(0xa413fec0, 1) == 0,
            "RTC before carry");
    require(probe.run(1).stop == Stop::budget && probe.read(0xa413fec0, 1) == 1,
            "RTC carries at 128 Hz");
    probe.write(0xa413fec0, 1, 0xff);
    require(probe.read(0xa413fec0, 1) == 1, "RTC divider is read-only");
    require(probe.run(1270).stop == Stop::budget && probe.read(0xa413fec0, 1) == 0,
            "RTC divider wraps each second");
    require(probe.read(0xa405010a, 2) == 0xaaaa && probe.read(0xa405010c, 2) == 0x0555 &&
                probe.read(0xa405012a, 1) == 0xff,
            "neighboring SoC PFC reset and pull-up");
    require(probe.read(0xa4050128, 1) == 0xc0, "Port E reference pull-down");
    probe.write(0xa405010c, 2, 0xffff);
    require(probe.read(0xa405010c, 2) == 0x0fff, "Port G reserved bits");
    probe.write(0xa405010a, 2, 0x5555);
    probe.write(0xa405012a, 1, 0xab);
    require(probe.read(0xa405012a, 1) == 0xab, "Port F output");
    probe.write(0xa405010a, 2, 0xffff);
    rejects([&] { (void)probe.read(0xa405012a, 1); }, "floating reference input");
    probe.gpio_inputs('F', 0xff, 0x42);
    probe.connect_pen_detect('F', 0, false);
    require(probe.read(0xa405012a, 1) == 0x42, "released pen");
    probe.digitizer().contact(123, 456, true);
    require(probe.read(0xa405012a, 1) == 0x43, "guest can read contact");
    probe.digitizer().cancel();
    require(probe.read(0xa405012a, 1) == 0x42, "release");
    map.sh7305_reset = false;
    rejects([&] { Probe bad(Model::cp330, code, map); }, "reference SoC mode gate");
}
void sdram_command_test() {
    constexpr std::array<u8, 4> code{0xaf, 0xfe, 0x00, 0x09};
    constexpr Map map{0, 0xa0000000, 0x08000000, 8192, {}, true, {}};
    Probe probe(Model::cp330_plus, code, map);
    require(!probe.sdram_mode_address_bits(3), "no invented SDRAM mode");
    probe.write(0xfec15040, 2, 0xffff);
    require(probe.sdram_mode_address_bits(3) == 0x40, "MRS is address encoded");
    probe.write(0xfec14060, 2, 0);
    require(probe.sdram_mode_address_bits(2) == 0x60 && probe.sdram_mode_address_bits(3) == 0x40,
            "separate SDRAM chip selects");
    rejects([&] { (void)probe.read(0xfec15040, 2); }, "MRS is not readable RAM");
    rejects([&] { probe.write(0xfec15040, 4, 0); }, "wrong MRS width");
    rejects([&] { probe.write(0xfec15002, 2, 0); }, "unsupported MRS mode");
    probe.write(0xfec10048, 4, 0xa55a0008);
    probe.write(0xfec10048, 4, 0x0);
    require(probe.read(0xfec10048, 4) == 8, "refresh control key not latched");
    probe.write(0xfec10050, 4, 0xa55a007c);
    require(probe.read(0xfec10050, 4) == 0x7c, "refresh constant");
}
void diagnostic_clock_test() {
    constexpr std::array<u8, 4> code{0xaf, 0xfe, 0x00, 0x09};
    auto map = Map{0, 0xa0000000, 0x08000000, 8192, {}, true, {}};
    Probe strict(Model::cp330_plus, code, map);
    require(strict.read(0xff000024, 4) == 0, "SH4A power-on reset event");
    strict.write(0xff000024, 4, 0xffffffff);
    require(strict.read(0xff000024, 4) == 0xfff, "EXPEVT reserved bits");
    rejects([&] { (void)strict.read(0xa4150024, 4); }, "unknown PLL reset not invented");
    map.pll_seed = 0x5000;
    map.frq_seed = 0x0f011112;
    Probe probe(Model::cp330_plus, code, map);
    require(probe.read(0xa4150024, 4) == 0x5000 && probe.read(0xa4150060, 4) == 0 &&
                probe.read(0xa4150000, 4) == 0x0f011112,
            "explicit PLL seed");
    probe.write(0xa4150050, 4, 0x123);
    require(probe.read(0xa4150060, 4) == 1, "clock transition busy");
    require(probe.run(32).stop == Stop::budget && probe.read(0xa4150060, 4) == 0,
            "clock transition completes in diagnostic time");
    probe.write(0xa4150000, 4, 0x8f011112);
    require(probe.read(0xa4150000, 4) == 0x0f011112 && probe.read(0xa4150060, 4) == 1,
            "FRQCR kick self-clear");
}
} // namespace
int main() {
    try {
        frame_test();
        pen_test();
        probe_test();
        reset_hardware_test();
        reset_mmu_test();
        ram_entry_test();
        sh7291_init_test();
        sh7291_gpio_test();
        timed_sh7291_test();
        sh7305_gpio_reference_test();
        sdram_command_test();
        diagnostic_clock_test();
        std::cout
            << "ClassPad BW: four model identities, native CPU port, LCD and pen tests passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
