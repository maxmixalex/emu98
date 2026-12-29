#include "native_scalar.hpp"
// Synthetic reset-peripheral tests and optional read-only native boot probes.
#include "emu98/session.hpp"
#include <algorithm>
#include <fstream>
#include <iostream>
using namespace emu98;
namespace {
void require(bool ok, const char* message) {
    if (!ok)
        throw Fault(message);
}
template <class F> void rejects(F&& fn) {
    try {
        fn();
    } catch (const Fault&) {
        return;
    }
    throw Fault("Expected refusal");
}
void sd_dma(std::span<const u8> rom) {
    // This ROM has a structural SH3 layout but no matching known digest.
    Session session(Machine::open_image(rom, true));
    auto& m = session.machine();
    constexpr u32 sd = SdController::sh3_base, fifo = sd + 0x30;
    constexpr u32 dma = 0xa4000020, dmaor = 0xa4000060, dmars = 0xa4090000;
    constexpr u32 ram = 0xa8000100, internal = 0xa5600000;
    auto image = make_sd_image();
    for (unsigned i = 0; i < 512; ++i)
        image[i] = u8(i * 17 + 3);
    m.configure_sd(image, true);
    auto sdw = [&](u32 off, u16 v) { m.write(sd + off, 2, v); };
    auto program = [&](unsigned channel, u32 src, u32 dst, u32 count, u32 control, u32 request) {
        const u32 base = dma + 16 * channel;
        m.write(base + 12, 4, 0);
        m.write(base, 4, src);
        m.write(base + 4, 4, dst);
        m.write(base + 8, 4, count);
        const u32 selector = dmars + (channel / 2) * 4;
        const unsigned shift = 8 * (channel % 2);
        m.write(selector, 2, (m.read(selector, 2) & ~(255u << shift)) | (request << shift));
        m.write(base + 12, 4, control);
    };
    sdw(0, 55);
    sdw(0, 41);
    sdw(6, 1);
    sdw(0, 7);
    sdw(6, 0);
    sdw(0x26, 512);
    sdw(0, 17);
    program(0, fifo, ram, 128, 0x4809, 0xc2);
    require(m.sd()->busy() && m.read(dma + 8, 4) == 128 && m.peek(ram, 2) == 0,
            "SD DMA does not run with DME disabled");
    m.write(dmaor, 2, 1);
    require(m.read(dma + 8, 4) == 128, "SDHI extended-mode gate");
    // A snapshot may contain an armed DMA and an active FIFO simultaneously.
    auto fork = session.fork();
    fork.machine().write(sd + 0xd8, 2, 2);
    require(fork.machine().read(dma + 8, 4) == 0 && (fork.machine().read(dma + 12, 4) & 2u) &&
                fork.machine().sd()->busy() && m.peek(ram, 2) == 0,
            "Partial SD DMA completes independently after snapshot restore");
    sdw(0xd8, 2);
    require(m.read(dma + 8, 4) == 0 && (m.read(dma + 12, 4) & 2u) && m.sd()->busy(),
            "First half DMA count and TE");
    program(1, fifo, ram + 256, 128, 0x4809, 0xc2);
    require(!m.sd()->busy() && (m.read(dma + 28, 4) & 2u), "Second channel completes FIFO");
    for (unsigned i = 0; i < 512; i += 2)
        require(m.peek(ram + i, 2) == ((u32(image[i]) << 8) | image[i + 1]), "RX byte order");
    // Transmit from modeled on-chip RAM, then read the written sector back.
    for (unsigned i = 0; i < 512; i += 2)
        m.write(internal + i, 2, u16(0x5a00u | (i / 2)));
    sdw(4, 512);
    sdw(0, 24);
    program(2, internal, fifo, 256, 0x1809, 0xc1);
    require(!m.sd()->busy() && m.sd()->sectors_written() == 1 && m.read(dma + 40, 4) == 0,
            "TX DMA writes one complete sector from on-chip RAM");
    sdw(0, 17);
    program(3, fifo, ram, 256, 0x4809, 0xc2);
    require(!m.sd()->busy(), "All four SH3 DMA channels accessible");
    for (unsigned i = 0; i < 512; i += 2)
        require(m.peek(ram + i, 2) == (0x5a00u | (i / 2)), "TX readback");
    sdw(0, 17);
    program(0, fifo, 0xa0000000, 256, 0x4809, 0xc2);
    require((m.read(dmaor, 2) & 4u) && m.read(dma + 8, 4) == 256 && m.sd()->busy(),
            "DMA address error leaves FIFO and count unchanged");
    m.write(dma + 12, 4, 0);
    m.write(dmaor, 2, 1);
    program(0, fifo, ram, 256, 0x4809, 0xc2);
    require(!m.sd()->busy() && m.peek(ram, 2) == 0x5a00, "DMA recovers after address error clear");
    require(m.unknown_mmio().empty(), "SD DMA register map");
    std::cout << "PASS SH3 SDHI DMA four channels, RX/TX, address error, snapshot, unlisted ROM\n";
}
void synthetic() {
    std::vector<u8> rom(fx_sh3_boot.flash_bytes, 0xff);
    std::copy_n("CASIOWIN", 8, rom.begin() + fx_sh3_boot.signature_offset);
    const std::array<u8, 4> loop{0xaf, 0xfe, 0, 9};
    std::copy(loop.begin(), loop.end(), rom.begin());
    const std::array<u8, 12> literals{0xff, 0xff, 0xff, 0x82, 0xff, 0xff,
                                      0xff, 0xec, 0xff, 0xff, 0xfe, 0xc0};
    std::copy(literals.begin(), literals.end(), rom.begin() + 0x100);
    require(identify_rom(rom).profile_id == fx_sh3_boot.id, "SH3 reset layout identity");
    rejects([&] { Machine wrong(rom); });
    sd_dma(rom);
    Session session(std::make_unique<Machine>(rom, true, std::nullopt, fx_sh3_boot.id));
    auto& m = session.machine();
    m.write(0xa5600000, 4, 0x12345678);
    require(m.peek(0xa5600000, 4) == 0x12345678, "SH3 internal RAM");
    rejects([&] { (void)m.read(0xa44b0000, 2); });
    m.enable_usb();
    require(m.usb() && m.usb()->byte_controller() && !m.usb()->attached(),
            "SH7337 controller present without cable");
    m.enable_serial();
    require(m.serial_attached(), "SH3 SCIF2 wire attachment");
    m.serial_disconnect();
    rejects([&] { m.key("unknown"); });
    require(!m.storage_transfer_idle(), "Unqualified SH3 storage paths refused");
    m.write(0xffffff84, 2, 0x5afe);
    m.write(0xffffff84, 2, 0x1111);
    m.write(0xffffff86, 2, 0xa585);
    m.run(255);
    require(m.read(0xffffff84, 1) == 0xfe, "WDT clock and keyed write");
    m.run(1);
    require(m.read(0xffffff84, 1) == 0xff, "WDT first tick");
    auto fork = session.fork();
    fork.run(256);
    require(fork.machine().read(0xffffff84, 1) == 0 &&
                (fork.machine().read(0xffffff86, 1) & 8) != 0 && m.read(0xffffff84, 1) == 0xff,
            "WDT overflow and independent snapshot timing");
    m.write(0xffffff86, 2, 0xa505);
    m.run(1024);
    require(m.read(0xffffff84, 1) == 0xff, "WDT stop");
    m.write(0xffffffe0, 4, 0x104);
    require(m.read(0xffffffe0, 4) == 0x100, "MMU invalidate self-clears");
    m.write(0xffffffe0, 4, 0x101);
    require(m.read(0xffffffe0, 4) == 0x101, "SH3 translation control");
    m.write(0xffffffe0, 4, 0x100);
    // SH3 LDTLB and the four-way indexed address/data arrays differ from SH4A.
    {
        auto translated = session.fork();
        auto& t = translated.machine();
        t.write(0xa8004000, 4, 0x12345678);
        t.write(0xa8002000, 2, 0x0038); // LDTLB
        t.cpu.pc = 0xa8002000;
        sh4_set_sr(t.cpu, MD | IMASK);
        t.write(0xfffffff0, 4, 0x00304011);
        t.write(0xfffffff4, 4, 0x08004174);
        t.write(0xffffffe0, 4, 0x20);
        t.run(1);
        require(t.read(0xf2004200, 4) == 0x00300111 && t.read(0xf3004200, 4) == 0x08004174,
                "SH3 LDTLB selects set and way");
        t.write(0xffffffe0, 4, 1);
        require(t.read(0x00304000, 4) == 0x12345678, "SH3 translated read");
        auto copy = translated.fork();
        copy.machine().write(0x00304004, 4, 0xabcdef01);
        require(copy.machine().peek(0xa8004004, 4) == 0xabcdef01 && t.peek(0xa8004004, 4) == 0,
                "SH3 TLB state and translated writes fork independently");
        copy.machine().write(0xffffffe0, 4, 5);
        bool miss = false;
        try {
            (void)copy.machine().read(0x00304000, 4);
        } catch (const MmuFault& error) {
            miss = error.code == 0x40 && error.va == 0x00304000 && error.vector == 0x400;
        }
        require(miss && t.read(0x00304000, 4) == 0x12345678, "SH3 TLB flush and miss");
    }
    {
        auto probe = session.fork();
        auto& t = probe.machine();
        t.write(0xffffffe0, 4, 0x31);
        sh4_set_sr(t.cpu, MD | IMASK);
        t.cpu.pc = 0x00304000;
        t.cpu.vbr = 0x88002000;
        t.configure_trace(true, false);
        t.add_breakpoint(t.cpu.pc);
        require(!t.at_breakpoint() && t.read(0xffffffe0, 4) == 0x31,
                "SH3 fetch probe preserves replacement way");
        t.step();
        require(t.cpu.pc == 0x88002400 && t.read(0xffffffd4, 4) == 0x40 &&
                    t.read(0xfffffffc, 4) == 0x00304000 && t.read(0xffffffe0, 4) == 1 &&
                    t.inspect_trace().instructions.empty(),
                "SH3 actual fetch miss selects way");
        t.write(0x88002400, 2, 0xfffd);
        t.step();
        require(t.cpu.pc == 0xa0000000 && !t.cpu.vbr && !t.read(0xffffffe0, 4) &&
                    t.cpu.exceptions == 2,
                "SH3 blocked exception enters reset");
        rejects([&] { t.write(0xff000024, 4, 0x180); });
        sh4_set_sr(t.cpu, MD | IMASK);
        t.cpu.pc = 0x88002000;
        t.write(t.cpu.pc, 2, 0xc30a);
        t.step();
        require(t.read(0xffffffd4, 4) == 0x160 && t.read(0xffffffd0, 4) == 40 &&
                    t.inspect_trace().instructions.back().completed,
                "SH3 TRAPA uses native event registers");
    }
    m.write(0xa40a0008, 2, 0xa521);
    m.write(0xa40a0008, 2, 0x0055);
    require(m.read(0xa40a0008, 1) == 0x21, "UCLKCR accepts only keyed writes");
    rejects([&] { m.write(0xa40a0008, 1, 0); });

    // Ordinary SH3 timer: divide the nominal clock by four. Underflow is
    // latched, reloads the count and can be cleared but not set by software.
    m.write(0xfffffe94, 4, 5);
    m.write(0xfffffe98, 4, 2);
    m.write(0xfffffe9c, 2, 0);
    m.write(0xfffffe92, 1, 1);
    m.run(8);
    require(m.read(0xfffffe98, 4) == 0, "SH3 TMU countdown");
    m.run(5);
    require((m.read(0xfffffe9c, 2) & 0x100) != 0, "SH3 TMU underflow");
    m.write(0xfffffe9c, 2, 0);
    m.write(0xfffffe92, 1, 0);
    require((m.read(0xfffffe9c, 2) & 0x100) == 0, "SH3 TMU clear");
    rejects([&] { m.write(0xfffffe9c, 2, 5); });

    // RTC-clock extension runs independently of the nominal TMU clock.
    m.write(0xa44c0034, 4, 3);
    m.write(0xa44c0038, 4, 0);
    m.write(0xa44c003c, 1, 0);
    m.write(0xa44c0030, 1, 1);
    m.run(fx_sh3_boot.model_ips / 32768 + 1);
    require((m.read(0xa44c003c, 1) & 2) != 0, "SH3 ETMU underflow");
    m.write(0xa44c0030, 1, 0);

    m.write(0xa4000088, 2, 0x2002);
    auto conversion = session.fork();
    conversion.run(fx_sh3_boot.model_ips / 10000 + 1);
    require(conversion.machine().read(0xa4000084, 2) == 0x9000 &&
                (conversion.machine().read(0xa4000088, 2) & 0xa000) == 0x8000 &&
                (m.read(0xa4000088, 2) & 0xa000) == 0x2000,
            "SH3 ADC single conversion and snapshot independence");
    m.write(0xa4000088, 2, 0);
    rejects([&] { m.write(0xa4000088, 2, 0x3000); });
    require(m.read(0xa4000088, 2) == 0, "Rejected conversion leaves control unchanged");
    {
        auto scan = session.fork();
        auto& s = scan.machine();
        s.cpu.sleeping = true;
        s.set_adc_input(0, 42);
        s.set_adc_input(1, 999);
        s.write(0xa4000088, 2, 0x2021);
        s.set_adc_input(0, 0);
        s.run(152);
        require(s.read(0xa4000080, 2) == (42u << 6) && (s.read(0xa4000088, 2) & 0xa000) == 0x2000,
                "SH3 multi-channel first sample held");
        s.run(128);
        require(s.read(0xa4000082, 2) == (999u << 6) && (s.read(0xa4000088, 2) & 0xa000) == 0x8000,
                "SH3 multi-channel group completion");
    }
    // A pending ADC IRQ must honor IMASK, then enter the native SH3 vector.
    m.cpu.vbr = 0x88000000;
    m.write(m.cpu.vbr + 0x600, 2, 0x0009);
    m.write(m.cpu.vbr + 0x602, 2, 0x0009);
    sh4_set_sr(m.cpu, MD | IMASK);
    m.write(0xa400001a, 2, 5);
    m.write(0xa4000088, 2, 0x6000);
    m.cpu.sleeping = true;
    const auto executed = m.cpu.cycles - m.cpu.idle;
    m.run(fx_sh3_boot.model_ips / 10000 + 10);
    require(m.cpu.sleeping && m.cpu.interrupts == 0 && m.cpu.cycles - m.cpu.idle == executed,
            "Masked SH3 interrupt does not wake CPU");
    sh4_set_sr(m.cpu, MD);
    m.run(2);
    require(!m.cpu.sleeping && m.cpu.interrupts == 1 && m.read(0xa4000000, 4) == 0x980 &&
                m.cpu.pc == m.cpu.vbr + 0x602,
            "Unmasked SH3 ADC enters native interrupt vector");
    m.write(0xa4000088, 2, 0);
    require(m.read(0xa441001c, 2) == 0, "SH3 disconnected SCIF FIFO");
    (void)m.read(0xa455001c, 2); // no card, but guest controller is accessible
    auto empty_sd = session.fork();
    require(empty_sd.machine().read(0xa455001c, 2) == m.read(0xa455001c, 2),
            "Absent SD controller survives snapshot");
    require(m.cold_restart()->cpu.pc == fx_sh3_boot.reset_pc, "Cold reset with absent SD");
    // Selected rows of the SH3 GPIO matrix drive active-low Port A inputs.
    m.write(0xa4000100, 2, 0xaaaa);
    m.write(0xa4000102, 2, 0xaaaa);
    m.write(0xa4000118, 2, 0xaaaa);
    m.write(0xa4000122, 1, 0);
    m.write(0xa4000138, 1, 0);
    rejects([&] { m.key_matrix(0, 10, true); });
    m.key("1", "down"); // column 2, bit 6 on standard matrix
    m.key_matrix(2, 8, true);
    require(m.read(0xa4000120, 1) == 0xff, "Undriven rows have no key signal");
    m.write(0xa4000102, 2, 0xaa9a); // B2 output
    require(m.read(0xa4000120, 1) == 0xbf, "B2 selects numeric key");
    m.write(0xa4000118, 2, 0xaaa9); // M0 output
    require(m.read(0xa4000120, 1) == 0xbb, "Multiple selected rows combine inputs");
    m.write(0xa4000122, 1, 4);
    require(m.read(0xa4000120, 1) == 0xfb, "High-driven row does not pull low");
    m.key("", "release-all");
    require(m.read(0xa4000120, 1) == 0xff, "Released inputs return high");

    // Enter a sleeping context with the same GPIO configuration used by
    // the native SH3 OFF routine. PINT must wake through the real vector.
    m.write(0xa4000102, 2, 0xaaa9);
    m.write(0xa4000118, 2, 0xaaaa);
    m.write(0xa4000122, 1, 0);
    m.write(0xa4000012, 2, 0); // active-low pins
    m.write(0xa4000014, 2, 0xff);
    m.write(0xa4000018, 2, 0x5000);
    sh4_set_sr(m.cpu, MD | BL | IMASK);
    m.cpu.sleeping = true;
    const auto oldpc = m.cpu.pc;
    const auto oldirq = m.cpu.interrupts;
    auto keyboard = session.fork();
    auto& k = keyboard.machine();
    k.key("AC/ON", "down");
    keyboard.run(10);
    require(k.cpu.sleeping && k.cpu.interrupts == oldirq && k.read(0xa4000004, 1) == 0x80 &&
                k.read(0xa4000004, 2) == 0x8000 && k.read(0xa4000004, 4) == 0x80000000u,
            "PINT is level-pending while masked");
    k.write(0xa4000004, 4, 0);
    require(k.read(0xa4000004, 1) == 0x80, "IRR long clear preserves active level");
    sh4_set_sr(k.cpu, MD | BL);
    keyboard.run(1);
    require(!k.cpu.sleeping && k.cpu.interrupts == oldirq + 1 && k.read(0xa4000000, 4) == 0x700 &&
                k.cpu.pc == k.cpu.vbr + 0x600 && k.cpu.spc == oldpc && (k.cpu.ssr & BL) != 0,
            "SH3 sleep accepts PINT even with BL set and preserves context");
    require(m.cpu.sleeping && m.cpu.interrupts == oldirq && m.read(0xa4000120, 1) == 0xff,
            "PINT and GPIO state are independent across forks");
    k.key("", "release-all");
    keyboard.run(1);
    require(k.read(0xa4000004, 1) == 0, "PINT clears when level is released");
    m.write(0xa4000014, 2, 0);
    m.key("AC/ON", "tap");
    m.run(fx_sh3_boot.model_ips / 2);
    require(m.cpu.sleeping && m.read(0xa4000120, 1) == 0xff && m.cpu.interrupts == oldirq,
            "Disabled PINT and sleeping key tap release");

    // Offline USB control can initialize without pretending a host exists.
    require(m.read(0xa4480018, 1) == 0x10 && m.read(0xa4480048, 1) == 7,
            "SH3 USB register reset state");
    m.write(0xa4480018, 1, 0);
    m.write(0xa4480018, 1, 0xff);
    require(m.read(0xa4480018, 1) == 0x10 && m.read(0xa448001c, 1) == 0,
            "USB FIFO status cannot be cleared or invent host events");
    m.write(0xa4480024, 1, 0x73);
    m.write(0xa4480034, 1, 0xc8);
    m.write(0xa4480040, 1, 4);
    auto usb_config = session.fork();
    require(usb_config.machine().read(0xa4480034, 1) == 0xc8 &&
                usb_config.machine().read(0xa4480040, 1) == 0 &&
                usb_config.machine().read(0xa4480028, 1) == 0,
            "USB configuration survives snapshot, RX FIFO remains empty");
    rejects([&] { m.write(0xa4480000, 2, 0); });
    rejects([&] { m.write(0xa4480100, 4, 6); });
    m.write(0xa4480020, 1, 1);
    require(m.read(0xa448002c, 1) == 1, "EP0 zero-length packet armed while detached");
    m.write(0xa4480024, 1, 1);
    m.write(0xa4480034, 1, 0x10);
    require(m.read(0xa448002c, 1) == 0 && m.usb()->irq(), "FIFO clear and empty IRQ");
    m.write(0xa4480034, 1, 0);

    // Board straps are inputs, not forced values on output pins.
    m.write(0xa4000108, 2, 0xaaaa);
    m.write(0xa4000128, 1, 0);
    require(m.read(0xa4000128, 1) == 0x8c, "Classic board straps");
    m.write(0xa4000108, 2, 0x5555);
    m.write(0xa4000128, 1, 0x34);
    require(m.read(0xa4000128, 1) == 0x34, "Port E output latch");
    Session slim(std::make_unique<Machine>(rom, true, std::nullopt, fx_sh3_slim_boot.id));
    slim.machine().write(0xa4000108, 2, 0xaaaa);
    require(slim.machine().read(0xa4000128, 1) == 0x80, "Slim board straps");
    slim.machine().write(0xa4000100, 2, 0xaaaa);
    slim.machine().write(0xa4000102, 2, 0xaa6a); // B3 drives F6 on Slim
    slim.machine().write(0xa4000122, 1, 0);
    slim.machine().key("F6", "down");
    require(slim.machine().read(0xa4000120, 1) == 0xbf, "Slim named key maps to physical row");
    slim.machine().key("F6", "release-all");
    slim.machine().write(0xa4000102, 2, 0x9aaa);
    slim.machine().key("HELP", "down");
    require(slim.machine().read(0xa4000120, 1) == 0xfb, "Slim Help uses B6/A2");
    slim.machine().key("LIGHT", "down");
    require(slim.machine().read(0xa4000120, 1) == 0xf9, "Slim Light uses B6/A1");
    slim.machine().key("LIGHT", "release-all");
    slim.machine().write(0xa4000102, 2, 0xaa6a);
    slim.machine().key("F6", "down");
    auto slim_fork = slim.fork();
    require(slim_fork.machine().profile.id == fx_sh3_slim_boot.id &&
                slim_fork.machine().read(0xa4000120, 1) == 0xbf,
            "Slim profile and held key survive snapshot");

    // SH7355 USB and board identification are independent of the classic byte bank.
    auto gii_rom = rom;
    std::copy_n("Gy362000\0\0\0\0RENESAS SH735501", 28, gii_rom.begin() + 0x8200);
    require(identify_rom(gii_rom).profile_id == fx_sh3_gii_boot.id, "SH7355 boot candidate");
    std::copy_n("Gy362000\0\0\0\0RENESAS SH733701", 28, gii_rom.begin() + 0x8300);
    require(identify_rom(gii_rom).profile_id == fx_sh3_boot.id, "Ambiguous processor hint");
    Session gii(std::make_unique<Machine>(rom, true, std::nullopt, fx_sh3_gii_boot.id));
    auto& g = gii.machine();
    g.write(0xa4000108, 2, 0xaaaa);
    require(g.read(0xa4000128, 1) == 0x0c, "SH7355 board straps");
    g.write(0xa4000114, 2, 0xffff);
    m.write(0xa4000114, 2, 0xffff);
    require(g.read(0xa4000114, 2) == 0xfff && m.read(0xa4000114, 2) == 0xff,
            "SH7355 and SH7337 port L writable masks");
    g.write(0xa4480000, 2, 0x401);
    g.write(0xa4480100, 4, 0x28);
    g.write(0xa4480022, 2, 0x4000);
    g.write(0xa4480060, 2, 0x100);
    g.write(0xa4480040, 2, 0);
    require(g.read(0xa4480022, 2) == 0x2000 && g.read(0xa4480040, 2) == 0 &&
                g.read(0xa4480004, 2) == 0 && g.read(0xa4480060, 2) == 0,
            "SH7355 offline USB status");
    auto gii_fork = gii.fork();
    gii_fork.machine().write(0xa4480100, 4, 4);
    require(gii_fork.machine().profile.id == fx_sh3_gii_boot.id &&
                gii_fork.machine().read(0xa4480000, 2) == 0x401 &&
                gii_fork.machine().read(0xa4480100, 4) == 4 && g.read(0xa4480100, 4) == 0x28,
            "SH7355 USB register snapshot isolation");
    rejects([&] { g.write(0xa4480000, 2, 0x40); }); // host mode
    rejects([&] { g.write(0xa4480100, 4, 1); });
    rejects([&] { g.write(0xa4480000, 1, 0); });
    require(g.usb() && !g.usb()->attached(), "SH7355 controller present without cable");
    g.write(0xa4480060, 2, 1);
    g.write(0xa4480014, 2, 0x1234);
    g.write(0xa4480022, 2, 0x8000);
    require(g.read(0xa4480022, 2) & 0x8000, "SH7355 FIFO is modeled");
    g.write(0xa4480022, 2, 0x4000);
    require(g.read(0xa4480022, 2) == 0x2000, "SH7355 FIFO clear");
    require(g.read(0xa4480000, 2) == 0x401, "Rejected USB mode preserves register");

    // BCD operates on eight decimal digits and latches the carry/borrow.
    m.write(0xa44c0014, 4, 0x99999999);
    m.write(0xa44c0018, 4, 1);
    m.write(0xa44c0010, 2, 1);
    require(m.read(0xa44c001c, 4) == 0 && m.read(0xa44c0010, 2) == 0x1000, "BCD addition carry");
    auto decimal = session.fork();
    decimal.machine().write(0xa44c0014, 4, 0x12);
    decimal.machine().write(0xa44c0018, 4, 0x34);
    decimal.machine().write(0xa44c0010, 2, 3);
    require(decimal.machine().read(0xa44c001c, 4) == 0x47 && m.read(0xa44c0010, 2) == 0x1000,
            "BCD carry chaining and snapshot independence");
    m.write(0xa44c0014, 4, 0);
    m.write(0xa44c0010, 2, 0);
    require(m.read(0xa44c001c, 4) == 0x99999999 && m.read(0xa44c0010, 2) == 0x1000,
            "BCD subtraction borrow");
    m.write(0xa44c0014, 4, 0x10000000);
    m.write(0xa44c0018, 4, 0);
    m.write(0xa44c0010, 2, 2);
    require(m.read(0xa44c001c, 4) == 0x09999999 && m.read(0xa44c0010, 2) == 0,
            "BCD chained borrow");
    m.write(0xa44c0010, 2, 5);
    require(m.read(0xa44c001c, 4) == 0x10000001, "BCD explicit carry");
    rejects([&] { m.write(0xa44c0010, 2, 8); });
    m.write(0xa44c0014, 4, 0xa);
    rejects([&] { m.write(0xa44c0010, 2, 1); });
    require(m.read(0xa44c001c, 4) == 0x10000001, "Rejected BCD command preserves result");

    // SH3 RTC's periodic flag is independent of CPU interrupt masking.
    Machine rtc(rom, true, std::nullopt, fx_sh3_boot.id);
    rtc.write(0xfffffede, 1, 0x99);
    require(rtc.read(0xfffffede, 1) == 0x19, "RTC PEF cannot be set by software");
    rtc.cpu.vbr = 0x88000000;
    rtc.write(rtc.cpu.vbr + 0x600, 2, 0x0009);
    rtc.write(0xfffffee2, 2, 8);
    sh4_set_sr(rtc.cpu, MD | IMASK);
    rtc.cpu.sleeping = true;
    rtc.run(fx_sh3_boot.model_ips / 256 + 2);
    require(rtc.cpu.sleeping && rtc.cpu.interrupts == 0 && rtc.read(0xfffffede, 1) == 0x99,
            "RTC periodic flag latches while masked");
    sh4_set_sr(rtc.cpu, MD);
    rtc.run(1);
    require(!rtc.cpu.sleeping && rtc.cpu.interrupts == 1 && rtc.read(0xa4000000, 4) == 0x4a0,
            "RTC periodic interrupt wakes SH3 via original vector");
    rtc.write(0xfffffede, 1, 0x19);
    require(rtc.read(0xfffffede, 1) == 0x19, "RTC periodic flag clears");
    std::cout << "SH3 synthetic reset/peripheral/independent snapshot checks passed\n";
}
void probe(const char* path, const char* name, std::string_view digest,
           const MachineProfile& profile) {
    constexpr std::size_t archive_size = 0x250000;
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    require(bool(file) && file.tellg() == std::streamoff(archive_size), "Expected archive prefix");
    std::vector<u8> image(archive_size);
    file.seekg(0);
    require(bool(file.read(reinterpret_cast<char*>(image.data()),
                           static_cast<std::streamsize>(image.size()))),
            "Read archive prefix");
    require(sha256(image) == digest, "Archive identity mismatch");
    u32 sum = 0, expected = 0;
    for (std::size_t i = 0x10000; i < 0x24fff8; ++i)
        sum += image[i];
    for (std::size_t i = 0x24fff8; i < 0x24fffc; ++i)
        expected = (expected << 8) | image[i];
    require(sum == expected, "Original OS checksum");
    image.resize(fx_sh3_boot.flash_bytes, 0xff);
    const bool gii = profile.id == fx_sh3_gii_boot.id;
    require(identify_rom(image).profile_id == profile.id,
            "Original SH3 reset layout and processor candidate");
    rejects([&] { Machine wrong(image); });
    Session session(Machine::open_image(image, true));
    auto& m = session.machine();
    require(m.cpu.pc == fx_sh3_boot.reset_pc, "Original reset entry");
    m.run(25'000'000);
    require(sha256(m.visible_lcd()) ==
                "923ff0a6c2da55fbae27d1b5d7f4f78c293a0d1dd950b676e888f68e6dea46b0",
            "Original storage initialization dialog");
    // Initialize only the disposable archive instance. All actions are native key events.
    auto press = [&](std::string_view key) {
        m.key(key);
        m.run(15'000'000);
    };
    press("F6");
    press("EXE");
    require(sha256(m.visible_lcd()) ==
                "6357177f8bee8b990533d745780e7e3c25a7427670b6d0a3f8a6658a7ba7157e",
            "Original storage-cleared dialog");
    press("MENU");
    require(sha256(m.visible_lcd()) ==
                "e93b627753fc1104e20cf63d43ed00fb29cc27c63456db6f7e16e6d4d6aef665",
            "Original MAIN MENU LCD");
    if (profile.id == fx_sh3_slim_boot.id) {
        auto copy = session.fork();
        auto& guest = copy.machine();
        guest.key("EXE");
        guest.run(15'000'000);
        guest.key("LIGHT");
        guest.run(8'000'000);
        require(guest.slim_backlight(), "Slim OS activated PD5");
        guest.key("LIGHT");
        guest.run(8'000'000);
        require(!guest.slim_backlight(), "Slim OS deactivated PD5");
        guest.key("HELP");
        guest.run(8'000'000);
        require(sha256(guest.visible_lcd()) ==
                    "53f511346a180f334704eb829f436c3d0e059e7630de72934f21d8d2c1f1f33c",
                "Slim OS Help category selector");
    }
    const auto flash = m.flash_image();
    const std::vector<u8> initialized(flash.begin(), flash.end());
    require(m.nor_status()->programs > 0 && m.nor_status()->erases > 0 &&
                !std::ranges::equal(initialized, image) &&
                std::equal(image.begin(), image.begin() + 0x270000, initialized.begin()),
            "Native initialization programs storage without changing firmware");
    for (auto key : {"EXE", "2", "+", "3", "EXE"})
        press(key);
    require(sha256(m.visible_lcd()) ==
                (gii ? "83d3e0aff4d7b5b619af59cca1dd587e9f6f4660a19c9f97cb822e6eb1223422"
                     : "a13de1945f85423a67fe8cf9e9a53de2380ebacdd0044629740d3040222d4aac"),
            "Original RUN-MAT displays 2+3=5");
    for (auto key : {"6", "*", "7", "EXE"})
        press(key);
    require(sha256(m.visible_lcd()) ==
                (gii ? "f5f6698e39382779253c6ea5f03f4a539c9a697fdc7c4119609fc74b2c45a5fa"
                     : "1f0f5d1585d53079b2b77d6932a5b58a24767a914eedc8a4b683b51733f6e34b"),
            "Original RUN-MAT displays 6*7=42");
    for (auto key : {"8", "/", "2", "EXE"})
        press(key);
    require(sha256(m.visible_lcd()) ==
                (gii ? "a44b97429194a0087aa3f9f3379b213c13b780b6c5720f9d7e9a9336e4bde0ef"
                     : "fb1df14044d17bbee78f1651ece38f1e8a56a7a6fed9a807ce3cbe8e3a818fe9"),
            "Original RUN-MAT displays 8/2=4");
    verify_native_scalars(session);
    press("SHIFT");
    press("AC/ON");
    require(!m.lcd_display_enabled() && m.cpu.sleeping &&
                sha256(m.visible_lcd()) ==
                    "5f70bf18a086007016e948b04aed3b82103a36bea41755b6cddfaf10ace3c6ef",
            "Original OFF blanks LCD and enters sleep");
    auto off = session.fork();
    const auto before = off.machine().cpu.cycles - off.machine().cpu.idle;
    off.run(profile.model_ips * 2);
    require(!off.machine().lcd_display_enabled() && off.machine().cpu.sleeping &&
                off.machine().cpu.cycles - off.machine().cpu.idle == before,
            "OFF snapshot remains asleep without executing guest instructions");
    std::cout << name << " OFF executed delta="
              << off.machine().cpu.cycles - off.machine().cpu.idle - before << '\n';
    off.machine().key("2");
    off.run(profile.model_ips);
    require(!off.machine().lcd_display_enabled() && off.machine().cpu.sleeping &&
                m.cpu.cycles == 295'000'000,
            "Ordinary key does not resume OFF; fork independent");
    off.machine().key("AC/ON");
    off.run(15'000'000);
    if (!std::ranges::equal(initialized, off.machine().flash_image())) {
        std::size_t first = initialized.size(), last = 0, changes = 0;
        for (std::size_t i = 0; i < initialized.size(); ++i) {
            if (initialized[i] != off.machine().flash_image()[i]) {
                first = std::min(first, i);
                last = i;
                ++changes;
            }
        }
        std::cout << "OFF/ON flash changes: " << changes << " range 0x" << std::hex << first
                  << "-0x" << last << std::dec << '\n';
    }
    const auto preserves_firmware_and_storage = [&](const Machine& target) {
        const auto after = target.flash_image();
        // Native OFF saves main-memory backup in sector 0x250000. This is not
        // immutable firmware and must not be mistaken for storage corruption.
        return std::equal(initialized.begin(), initialized.begin() + 0x250000, after.begin()) &&
               std::equal(initialized.begin() + 0x260000, initialized.end(),
                          after.begin() + 0x260000);
    };
    require(off.machine().lcd_display_enabled() && !m.lcd_display_enabled() &&
                off.machine().unknown_mmio().empty() && off.machine().cpu.exceptions == 0 &&
                off.machine().cpu.illegal == 0 && preserves_firmware_and_storage(off.machine()),
            "Original AC/ON resumes independent OFF snapshot");
    press("AC/ON");
    require(m.cpu.cycles == 310'000'000 && m.lcd_display_enabled() &&
                sha256(m.visible_lcd()) ==
                    (gii ? "cf74700ea74c676ab504dc10271b580217e7863322e61fd2d358bc1ed69fc029"
                         : "fb1df14044d17bbee78f1651ece38f1e8a56a7a6fed9a807ce3cbe8e3a818fe9"),
            "Original AC/ON resumes RUN-MAT with calculation history");
    require(m.cpu.exceptions == 0 && m.cpu.illegal == 0 && m.unknown_mmio().empty(),
            "Original native session without CPU errors or unknown MMIO");
    require(preserves_firmware_and_storage(m),
            "OFF/ON preserves firmware and storage outside main-memory backup");
    std::cout << name << " reset -> MAIN MENU -> RUN-MAT -> OFF/ON, pc=0x" << std::hex << m.cpu.pc
              << std::dec << " cycles=" << m.cpu.cycles << " writes=" << m.lcd_writes
              << " irq=" << m.cpu.interrupts << " verified 5, 42, 4 and retained history\n";
}
} // namespace
int main(int argc, char** argv) {
    try {
        if (argc == 1) {
            synthetic();
        } else if (argc == 4) {
            probe(argv[1], "fx-9860G",
                  "5a436627962b49f26c96b7c173a11cbf81c67bfd851292c917c99d80383ac6d8", fx_sh3_boot);
            probe(argv[2], "fx-9860GII",
                  "92a4b29d034e1a2c297b092c916d0618f5f5fe772eea912bd20ca8a655165adc",
                  fx_sh3_gii_boot);
            probe(argv[3], "fx-9860G Slim",
                  "bc3a6b05f6f81c83d982972cf151258ce9fd32e9d33bf9042ba8735929ab9074",
                  fx_sh3_slim_boot);
        } else
            throw Fault("Pass zero or three local SH3 archive prefixes");
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
