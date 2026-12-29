#include "emu98/session.hpp"

#include <algorithm>
#include <fstream>
#include <iostream>
#include <numeric>
#include <utility>

using namespace emu98;
namespace {
void require(bool value, const char* message) {
    if (!value)
        throw Fault(message);
}

template <typename F> void rejects(F&& fn) {
    try {
        fn();
    } catch (const Fault&) {
        return;
    }
    throw Fault("Expected snapshot refusal");
}

std::vector<u8> fixture() {
    std::vector<u8> image(gii_sh4a.flash_bytes, u8{0xff});
    std::copy_n("CASIOWIN", 8, image.begin() + 0x10000);
    constexpr std::array<u8, 8> code{0xe0, 2, 0x70, 3, 0xaf, 0xfe, 0, 9};
    std::copy(code.begin(), code.end(), image.begin());
    return image;
}

std::unique_ptr<Machine> make(std::span<const u8> image, bool timed = false) {
    return std::make_unique<Machine>(
        image, false, timed ? std::optional<NorProfile>(NorProfile{}) : std::nullopt);
}

void program(Machine& m, u32 address, u16 value) {
    m.write(0xa0000aaa, 2, 0xaa);
    m.write(0xa0000554, 2, 0x55);
    m.write(0xa0000aaa, 2, 0xa0);
    m.write(address, 2, value);
}

void erase(Machine& m, u32 address) {
    m.write(0xa0000aaa, 2, 0xaa);
    m.write(0xa0000554, 2, 0x55);
    m.write(0xa0000aaa, 2, 0x80);
    m.write(0xa0000aaa, 2, 0xaa);
    m.write(0xa0000554, 2, 0x55);
    m.write(address, 2, 0x30);
}

void reseal(std::vector<u8>& state) {
    // Test hostile structural inputs even when the unkeyed checksum is valid.
    const auto digest = sha256(std::span<const u8>(state).subspan(80));
    std::copy(digest.begin(), digest.end(), state.begin() + 16);
}

u32 le32(std::span<const u8> bytes, std::size_t offset) {
    return u32(bytes[offset]) | (u32(bytes[offset + 1]) << 8) | (u32(bytes[offset + 2]) << 16) |
           (u32(bytes[offset + 3]) << 24);
}

void lcd_pages() {
    const auto image = fixture();
    Session session(make(image));
    auto& m = session.machine();
    constexpr u32 select = 0xb4000000, data = 0xb4010000;
    const auto address = [](Machine& guest, u8 row, u8 page) {
        guest.write(select, 1, 4);
        guest.write(data, 1, row);
        guest.write(data, 1, page);
        guest.write(select, 1, 7);
    };
    address(m, 0xc0, 19);
    m.write(data, 2, 0x5541);
    require(m.lcd[0] == 0x41 && m.lcd[3] == 0, "T6K11 page 19 wraps to 0");
    address(m, 0x80, 0);
    m.write(data, 1, 0x7e);
    require(m.lcd[0] == 0x41, "Icon data aliases visible RAM");
    const auto saved = session.save_snapshot();
    auto fork = session.fork();
    require(le32(saved, 8) == 19 && fork.save_snapshot() == saved,
            "Hidden LCD pages must survive snapshots");
    auto& g = fork.machine();
    address(g, 0x80, 0);
    require(g.read(data, 1) == 0x7e, "Icon flag readback");
    address(g, 0xc0, 19);
    require(g.read(data, 2) == 0x5541, "Display read strobe advances the page");
    g.write(select, 1, 1);
    g.write(data, 1, 0);
    address(g, 0xc0, 0);
    require(g.read(data, 1) == 0x41 && g.read(data, 1) == 0x55, "Page decrement wrap");
    g.write(select, 1, 1);
    g.write(data, 1, 3);
    address(g, 0xff, 0);
    g.write(data, 1, 0x03);
    require(g.read(data, 1) == 0x41, "Row increment wrap");
    g.write(select, 1, 5);
    g.write(data, 1, 63);
    require(g.visible_lcd()[0] == 3 && g.visible_lcd()[16] == 0x41 && g.lcd[0] == 0x41,
            "Z start line changes scanout only");
    g.write(select, 1, 0);
    g.write(data, 1, 11);
    require(g.visible_lcd()[0] == 0xc0, "Segment shift direction");
    g.write(data, 1, 7);
    require(g.visible_lcd()[63 * 16] == 3, "Common scan direction");
    g.write(data, 1, 13);
    require(g.visible_lcd()[0] == 0, "Icon-only mode");
}

void rtc_calendar() {
    const auto image = fixture();
    Session session(make(image));
    auto& m = session.machine();
    constexpr u32 base = 0xa413fec0;
    const auto hz = m.profile.model_ips;
    // A sleeping CPU with interrupts masked lets the RTC advance without a
    // synthetic firmware routine or host wall clock.
    m.cpu.sleeping = true;
    m.cpu.sr = MD | IMASK;
    m.write(base + 0x1e, 1, 0x0a); // RTCEN, RESET, START clear
    require(m.read(base + 0x1e, 1) == 8 && m.read(base, 1) == 0,
            "RTC reset clears oscillator divider and self-clears");
    constexpr std::array<u16, 7> date{0x59, 0x59, 0x23, 3, 0x28, 0x02, 0x2024};
    for (unsigned i = 0; i < date.size(); ++i)
        m.write(base + 2 + i * 2, i == 6 ? 2 : 1, date[i]);
    m.run(hz / 2);
    require(m.read(base, 1) == 64 && m.read(base + 2, 1) == 0x59,
            "Stopped calendar preserves BCD values while oscillator runs");
    const auto stopped = session.save_snapshot();
    require(le32(stopped, 8) == 10, "Configured RTC uses v10 snapshot");
    auto fork = session.fork();
    require(fork.save_snapshot() == stopped, "Stopped RTC snapshot is canonical");
    for (auto* guest : {&session.machine(), &fork.machine()}) {
        guest->write(base + 0x10, 1, 0x80);
        guest->write(base + 0x1c, 1, 9);
        require(!(guest->read(base + 0x1c, 1) & 1), "RTC AF cannot be set by software");
        guest->write(base + 0x1e, 1, 9);
        guest->run(hz / 2);
        require(guest->read(base + 2, 1) == 0 && guest->read(base + 4, 1) == 0 &&
                    guest->read(base + 6, 1) == 0 && guest->read(base + 8, 1) == 4 &&
                    guest->read(base + 0x0a, 1) == 0x29 && guest->read(base + 0x0c, 1) == 2 &&
                    guest->read(base + 0x0e, 2) == 0x2024,
                "RTC midnight carries through leap day and weekday");
        require(guest->read(base + 0x1c, 1) == 0x89, "RTC alarm and carry latch at midnight");
        guest->write(base + 0x1c, 1, 8);
        require(guest->read(base + 0x1c, 1) == 8, "RTC alarm acknowledges by writing zero");
        guest->write(base + 2, 1, 0x42);
        require(guest->read(base + 2, 1) == 0, "Running calendar rejects writes");
        guest->write(base + 0x1e, 1, 0);
        const auto phase = guest->read(base, 1);
        guest->run(hz * 2);
        require(guest->read(base, 1) == phase && guest->read(base + 2, 1) == 0,
                "RTCEN stops both oscillator and calendar");
    }
    require(session.save_snapshot() == fork.save_snapshot(), "RTC snapshot continuation equality");
    m.write(base + 2, 1, 0x42);
    m.write(base + 0x1e, 1, 0x0c); // ADJ, RTCEN, START clear
    require(m.read(base + 2, 1) == 0 && m.read(base + 4, 1) == 1 && m.read(base + 0x1e, 1) == 8,
            "RTC 30-second adjustment rounds up with minute carry");
    std::cout << "PASS programmable RTC calendar, leap carry and v10 snapshot\n";
}

void rtc_events() {
    constexpr u32 base = 0xa413fec0;
    const auto image = fixture();
    {
        Machine m(image);
        const auto hz = m.profile.model_ips;
        m.cpu.sleeping = true;
        m.set_sr(MD | IMASK);
        m.write(base + 0x1e, 1, 0x1b);
        for (unsigned tick = 1; tick <= 256; ++tick) {
            const auto edge = (hz * tick + 255) / 256;
            m.run(edge - m.cpu.cycles - 1);
            require(m.read(base + 0x1e, 1) == 0x19, "RTC PEF not asserted before fractional edge");
            m.run(1);
            require(m.inspect_hardware().rtc_control2 == 0x99, "RTC PEF latched at tick boundary");
            m.write(base + 0x1e, 1, 0x19);
        }
        require(m.read(base + 2, 1) == 1, "256 periodic edges align with one calendar second");
    }
    {
        std::vector<u8> rom(fx_sh3_boot.flash_bytes, 0xff);
        std::copy_n("CASIOWIN", 8, rom.begin() + fx_sh3_boot.signature_offset);
        constexpr std::array<u8, 4> loop{0xaf, 0xfe, 0, 9};
        std::copy(loop.begin(), loop.end(), rom.begin());
        constexpr std::array<u8, 12> literals{0xff, 0xff, 0xff, 0x82, 0xff, 0xff,
                                              0xff, 0xec, 0xff, 0xff, 0xfe, 0xc0};
        std::copy(literals.begin(), literals.end(), rom.begin() + 0x100);
        Machine sh3(rom, true, std::nullopt, fx_sh3_boot.id);
        sh3.cpu.sleeping = true;
        sh3.set_sr(MD | IMASK | BL);
        sh3.cpu.vbr = 0x88000000;
        sh3.write(sh3.cpu.vbr + 0x600, 2, 0x0009);
        sh3.write(0xfffffee2, 2, 8);
        sh3.write(0xfffffedc, 1, 0x10);
        sh3.run(sh3.profile.model_ips + 1);
        require(sh3.cpu.sleeping && sh3.read(0xfffffedc, 1) == 0x90,
                "SH3 RTC carry flag remains pending with IMASK set");
        sh3.set_sr(MD | BL);
        sh3.run(1);
        require(!sh3.cpu.sleeping && sh3.cpu.interrupts == 1 && sh3.read(0xa4000000, 4) == 0x4c0,
                "SH3 RTC carry wakes SLEEP at INTEVT2 0x4c0");
    }
    {
        Machine m(image);
        m.set_sr(MD | BL | IMASK);
        m.cpu.pc = 0x88001000;
        m.write(m.cpu.pc, 4, 0x001b0009); // SLEEP, NOP
        m.write(0xa4080028, 2, 0xa000);
        m.write(base + 0x10, 1, 0x81);
        m.write(base + 0x1c, 1, 0x18);
        m.write(base + 0x1e, 1, 0x69);
        m.run(m.profile.model_ips + 2);
        require(m.cpu.sleeping && !m.cpu.interrupts && m.cpu.pc == 0x88001002,
                "An IRQ masked in SR does not resume SH4A SLEEP");
        m.set_sr(MD | BL);
        m.run(1);
        require(!m.cpu.sleeping && m.cpu.interrupts == 1 && m.read(0xff000028, 4) == 0xa80 &&
                    m.cpu.spc == 0x88001002 && (m.cpu.ssr & BL),
                "Simultaneous RTC events take the alarm first even with BL set");
        m.write(base + 0x1c, 1, 0x98);
        m.cpu.sleeping = true;
        m.run(1);
        require(m.read(0xff000028, 4) == 0xaa0, "RTC periodic precedes carry");
        m.write(base + 0x1e, 1, 0x69);
        m.cpu.sleeping = true;
        m.run(1);
        require(m.read(0xff000028, 4) == 0xac0, "RTC carry remains pending");
    }
    for (bool alarm : {false, true}) {
        Machine m(image);
        m.write(0xa4150020, 4, 0x20); // SH7305 native standby
        const auto hz = m.profile.model_ips;
        m.cpu.sleeping = true;
        m.set_sr(MD);
        m.cpu.vbr = 0x88000000;
        m.write(m.cpu.vbr + 0x600, 4, 0xaffe0009);
        m.write(0xa4080028, 2, 0xa000);
        m.write(0xa40800a8, 1, alarm ? 1 : 4);
        if (alarm)
            m.write(base + 0x10, 1, 0x81);
        m.write(base + 0x1c, 1, alarm ? 8 : 16);
        m.run(hz - 1);
        require(!(m.read(base + 0x1c, 1) & 0x81), "No early RTC status flag");
        auto recovered = SnapshotCodec::load(SnapshotCodec::save(m, image), image);
        for (auto* guest : {&m, recovered.get()}) {
            guest->run(3);
            require(guest->deep_standby() && !guest->cpu.interrupts &&
                        (guest->read(base + 0x1c, 1) & 0x81) == (alarm ? 0x81u : 0x80u),
                    "RTC flags advance independently of IMR10");
            guest->write(0xa40800e8, 1, alarm ? 1 : 4);
            guest->run(4);
            require(!guest->cpu.sleeping && guest->cpu.interrupts == 1 &&
                        guest->read(0xff000028, 4) == (alarm ? 0xa80u : 0xac0u),
                    "Unmasking RTC alarm and carry selects the corresponding event");
            guest->write(base + 0x1c, 1, alarm ? 8 : 16);
            guest->run(2);
            require(!(guest->read(base + 0x1c, 1) & 0x81),
                    "Acknowledged RTC flag stays clear within the same second");
        }
    }
}
void clock_snapshot() {
    const auto image = fixture();
    Session session(make(image));
    auto& m = session.machine();
    m.cpu.sleeping = true;
    m.cpu.sr = MD | IMASK;
    m.write(0xa4150000, 4, 0x0f011113); // staged, no KICK
    const auto staged = session.save_snapshot();
    require(le32(staged, 8) == 12 && session.fork().save_snapshot() == staged,
            "Staged frequency survives snapshot independently of applied rate");
    m.write(0xa4490008, 4, 1000);
    m.write(0xa449000c, 4, 1000);
    m.write(0xa4490004, 1, 1);
    m.run(8);
    const auto count = 1000u - u32(m.cpu.cycles * 7'372'800 / m.profile.model_ips);
    require(m.read(0xa449000c, 4) == count, "Staged rate has not taken effect");
    m.write(0xa4150030, 4, 0x8000);
    m.run(45);
    auto fork = session.fork();
    require(fork.save_snapshot() == session.save_snapshot(), "Gated TMU round trip");
    for (auto* guest : {&session.machine(), &fork.machine()}) {
        require(guest->read(0xa449000c, 4) == count, "Restored TMU remains gated");
        guest->write(0xa4150030, 4, 0);
        const auto first = guest->cpu.cycles * 7'372'800 / guest->profile.model_ips;
        guest->run(8);
        const auto last = guest->cpu.cycles * 7'372'800 / guest->profile.model_ips;
        require(guest->read(0xa449000c, 4) == count - (last - first),
                "Restored TMU resumes at applied rate");
    }
    require(fork.save_snapshot() == session.save_snapshot(),
            "Clock snapshot continuation equality");
    std::cout << "PASS clock gate, staged FRQCR snapshot\n";
}
void dma_snapshot() {
    Session session(make(fixture()));
    auto& m = session.machine();
    Machine::BusTiming timing;
    timing.bus_hz = u32(m.profile.model_ips);
    m.configure_bus(timing);
    m.cpu.sleeping = true;
    constexpr u32 sar = 0xfe008020, dst = 0x88006000;
    m.write(0x88003000, 2, 0x7386);
    m.write(sar, 4, 0x88003000);
    m.write(sar + 4, 4, dst);
    m.write(sar + 8, 4, 2);
    m.write(sar + 12, 4, 0x5401);
    m.write(0xfe008060, 4, 1);
    m.run(5);
    require(m.read(dst, 2) == 0 && m.read(sar + 8, 4) == 2, "DMA waits for read and write beats");
    m.run(1);
    require(m.read(dst, 2) == 0x7300 && m.read(sar + 8, 4) == 1, "DMA count advances one unit");
    auto fork = session.fork();
    m.run(6);
    fork.run(6);
    require(m.read(dst, 2) == 0x7386 && (m.read(sar + 12, 4) & 2) &&
                session.save_snapshot() == fork.save_snapshot(),
            "DMA transfer end survives fork");
}
void hardware_snapshot() {
    Session session(make(fixture()));
    auto& m = session.machine();
    constexpr auto p1 = 0x88000100u, p2 = 0xa8000100u;
    m.write(0xff00001c, 4, 0x105);
    m.write(p1, 4, 0x11223344);
    (void)m.read(p1, 4);
    m.write(p1, 4, 0x88776655);
    require(m.read(p2, 4) == 0x88776655, "SH7305 P2 visibility after P1 stack hit");
    Machine::BusTiming timing;
    timing.coherent_p1_ram = false;
    timing.bus_hz = u32(m.profile.model_ips);
    m.configure_bus(timing);
    m.write(p1, 4, 0x11223344);
    require(m.read(p2, 4) == 0x88776655 && m.read(p1, 4) == 0x11223344, "Copy-back separation");
    m.debug_write_array(p2 + 1, std::array<u8, 1>{0x22});
    require(m.read(p2, 4) == 0x88226655 && m.read(p1, 4) == 0x11223344,
            "Live edit preserves adjacent dirty data");
    m.debug_write_array(p1 + 1, std::array<u8, 1>{0x77});
    require(m.read(p1, 4) == 0x11773344, "Live edit reaches resident alias");
    m.write(p1, 4, 0x11223344);
    m.cpu.r[1] = p1;
    m.cpu.pc = 0x88000400;
    m.write(0xa8000400, 2, 9);
    m.write(0xa8000402, 2, 0x01b3);
    m.write(0xa8000404, 2, 0xaffe);
    m.write(0xa8000406, 2, 9);
    m.set_adc_voltage(2, 1650, 3300);
    m.write(0xa4610088, 2, 0x2042);
    m.set_adc_input(2, 1023);
    m.cpu.dsp.reg[10] = 0x87654321;
    m.run(1);
    require(m.bus_stats().stalls == 18 && m.bus_stats().beats == 16,
            "Cold x16 RAM instruction fill");
    auto fork = session.fork();
    require(fork.save_snapshot() == session.save_snapshot(),
            "Dirty line and pending wait survive fork");
    for (auto* g : {&session.machine(), &fork.machine()}) {
        g->run(18);
        require(g->cpu.pc == 0x88000402 && g->read(p2, 4) == 0x88776655,
                "Wait crosses run boundary");
        g->run(1);
        require(g->read(p2, 4) == 0x11223344 && g->bus_stats().writebacks == 1,
                "OCBWB writes dirty data");
        g->run(10000);
        require(g->read(0xa4610084, 2) == 0x8000 && g->cpu.dsp.reg[10] == 0x87654321,
                "ADC hold and DSP state");
        g->write(0xa4610088, 2, 0x2042);
        g->run(10000);
        require(g->read(0xa4610084, 2) == 0xffc0, "ADC resamples changed analog input");
    }
    require(fork.save_snapshot() == session.save_snapshot(),
            "Deterministic cache and bus continuation");
}
void battery_snapshot() {
    Session session(make(fixture()));
    auto& m = session.machine();
    const auto hz = m.profile.model_ips;
    m.set_battery({Battery::alkaline, 1000000, 1, 1000});
    const auto fresh = m.adc_input(2);
    m.cpu.sleeping = true;
    m.cpu.sr = MD | IMASK;
    m.run(hz * 18 / 10);
    require(m.battery().charge_ppm == 500000 && m.adc_input(2) < fresh,
            "Discharge follows emulated time");
    auto fork = session.fork();
    require(fork.save_snapshot() == session.save_snapshot(), "Battery snapshot round trip");
    const auto half = m.adc_input(2);
    fork.restart();
    auto& other = fork.machine();
    require(other.battery().charge_ppm == 500000 && other.adc_input(2) == half,
            "Reset does not recharge battery");
    other.cpu.sleeping = true;
    other.cpu.sr = MD | IMASK;
    other.run(hz * 2);
    require(!other.battery().charge_ppm && other.adc_input(2) < half && m.adc_input(2) == half,
            "Depletion clamps and remains local");
    other.set_battery({Battery::nimh, 500000, 800, 10});
    require(other.adc_input(2) != half && other.battery().millivolts() == 1265,
            "Distinct NiMH plateau");
    const auto sample = other.adc_input(2);
    other.write(0xa4610088, 2, 0x2042);
    other.set_adc_input(2, 490);
    other.run(10000);
    require(other.read(0xa4610084, 2) == (u32(sample) << 6) && other.adc_input(2) == 490 &&
                other.battery().kind == Battery::manual,
            "Manual override respects sample and hold");
    rejects([&] { other.set_battery({Battery::nimh, 1000001, 800, 10}); });
    rejects([&] { other.set_battery({Battery::alkaline, 500000, 0, 10}); });
    rejects([&] { other.set_battery({3, 500000, 800, 10}); });
}
void idle_adc_snapshot() {
    Session session(make(fixture()));
    auto& m = session.machine();
    constexpr u32 gate = 0xa4150038, standby = 0xa4150020;
    const auto period = m.profile.model_ips / 2;
    m.run(100); // Distinguish CPU and idle time in the serialized deadline.
    m.cpu.sleeping = true;
    m.cpu.sr = MD | IMASK;
    m.write(0xa4080004, 2, 0);
    m.set_adc_input(1, 333);
    m.write(0xa4610088, 2, 0x41);
    m.write(0xa461008c, 2, 0x8000);
    m.write(0xa461008a, 2, 0x1cf);
    m.run(1000);
    m.write(gate, 4, 0x08000000);
    m.run(period);
    auto gated = session.fork();
    require(gated.save_snapshot() == session.save_snapshot(), "Gated idle trigger round trip");
    for (auto* guest : {&m, &gated.machine()}) {
        guest->write(gate, 4, 0);
        guest->write(standby, 4, 0x20);
        guest->run(period);
        require(guest->deep_standby(), "Idle ADC does not wake deep standby");
        guest->write(standby, 4, 0);
        guest->run(2000);
    }
    auto clocked = session.fork();
    for (auto* guest : {&m, &gated.machine(), &clocked.machine()}) {
        guest->run(period - 3001);
        require(guest->read(0xa461008c, 2) == 0x8000 && !guest->read(0xa4610088, 2),
                "Only clocked light sleep advances idle conversion");
        guest->run(1);
        require(guest->read(0xa4610088, 2) == 0x8041 && guest->read(0xa4610082, 2) == (333u << 6),
                "Idle ADC restores channel and remaining ticks");
    }
    require(gated.save_snapshot() == session.save_snapshot() &&
                clocked.save_snapshot() == session.save_snapshot(),
            "Idle ADC continuation equality");
}
void gated_peripheral_snapshot() {
    Session session(make(fixture()));
    auto& m = session.machine();
    m.cpu.sleeping = true;
    m.cpu.sr = MD | IMASK;
    m.write(0xa4610088, 2, 0x2000);
    m.run(1000);
    m.write(0xa4150038, 4, 0x08000000);
    m.write(0xa44a0060, 2, 5);
    m.write(0xa44a0064, 4, 0);
    m.write(0xa44a0068, 4, 1000);
    m.write(0xa44a0000, 2, 0x20);
    m.run(1000);
    m.write(0xa4150030, 4, 0x4000);
    const auto count = m.read(0xa44a0064, 4);
    m.run(20000);
    auto fork = session.fork();
    require(fork.save_snapshot() == session.save_snapshot(), "Gated ADC and delay round trip");
    for (auto* guest : {&session.machine(), &fork.machine()}) {
        require(!(guest->read(0xa4610088, 2) & 0x8000) && guest->read(0xa44a0064, 4) == count &&
                    !(guest->read(0xa44a0060, 2) & 0x8000),
                "Restored peripherals remain gated");
        guest->write(0xa4150038, 4, 0);
        guest->write(0xa4150030, 4, 0);
        guest->run(100000);
        require((guest->read(0xa4610088, 2) & 0x8000) && guest->read(0xa44a0064, 4) == 1000 &&
                    (guest->read(0xa44a0060, 2) & 0x8000),
                "Restored ADC and delay finish after ungating");
    }
    require(fork.save_snapshot() == session.save_snapshot(), "Gated continuation equality");
}
void compatibility() {
    const auto image = fixture();
    Session session(make(image));
    require(session.machine().usb(), "Structurally matching ROM initializes its USB hardware");
    // Exercise a genuinely pre-USB machine state, rather than relabelling a
    // modern USB-containing snapshot as V1.
    session.load_snapshot(SnapshotCodec::save(*make(image), image));
    require(!session.machine().usb(), "Legacy machine state without USB");
    auto& m = session.machine();
    session.run(2);
    m.write(0x88001000, 4, 0x12345678);
    m.write(0xfd800020, 4, 0xcafebabe);
    m.write(0xfe200020, 4, 0x87654321);
    m.write(0xe5000020, 4, 0xabcd9876);
    m.write(0xa44d00d4, 4, 0x1234);
    m.write(0xa44d00c8, 4, 5000);
    m.write(0xa44d00d0, 4, 1);
    m.key("EXE", "down");
    m.key("EXE", "up");
    m.key("2");
    m.key("+");
    program(m, 0xa0270000, 0x1234);
    m.set_breakpoint(0xa0000004);
    m.add_breakpoint(0xa0000008);
    m.write(0xb4000000, 1, 4);
    m.write(0xb4010000, 1, 0xc0);
    m.write(0xb4010000, 1, 0);
    m.write(0xb4000000, 1, 7);
    m.write(0xb4010000, 1, 0x81);
    m.write(0xb4000000, 1, 0);
    m.write(0xb4010000, 1, 0x0e);
    require(!m.lcd_display_enabled() && m.lcd[0] == 0x81 && m.visible_lcd()[0] == 0,
            "LCD disabled with retained controller RAM");
    require(session.flash_modified(), "Dirty virtual flash");
    const auto status = m.status_json();
    const auto saved = session.save_snapshot();
    require(saved.size() < 5 * 1024 * 1024, "Unchanged flash pages must be omitted");
    require(session.save_snapshot() == saved && m.status_json() == status,
            "Snapshot serialization is deterministic and observational");
    Session restored(make(image));
    restored.load_snapshot(saved);
    require(restored.save_snapshot() == saved && restored.flash_modified(), "Canonical restore");
    require(restored.machine().breakpoints() == std::vector<u32>({0xa0000004, 0xa0000008}),
            "Multiple breakpoints round trip");
    require(!restored.machine().lcd_display_enabled() && restored.machine().lcd[0] == 0x81 &&
                restored.machine().visible_lcd()[0] == 0,
            "LCD display control survives snapshot");
    // V1 lacks the V12 clock wrapper and trailing extra-breakpoint sequence.
    require(le32(saved, 8) == 12 && le32(saved, 80) == 2, "Configured timer uses v12 wrapper");
    constexpr std::size_t clock_extension_bytes = 16;
    auto legacy = saved;
    legacy.erase(legacy.begin() + 80, legacy.begin() + 80 + clock_extension_bytes);
    legacy.resize(legacy.size() - 8);
    legacy[8] = 1;
    const auto payload_size = u32(legacy.size() - 80);
    for (unsigned i = 0; i < 4; ++i)
        legacy[12 + i] = u8(payload_size >> (i * 8));
    reseal(legacy);
    Session old(make(image));
    old.load_snapshot(legacy);
    require(old.machine().breakpoints() == std::vector<u32>({0xa0000004}), "V1 compatibility");
    auto fork = restored.fork();
    require(fork.save_snapshot() == saved, "Exact fork");
    require(fork.machine().peek(0x88001000, 4) == 0x12345678 &&
                fork.machine().peek(0xfd800020, 4) == 0xcafebabe &&
                fork.machine().peek(0xfe200020, 4) == 0x87654321 &&
                fork.machine().peek(0xe5000020, 4) == 0xabcd9876 &&
                fork.machine().peek(0xa0270000, 2) == 0x1234,
            "All array memory and delta preserved");
    fork.machine().write(0x88001000, 4, 0x76543210);
    require(restored.machine().peek(0x88001000, 4) == 0x12345678, "Fork isolation");
    session.machine().clear_breakpoint();
    restored.machine().clear_breakpoint();
    for (auto cycles : {1u, 10'000u, 1'200'000u}) {
        session.run(cycles);
        restored.run(cycles);
        require(session.save_snapshot() == restored.save_snapshot(), "Continuation state equality");
    }
    const auto before = restored.save_snapshot();
    auto bad = saved;
    bad.back() ^= 1;
    restored.validate_snapshot(saved);
    rejects([&] { restored.validate_snapshot(bad); });
    require(restored.save_snapshot() == before, "Snapshot preflight preserves the live machine");
    rejects([&] { restored.load_snapshot(bad); });
    bad = saved;
    bad[8] = 4;
    rejects([&] { restored.load_snapshot(bad); });
    bad = saved;
    bad.push_back(0);
    rejects([&] { restored.load_snapshot(bad); });
    rejects([&] { restored.load_snapshot(std::span<const u8>(saved).first(saved.size() - 1)); });
    // Locate the delta count after profile id, ROM digest and timed flag.
    std::size_t offset = 80 + clock_extension_bytes;
    offset += 4 + le32(saved, offset);
    offset += 4 + le32(saved, offset);
    require(saved[offset] == 0, "Compatibility header");
    bad = saved;
    bad[offset] = 2;
    reseal(bad);
    rejects([&] { restored.load_snapshot(bad); });
    ++offset;
    require(le32(saved, offset) == 1, "Exactly one changed page");
    bad = saved;
    std::fill_n(bad.begin() + std::ptrdiff_t(offset), 4, u8{0xff});
    reseal(bad);
    rejects([&] { restored.load_snapshot(bad); });
    bad = saved;
    std::fill_n(bad.begin() + std::ptrdiff_t(offset + 4), 4, u8{0xff});
    reseal(bad);
    rejects([&] { restored.load_snapshot(bad); });
    require(restored.save_snapshot() == before, "Failed loads preserve complete live state");
    auto other = image;
    other.back() = 0;
    Session wrong(make(other));
    rejects([&] { wrong.validate_snapshot(saved); });
    rejects([&] { wrong.load_snapshot(saved); });
    Session usb(make(image, true));
    usb.machine().enable_usb();
    const auto disconnected = usb.save_snapshot();
    require(le32(disconnected, 8) == 3 && usb.fork().save_snapshot() == disconnected,
            "Disconnected USB snapshot");
    usb.load_snapshot(saved);
    require(!usb.machine().usb() && usb.save_snapshot() == saved, "Restore before USB attachment");
    Session attached(make(image, true));
    attached.machine().attach_sd({});
    const auto no_card = attached.save_snapshot();
    require(le32(no_card, 8) == 3 && attached.fork().save_snapshot() == no_card,
            "No-card SD snapshot");
    usb.load_snapshot(no_card);
    require(usb.machine().sd() && usb.machine().sd()->image().empty() &&
                usb.save_snapshot() == no_card,
            "Restore no-card controller into fresh session");
    std::cout << "PASS compatibility snapshot, RAM, timers, keys, LCD, delta, fork and refusals\n";
}

void timed_nor() {
    const auto image = fixture();
    Session session(make(image, true));
    session.run(2);
    auto& m = session.machine();
    // Execute from RAM while NOR array reads return busy status.
    m.write(0x88001000, 2, 0xaffe);
    m.write(0x88001002, 2, 0x0009);
    m.cpu.pc = 0x88001000;
    program(m, 0xa0270000, 0x1357);
    session.run(20);
    require(m.nor_status()->busy, "Pending program");
    const auto first_poll = m.read(0xa0270000, 2);
    (void)first_poll;
    const auto saved = session.save_snapshot();
    auto fork = session.fork();
    require(fork.save_snapshot() == saved &&
                fork.machine().nor_status()->remaining == m.nor_status()->remaining &&
                fork.machine().read(0xa0270000, 2) == m.read(0xa0270000, 2),
            "Pending operation and DQ toggle preserved");
    session.run(100);
    fork.run(100);
    require(session.save_snapshot() == fork.save_snapshot() && m.peek(0xa0270000, 2) == 0x1357,
            "Timed program completion identical");
    erase(m, 0xa0270000);
    session.run(1000);
    auto cut = session.fork();
    auto continued = session.fork();
    cut.restart(CutOutcome::unchanged);
    continued.run(4096);
    session.run(4096);
    require(continued.save_snapshot() == session.save_snapshot() &&
                continued.machine().peek(0xa0270000, 2) == 0xffff &&
                cut.machine().peek(0xa0270000, 2) == 0x1357,
            "Pending erase continuation and independent power cut");
    NorIdentification identification;
    identification.source = "synthetic uniform x16 snapshot fixture";
    identification.cfi.resize(33);
    auto set = [&](unsigned word, u8 value) { identification.cfi[word - 0x10] = value; };
    set(0x10, 'Q');
    set(0x11, 'R');
    set(0x12, 'Y');
    set(0x13, 2);
    set(0x27, 22);
    set(0x28, 1);
    set(0x2c, 1);
    set(0x2d, 63);
    set(0x30, 1);
    identification.autoselect = {{0, u16{1}}, {1, u16{0x1234}}, {2, u16{1}}};
    identification.protected_sectors = {0};
    NorProfile profile;
    profile.program_cycles = 128;
    profile.identification = std::move(identification);
    Session queried(std::make_unique<Machine>(image, true, profile));
    queried.machine().write(0xa00000aa, 2, 0x98);
    auto query_copy = queried.fork();
    require(query_copy.machine().strict_mmio() &&
                query_copy.machine().nor_status()->mode == "cfi" &&
                query_copy.machine().read(0xa0000020, 2) == 'Q' &&
                query_copy.save_snapshot() == queried.save_snapshot(),
            "Explicit CFI profile and query mode preserved");
    std::cout << "PASS timed NOR pending program/erase, polling, power cut and CFI profile\n";
}

void peripherals() {
    const auto image = fixture();
    Session session(make(image, true));
    std::vector<u8> sd_image(SdController::image_size);
    for (unsigned i = 0; i < 2048; ++i)
        sd_image[512 + i] = u8(i * 29 + 7);
    session.machine().attach_sd(sd_image);
    session.machine().enable_usb();
    session.machine().usb_connect(true);
    auto& m = session.machine();
    const auto sd_write = [](Machine& machine, u32 offset, u16 value) {
        machine.write(SdController::base + offset, 2, value);
    };
    const auto sd_read = [](Machine& machine, u32 offset) {
        return machine.read(SdController::base + offset, 2);
    };
    sd_write(m, 0, 55);
    sd_write(m, 0, 41);
    sd_write(m, 4, 0);
    sd_write(m, 6, 1);
    sd_write(m, 0, 7);
    sd_write(m, 0, 55);
    const auto app_pending = session.save_snapshot();
    auto scr_copy = session.fork();
    sd_write(m, 0, 51);
    sd_write(scr_copy.machine(), 0, 51);
    require(sd_read(m, 0x30) == 0x0205 && sd_read(scr_copy.machine(), 0x30) == 0x0205,
            "Restored application-command latch");
    auto scr = session.fork();
    for (unsigned i = 0; i < 3; ++i)
        require(sd_read(m, 0x30) == sd_read(scr.machine(), 0x30), "Partial SCR continuation");
    require(session.save_snapshot() == scr.save_snapshot(), "SCR completion identity");
    session.load_snapshot(app_pending);
    auto& live = session.machine();
    for (u32 i = 0; i < 1100; ++i) {
        sd_write(live, 4, u16(i));
        sd_write(live, 6, 0);
        sd_write(live, 0, 13);
    }
    sd_write(live, 4, 512);
    sd_write(live, 6, 0);
    sd_write(live, 0xa, 3);
    sd_write(live, 0x26, 512);
    sd_write(live, 0, 18);
    // Save at a nonzero media offset and partway through the second sector.
    for (unsigned i = 0; i < 530; i += 2)
        require(sd_read(live, 0x30) == (u32(sd_image[512 + i]) << 8 | sd_image[513 + i]),
                "Initial multiblock read");
    require(live.sd()->sectors_read() == 1, "Partial read counts only complete sectors");
    const auto usb_write = [](Machine& machine, u32 offset, u16 value) {
        machine.write(UsbController::base + offset, 2, value);
    };
    usb_write(live, 0, 0x411);
    usb_write(live, 0x64, 3);
    usb_write(live, 0x68, 0x4312);
    usb_write(live, 0x6a, 0x3c20);
    usb_write(live, 0x6c, 64);
    usb_write(live, 0x2c, 0x103);
    live.write(UsbController::base + 0x1c, 4, 0x12345678);
    const auto saved = session.save_snapshot();
    require(le32(saved, 8) == 3 && saved.size() < 5 * 1024 * 1024,
            "V3 references external SD media instead of embedding it");
    require(session.save_snapshot() == saved, "Peripheral serialization is observational");
    auto fork = session.fork();
    require(fork.save_snapshot() == saved && fork.machine().usb()->attached() &&
                live.sd()->trace().size() == 1024 && fork.machine().sd()->trace().size() == 1024 &&
                live.sd()->trace().front().arg == 77 &&
                fork.machine().sd()->trace().front().arg == 77 &&
                fork.machine().sd()->trace().back().arg == 512,
            "Attached controllers, wrapped command trace and partial FIFO round trip");
    for (unsigned i = 530; i < 1536; i += 2) {
        const auto expected = u32(sd_image[512 + i]) << 8 | sd_image[513 + i];
        require(sd_read(live, 0x30) == expected && sd_read(fork.machine(), 0x30) == expected,
                "Restored multiblock media cursor");
    }
    require((sd_read(live, 0x1c) & 4) && !(sd_read(live, 0x1e) & 0x100),
            "Read completion after restore");
    require(live.sd()->sectors_read() == 3 && fork.machine().sd()->sectors_read() == 3,
            "Completed media sector counts survive snapshot continuation");
    usb_write(live, 0x2e, 0x8000);
    usb_write(fork.machine(), 0x2e, 0x8000);
    require(session.save_snapshot() == fork.save_snapshot(), "USB/SD continuation equality");
    fork.machine().usb_connect(false);
    require(live.usb()->attached() && !fork.machine().usb()->attached(), "Fork cable independence");
    Session fresh(make(image, true));
    const auto pristine = fresh.save_snapshot();
    rejects([&] { fresh.load_snapshot(saved); });
    require(fresh.save_snapshot() == pristine, "Missing SD image refusal is transactional");
    auto wrong = sd_image;
    wrong[0] ^= 1;
    fresh.machine().attach_sd(wrong);
    const auto wrong_state = fresh.save_snapshot();
    rejects([&] { fresh.load_snapshot(saved); });
    require(fresh.save_snapshot() == wrong_state, "Wrong SD image refusal is transactional");
    auto restored = SnapshotCodec::load(saved, image, sd_image);
    require(SnapshotCodec::save(*restored, image) == saved, "Explicit external media restore");
    // SD trace is the final variable-length collection. Corrupt a cursor while
    // keeping a valid checksum, to exercise structural validation rather than SHA.
    auto bad = saved;
    const std::size_t trace_bytes = live.sd()->trace().size() * 7;
    constexpr std::size_t after_pos = 4 + 2 + 2 + 3 + 8 + 4;
    const auto pos = bad.size() - trace_bytes - after_pos - 4;
    std::fill_n(bad.begin() + std::ptrdiff_t(pos), 4, u8{0xff});
    reseal(bad);
    const auto before = session.save_snapshot();
    rejects([&] { session.load_snapshot(bad); });
    require(session.save_snapshot() == before, "Invalid SD cursor refusal preserves live state");
    std::cout << "PASS USB/SD controller snapshots, media identity, FIFO and malformed cursor\n";
}

void writable_sd() {
    const auto image = fixture();
    Session s(make(image, true));
    s.machine().attach_sd(make_sd_image(), true);
    auto w = [](Machine& m, u32 off, u16 value) { m.write(SdController::base + off, 2, value); };
    auto& m = s.machine();
    w(m, 0, 55);
    w(m, 0, 41);
    w(m, 4, 0);
    w(m, 6, 1);
    w(m, 0, 7);
    w(m, 6, 0);
    w(m, 4, 0x2000);
    w(m, 0x26, 512);
    w(m, 0, 24);
    for (unsigned i = 0; i < 57; ++i)
        w(m, 0x30, 0xbeef);
    const auto pending = s.save_snapshot();
    require(le32(pending, 8) == 5, "Writable card uses embedded media snapshot");
    Session restored(make(image, true));
    restored.load_snapshot(pending);
    require(restored.save_snapshot() == pending, "Writable partial sector round trip");
    for (unsigned i = 57; i < 256; ++i) {
        w(m, 0x30, 0x1234);
        w(restored.machine(), 0x30, 0x1234);
    }
    require(s.save_snapshot() == restored.save_snapshot() && m.sd()->modified() &&
                m.sd()->image()[0x2000] == 0xbe && m.sd()->image()[0x2000 + 114] == 0x12,
            "Writable snapshot continuation");
    restored.machine().mark_sd_saved();
    require(m.sd()->modified() && !restored.machine().sd()->modified(), "Fork SD independent");
    std::cout << "PASS writable SD snapshot, partial sector and independent media\n";
}

void sized_media_and_led() {
    auto image = fixture();
    std::copy_n("CASIOABS", 8, image.begin() + 0x338);
    std::copy_n("801A", 4, image.begin() + 0x300);
    image[0x304] = 0;
    image[0x305] = 0x55;
    image[0x337] = 2;
    Session s(make(image));
    s.machine().attach_sd(make_sd_image(16 * 1024 * 1024), true);
    const auto state = s.save_snapshot();
    require(le32(state, 8) == 6, "Sized writable card uses v6 snapshot");
    auto restored = SnapshotCodec::load(state, image);
    require(restored->sd()->image().size() == 16 * 1024 * 1024 && restored->sd()->writable(),
            "Sized writable SD round trip");
    s.machine().write(0xa44c0000, 2, 0xc003);
    s.machine().write(0xa44c0020, 1, 1);
    s.run(1);
    const auto active = s.save_snapshot();
    require(le32(active, 8) == 7, "LED timing uses v7 snapshot");
    auto fork = s.fork();
    require(fork.machine().exam_led_level() == 1 && fork.save_snapshot() == active,
            "LED phase survives snapshot fork");
    fork.machine().cpu.cycles += fork.machine().profile.model_ips / 10;
    require(!fork.machine().exam_led_level() && s.machine().exam_led_level() == 1,
            "Fork has independent LED phase");
    std::cout << "PASS sized SD and LED pulse snapshot\n";
}

void sd_application_commands() {
    Session s(make(fixture()));
    auto& m = s.machine();
    m.attach_sparse_sd(SparseSdImage::formatted(4ull * 1024 * 1024 * 1024), true);
    const auto w = [&](u32 offset, u16 value) { m.write(SdController::base + offset, 2, value); };
    const auto r = [&](u32 offset) { return m.read(SdController::base + offset, 2); };
    const auto command = [&](u16 cmd, u32 arg = 0) {
        w(4, u16(arg));
        w(6, u16(arg >> 16));
        w(0, cmd);
    };
    command(55);
    command(41, 0x40000000);
    command(7, 0x10000);
    const auto app = [&](u16 cmd, u32 arg = 0) {
        command(55, 0x10000);
        require(r(0xc) == 0x920, "Selected card stays in TRAN when acknowledging CMD55");
        command(cmd, arg);
        require(r(0xc) == 0x920, "Card acknowledges supported application command");
    };
    app(6, 2);
    app(13);
    require(m.sd()->busy() && (r(0x1e) & 0x100) && r(0x30) == 0x8000,
            "ACMD13 starts a 4-bit SD Status transfer");
    const auto status = s.save_snapshot();
    auto fork = s.fork();
    require(le32(status, 8) == 18 && fork.save_snapshot() == status,
            "SD Status snapshot retains the partially read FIFO");
    for (unsigned i = 1; i < 32; ++i)
        require(!r(0x30) && !fork.machine().read(SdController::base + 0x30, 2),
                "SD Status unadvertised fields remain zero");
    require(!m.sd()->busy() && (r(0x1c) & 4) && !m.sd()->sectors_read() &&
                s.save_snapshot() == fork.save_snapshot(),
            "64-byte SD Status ends without a media read");
    command(13, 0x10000);
    require(r(0xc) == 0x900 && !m.sd()->busy(), "CMD13 reports only the R1 status");
    app(6, 0);
    app(13);
    require(r(0x30) == 0, "ACMD6 restores the default one-bit bus");
    command(12);

    w(0x26, 512);
    w(0xa, 3);
    command(25, 0x300);
    for (unsigned i = 0; i < 2 * 256 + 1; ++i)
        w(0x30, 0x1234);
    // A legacy V8 card encoded only the FIFO cursor. Remove the V18
    // prefix to exercise restoration at an interrupted multiblock write.
    auto legacy = s.save_snapshot();
    require(le32(legacy, 8) == 18 && le32(legacy, 80) == 8, "V18 wraps the V8 sparse card");
    legacy[8] = 8;
    legacy.erase(legacy.begin() + 80, legacy.begin() + 89);
    for (unsigned i = 0; i < 4; ++i)
        legacy[12 + i] = u8((legacy.size() - 80) >> (8 * i));
    reseal(legacy);
    auto migrated = SnapshotCodec::load(legacy, fixture());
    require(SnapshotCodec::save(*migrated, fixture()) == s.save_snapshot(),
            "Legacy SD cursor restores completed blocks before a partial sector");
    command(12);
    app(22);
    require(r(0x30) == 0, "ACMD22 returns a big-endian count");
    auto counter = s.fork();
    require(r(0x30) == 2 && counter.machine().read(SdController::base + 0x30, 2) == 2 &&
                !m.sd()->busy(),
            "ACMD22 excludes the partial block stopped by CMD12");
    command(24, 0x300);
    for (unsigned i = 0; i < 256; ++i)
        w(0x30, 0x1234);
    app(22);
    require(!r(0x30) && r(0x30) == 1 && m.sd()->sectors_written() == 3,
            "ACMD22 counts only the last write, including unchanged blocks");
    command(24, 0x300);
    w(0x30, 0x1234);
    command(12);
    app(22);
    require(!r(0x30) && !r(0x30), "ACMD22 reports zero after an incomplete single write");
}

void sparse_media() {
    auto image = fixture();
    constexpr u64 size = 32ull * 1024 * 1024 * 1024;
    constexpr u32 sector = u32(size / 512 - 1);
    auto media = SparseSdImage::formatted(size);
    Session s(make(image));
    auto& m = s.machine();
    m.attach_sparse_sd(media, true);
    auto w = [&](u32 offset, u16 v) { m.write(SdController::base + offset, 2, v); };
    w(0, 55);
    w(6, 0x4000);
    w(0, 41);
    w(4, 0);
    w(6, 1);
    w(0, 7);
    w(4, u16(sector & 0xffffu));
    w(6, u16(sector >> 16));
    w(0x26, 512);
    w(0, 24);
    for (unsigned i = 0; i < 57; ++i)
        w(0x30, 0x1234);
    const auto state = s.save_snapshot();
    require(le32(state, 8) == 8 && state.size() < 10 * 1024 * 1024,
            "Sparse snapshot size and schema");
    auto fork = s.fork();
    require(fork.save_snapshot() == state && fork.machine().sd()->busy(),
            "Sparse partial sector restored");
    for (unsigned i = 57; i < 256; ++i) {
        w(0x30, 0xabcd);
        fork.machine().write(SdController::base + 0x30, 2, 0xabcd);
    }
    require(s.save_snapshot() == fork.save_snapshot() && m.sd()->sectors_written() == 1,
            "Sparse partial sector deterministic continuation");
    std::array<u8, 512> data{};
    m.sd()->read_media(size - 512, data);
    require(data[0] == 0x12 && data[113] == 0x34 && data[114] == 0xab && data[511] == 0xcd,
            "High LBA persisted exactly");
    auto restarted = m.cold_restart();
    require(restarted->sd()->modified() && restarted->sd()->capacity() == size &&
                restarted->sd()->media_digest() == m.sd()->media_digest(),
            "Sparse card persists across cold restart");
    Session read_only(make(image));
    read_only.machine().attach_sparse_sd(media);
    const auto readonly_state = read_only.save_snapshot();
    auto restored = SnapshotCodec::load_with_card(readonly_state, image, read_only.machine().sd());
    require(!restored->sd()->writable() && restored->sd()->capacity() == size,
            "External sparse read-only media identity");
    bool rejected = false;
    try {
        (void)SnapshotCodec::load_with_card(readonly_state, image, m.sd());
    } catch (const Fault&) {
        rejected = true;
    }
    require(rejected, "Read-only sparse identity mismatch rejected");
    std::cout << "PASS sparse SD snapshot, high LBA, restart and read-only binding\n";
}

// A structured, checksum-valid synthetic GIII prefix. Never execute it.
std::vector<u8> giii_fixture(char model) {
    std::vector<u8> image(giii_sh4a_research.flash_bytes, u8{0xff});
    std::copy_n("835A", 4, image.begin() + 0x300);
    image[0x302] = u8(model);
    image[0x304] = 0;
    image[0x305] = 0x55;
    image[0x337] = 2;
    std::copy_n("CASIOABS", 8, image.begin() + 0x338);
    std::copy_n("2019.0318.1507", 14, image.begin() + 0xffb0);
    std::copy_n("CASIOWIN", 8, image.begin() + 0x10000);
    std::copy_n("03.50.0000", 10, image.begin() + 0x10020);
    auto sum = [&](unsigned begin, unsigned end) {
        return std::accumulate(image.begin() + begin, image.begin() + end, u32{0});
    };
    auto store = [&](unsigned offset, u32 value) {
        for (unsigned i = 0; i < 4; ++i)
            image[offset + i] = u8(value >> (24 - 8 * i));
    };
    store(0xfffc, sum(0, 0x300) + sum(0x340, 0xffc0));
    store(0x3afff8, sum(0x10000, 0x3afff8));
    return image;
}

void giii_snapshot() {
    using Board = Machine::GiiiResearchBoard;
    const auto french = giii_fixture('5'), us = giii_fixture('8'),
               international = giii_fixture('7');
    for (const auto board : {Board::graph35e2, Board::fx9750giii, Board::fx9860giii}) {
        const auto& image = board == Board::graph35e2    ? french
                            : board == Board::fx9750giii ? us
                                                         : international;
        const auto& other = board == Board::graph35e2 ? us : french;
        Session session(Machine::open_image(image));
        auto& m = session.machine();
        // A board strap is visible on inputs only. Output and peripheral
        // functions must retain their latched values on all three models.
        const auto check_port = [&] {
            const auto ports = m.debug_editable_ports();
            const auto q = std::ranges::find(ports, "PQDR", &EditablePort::name);
            require(q != ports.end() && q->value == 0xf9 && q->pins == m.read(0xa405013a, 1),
                    "PQDR debugger and CPU must see the same inputs and outputs");
        };
        m.write(0xa405011a, 2, 0x2a);
        m.write(0xa405013a, 1, 0xf9);
        require(m.read(0xa405013a, 1) == (0xf8u | m.profile.port_q_inputs), "GIII Q2:0 input mode");
        check_port();
        m.write(0xa405011a, 2, 0x15);
        check_port();
        require(m.read(0xa405013a, 1) == 0xf9u, "GIII Q output latch");
        require(m.read(0xf4000000, 4) == 0 && m.read(0xf4007fe0, 4) == 0,
                "GIII standby cache scan");
        rejects([&] { (void)m.read(0xf4000004, 4); });
        rejects([&] { (void)m.read(0xf4008000, 4); });
        m.write(0xa44c0000, 2, 0xc003);
        m.write(0xa44c0020, 1, 5);
        require(m.exam_led_level() == (board == Board::graph35e2 ? 1u : 0u),
                "Only Graph 35+E II has a physical exam lamp");
        auto command = [](Machine& guest, u8 reg, u8 value) {
            guest.write(0xb4000000, 1, reg);
            guest.write(0xb4010000, 1, value);
        };
        command(m, 0, 0x2c);
        command(m, 8, 0x80);
        command(m, 8, 3);
        command(m, 10, 0xaa);           // Hidden column.
        m.write(0xb4010000, 1, 0x81);   // First visible byte; next cursor is column 5.
        program(m, 0xa0400000, 0x1234); // Pending NOR program in the 8 MiB array.
        const auto state = session.save_snapshot();
        require(le32(state, 8) == 16 && le32(state, 80) == 14, "GIII timing wraps v14");
        auto fork = session.fork();
        require(fork.save_snapshot() == state, "GIII snapshot canonical round trip");
        require(fork.machine().exam_led_level() == m.exam_led_level(),
                "Preserve GIII exam lamp across a snapshot");
        require(fork.machine().profile.port_q_inputs == m.profile.port_q_inputs &&
                    fork.machine().visible_lcd()[0] == 0x81 && fork.machine().nor_status()->busy,
                "GIII board, visible LCD, pending NOR restored");
        for (auto* guest : {&m, &fork.machine()}) {
            guest->write(0xb4010000, 1, 0x42);
            require(guest->visible_lcd()[1] == 0x42, "ML9801A cursor restored");
            command(*guest, 1, 0x33);
            require(!guest->lcd_display_enabled() && guest->lcd[0] == 0x81,
                    "ML9801A standby preserves RAM");
            command(*guest, 1, 0x35);
            require(guest->lcd_display_enabled(), "ML9801A wake restores output");
            guest->write(0xa44c0020, 1, 4);
            require(!guest->exam_led_level(), "GIII lamp clock gate closes");
            command(*guest, 8, 0x80);
            command(*guest, 8, 3);
            guest->write(0xb4000000, 1, 10);
            require(guest->read(0xb4010000, 1) == 0xaa, "ML9801A hidden RAM restored");
            command(*guest, 0, 0);
            require(!guest->lcd_display_enabled() && guest->lcd[0] == 0x81,
                    "ML9801A display control preserves raw RAM");
        }
        require(session.save_snapshot() == fork.save_snapshot(), "GIII deterministic continuation");
        rejects([&] { (void)SnapshotCodec::load(state, other); });
        auto invalid = state;
        invalid[88] = u8(board == Board::fx9750giii ? Board::fx9860giii : Board::fx9750giii);
        reseal(invalid);
        rejects([&] { session.load_snapshot(invalid); });
        invalid[88] = 0xff; // Versioned board tag, despite valid payload digest.
        reseal(invalid);
        rejects([&] { session.load_snapshot(invalid); });
        session.load_snapshot(state);
        require(session.save_snapshot() == state, "GIII restore rewinds controller and NOR");
    }
    for (const auto value : {u8{0}, u8{2}, u8{6}}) {
        Session calibrated(Machine::open_giii_research(international, Board::fx9860giii, value));
        const auto state = calibrated.save_snapshot();
        require(le32(state, 8) == 16 && le32(state, 80) == 15,
                "Non-default calibration uses v15 inside v16");
        auto fork = calibrated.fork();
        fork.restart();
        require(fork.machine().profile.port_q_inputs == value, "GIII calibrated restart");
        require(fork.save_snapshot() == state, "GIII calibrated canonical snapshot");
        auto invalid = state;
        invalid[92 + 16 + Ml9801a::rows * Ml9801a::columns] = 7;
        reseal(invalid);
        rejects([&] { calibrated.load_snapshot(invalid); });
        rejects([&] { (void)SnapshotCodec::load(state, us); });
    }
    rejects([&] { (void)Machine::open_giii_research(international, {}, u8{1}); });
    rejects([&] { (void)Machine::open_giii_research(french, {}, u8{4}); });
    std::cout << "PASS GIII snapshot board identity, hidden LCD, cursor and pending NOR\n";
}

void native(const char* path) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    require(file && file.tellg() == gii_sh4a.flash_bytes, "Expected owned 4 MiB ROM");
    std::vector<u8> image(gii_sh4a.flash_bytes);
    file.seekg(0);
    require(bool(file.read(reinterpret_cast<char*>(image.data()), std::streamsize(image.size()))),
            "ROM read failed");
    require(sha256(image) == "d1b3380c6b6df5952646df3e96861dd76f361e8eea36a16d5c2a0c5465cdd9ac",
            "Wrong private ROM baseline");
    Session session(make(image));
    session.run(40'000'000);
    require(sha256(session.machine().lcd) ==
                "1b22de68af3abd7b9efad88ed68104c18c0eeff2db06aeb63495e5318e4c1133",
            "Original menu with a full battery");
    {
        // The old pixel fixture captured a one-bar battery. Verify it as
        // a separate ADC setting rather than dropping the frame check.
        Machine low(image);
        low.set_adc_input(low.profile.battery_channel, 470);
        low.run(40'000'000);
        require(sha256(low.lcd) ==
                    "6f2ff20f393a3e2914a94b433a64e56b7f1e9ac7c397c959a45038b35dad2c77",
                "Original menu with one battery bar");
    }
    const auto menu = session.save_snapshot();
    session.machine().key("EXE");
    session.run(1'000'000);
    auto fork = session.fork();
    for (auto cycles : {11'000'000u, 12'000'000u}) {
        session.run(cycles);
        fork.run(cycles);
        require(session.save_snapshot() == fork.save_snapshot(), "Native queued key continuation");
    }
    session.load_snapshot(menu);
    auto calc = session.fork();
    for (const auto* key : {"EXE", "2", "+", "3", "EXE"}) {
        session.machine().key(key);
        calc.machine().key(key);
        session.run(12'000'000);
        calc.run(12'000'000);
        require(session.save_snapshot() == calc.save_snapshot(), "Native continuation equality");
    }
    require(sha256(calc.machine().lcd) ==
                "7e8f86f0e8727b107f12d44c5b40e8313344c2166618db06ced7e6b53d0b9998",
            "Native calculation frame");
    session.load_snapshot(menu);
    const std::array<StorageFile, 1> files{{{"E98STATE.G1L", std::vector<u8>(777, u8{0x35})}}};
    session.import_storage(files);
    require(session.flash_modified() && session.baseline_digest() == sha256(image),
            "Staged import preserves original baseline identity");
    session.run(40'000'000);
    const auto modified = session.save_snapshot();
    Session fresh(make(image));
    fresh.load_snapshot(modified);
    require(fresh.save_snapshot() == modified && fresh.flash_modified(), "Imported file delta");
    require(std::equal(fresh.machine().flash_image().begin(), fresh.machine().flash_image().end(),
                       session.machine().flash_image().begin()),
            "Imported flash restored byte-for-byte");
    session.load_snapshot(menu);
    require(!session.flash_modified() && session.save_snapshot() == menu,
            "Rewind before import restores original flash and machine state");
    std::cout << "PASS original OS snapshot, input continuation, calculator result and Protocol 7 "
                 "delta\n";
}
} // namespace

int main(int argc, char** argv) {
    try {
        if (argc == 2)
            native(argv[1]);
        else if (argc == 1) {
            compatibility();
            lcd_pages();
            rtc_calendar();
            rtc_events();
            clock_snapshot();
            dma_snapshot();
            hardware_snapshot();
            gated_peripheral_snapshot();
            battery_snapshot();
            idle_adc_snapshot();
            timed_nor();
            peripherals();
            writable_sd();
            sized_media_and_led();
            sd_application_commands();
            sparse_media();
            giii_snapshot();
        } else
            throw Fault("Usage: emu98-snapshot-tests [owned-flash.bin]");
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
