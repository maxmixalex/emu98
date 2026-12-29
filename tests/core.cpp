#include "emu98/machine.hpp"
#include <iostream>
#include <algorithm>
using namespace emu98;
void expect(bool v, const char* s) {
    if (!v)
        throw std::runtime_error(s);
}
static void peripheral_loop(Machine& m) {
    m.cpu.pc = 0x88001000;
    m.cpu.vbr = 0x88002000;
    m.cpu.sr = MD | IMASK;
    m.write(0x88001000, 2, 0xaffe);
    m.write(0x88001002, 2, 0x0009);
    m.write(0x88002600, 2, 0xaffe);
    m.write(0x88002602, 2, 0x0009);
    for (unsigned i = 0; i < 12; ++i)
        m.write(0xa4080000 + 4 * i, 2, 0);
}
static void ml9801a_semantics() {
    Ml9801a dev;
    std::array<u8, 1024> frame{};
    auto command = [&](u8 reg, u8 value) {
        dev.select(reg);
        return dev.write(value, frame);
    };
    const auto select_cell = [&](u8 row, u8 column) {
        command(8, u8(0x80 | row));
        command(8, column);
        dev.select(10);
    };
    expect(!dev.preview_enabled(), "ML9801A has no observed active mode at reset");
    expect(command(2, 13).visible_changed && dev.contrast_offset() == -1 &&
               !command(2, 13).visible_changed && command(2, 14).visible_changed &&
               dev.contrast_offset() == 0,
           "ML9801A contrast changes independently of RAM");
    command(0, 0x2c);
    expect(dev.preview_enabled() && dev.read_data() == 0x2c, "ML9801A retains full control byte");
    select_cell(0, 3);
    auto effect = dev.write(0xaa, frame);
    expect(effect.data && !effect.visible_changed && frame[0] == 0, "Hidden column isolated");
    effect = dev.write(0x81, frame);
    expect(effect.data && effect.visible_changed && frame[0] == 0x81, "Column 4 is first visible");
    select_cell(0, 19);
    dev.write(0x42, frame);
    dev.write(0xbb, frame);
    expect(frame[15] == 0x42 && frame[0] == 0x81 && frame[16] == 0, "Right guard column isolated");
    select_cell(64, 4);
    dev.write(0xcc, frame);
    expect(frame[0] == 0x81, "Row 64 is hidden, not aliased to row 0");
    select_cell(64, 4);
    expect(dev.read_data() == 0xcc, "Hidden controller memory retained");
    select_cell(0, 3);
    expect(dev.read_data() == 0xaa, "Hidden column retained");
    select_cell(63, 4);
    for (unsigned i = 0; i < 16; ++i)
        dev.write(u8(i + 1), frame);
    expect(frame[63 * 16] == 1 && frame.back() == 16, "Complete GIII visible row burst");
    select_cell(1, 4);
    command(7, 0xff);
    expect(frame[16] == 0, "Predecessor data register is not GIII pixel memory");
    select_cell(65, 4);
    expect(!dev.write(0xff, frame).modeled && frame[16] == 0, "Unqualified row does not wrap");
    command(0, 0x00);
    expect(!dev.preview_enabled() && frame[0] == 0x81, "Unqualified display mode retains pixels");
}
static void bsc_cmod_semantics(const std::vector<u8>& rom) {
    Machine m(rom, true);
    const auto mode = [&]() {
        const auto hw = m.inspect_hardware();
        for (const auto& p : hw.latched_ports)
            if (p.address == 0xfec15000)
                return p.value;
        return u32(0xffffffffu);
    };
    m.write(0xfec15040, 2, 0x1234);
    expect(mode() == 0x40, "SDMR CL2 mode encoded in address");
    m.write(0xfec15060, 2, 0xabcd);
    expect(mode() == 0x60, "SDMR CL3 mode encoded in address");
    bool rejected = false;
    try {
        m.write(0xfec15040, 1, 0x99);
    } catch (const std::exception&) {
        rejected = true;
    }
    expect(rejected && mode() == 0x60, "Unsupported SDMR access width");
    rejected = false;
    try {
        (void)m.read(0xfec15060, 2);
    } catch (const std::exception&) {
        rejected = true;
    }
    expect(rejected, "SDMR command is not a readable register");

    m.write(0xa44c0000, 2, 0xc003);
    m.write(0xa44c0020, 1, 1);
    expect(m.read(0xa44c0000, 2) == 0xc003 && m.read(0xa44c0020, 1) == 1,
           "Cmod exists independent of the exam LED board");
    expect(m.exam_led_level() == 0, "Generic board has no exam LED output");
    m.write(0xa44c0004, 2, 0xc000);
    m.write(0xa44c0006, 1, 0x20);
    expect(m.read(0xa44c0004, 2) == 0xc000 && m.read(0xa44c0006, 1) == 0x20,
           "Observed Cmod control latch widths");
}
static void peripheral_semantics(const std::vector<u8>& rom) {
    for (unsigned mode = 0; mode < 3; ++mode) {
        Machine m(rom, true);
        peripheral_loop(m);
        m.write(0xa4080000, 2, mode == 2 ? 0x1000 : 0x9000);
        if (mode == 0)
            m.write(0xa4080090, 1, 0x10);
        m.write(0xa4490008, 4, 1000000);
        m.write(0xa449000c, 4, 0);
        m.write(0xa4490010, 2, 0x20);
        m.write(0xa4490004, 1, 1);
        m.run(20);
        expect(m.read(0xa4490010, 2) & 0x100, "TMU latches masked underflow");
        if (mode == 0)
            m.write(0xa40800d0, 1, 0x10);
        else if (mode == 1)
            m.write(0xa4490010, 2, 0x20);
        else
            m.write(0xa4080000, 2, 0x9000);
        m.cpu.sr = MD | (mode == 2 ? 0x50u : 0u);
        m.run(20);
        expect(m.cpu.interrupts == (mode == 1 ? 0u : 1u),
               "TMU request follows flag, mask and current priority");
    }
    {
        Machine m(rom, true);
        peripheral_loop(m);
        m.write(0xa4490008, 4, 19);
        m.write(0xa449000c, 4, 0);
        m.write(0xa4490004, 1, 1);
        m.run(24);
        const auto counter = m.read(0xa449000c, 4);
        m.write(0xa4490008, 4, 31);
        expect(m.read(0xa449000c, 4) == counter, "TMU reload preserves live counter");
        m.write(0xa4610088, 2, 0x40);
        m.write(0xa461008a, 2, 3);
        expect(m.read(0xa4610088, 2) == 0x40 && m.read(0xa461008a, 2) == 3,
               "ADC registers have independent storage");
        m.write(0xa4050ffc, 4, 0x12345678);
        expect(m.read(0xa4050ffc, 4) == 0x12345678 &&
                   m.shadow_mmio().at(0xa4050ffc) == std::array<u64, 2>{1, 1},
               "Compatibility shadow MMIO is observable");
        m.write(0xa4490ffc, 4, 0x1234);
        expect(m.read(0xa4490ffc, 4) == 0x1234 &&
                   m.shadow_mmio().at(0xa4490ffc) == std::array<u64, 2>{1, 1},
               "Unmodeled timer offsets are observable");
        bool rejected = false;
        try {
            (void)m.read(0xa4130000, 4);
        } catch (const Fault&) {
            rejected = true;
        }
        expect(rejected && m.unknown_mmio().contains(0xa4130000),
               "Unmodeled RTC-block address is not a synthetic counter");
        m.write(0xa4050162, 1, 2);
        expect(!(m.read(0xa4050162, 1) & 2u), "Absent USB cable does not alias GPIO latch");
    }
    {
        Machine m(rom, true);
        peripheral_loop(m);
        constexpr u32 sar = 0xfe008020, dar = sar + 4, count = sar + 8, chcr = sar + 12;
        constexpr u32 dmaor = 0xfe008060;
        m.write(0x88003000, 1, 0x73);
        m.write(0x88003001, 1, 0x86);
        m.write(sar, 4, 0x88003000);
        m.write(dar, 4, 0x88004000);
        m.write(count, 4, 2);
        m.write(chcr, 4, 0x5401);
        expect(m.read(0x88004000, 2) == 0 && m.read(count, 4) == 2 && !(m.read(chcr, 4) & 2u),
               "DMA does not transfer with DME clear");
        m.write(dmaor, 4, 1);
        expect(m.read(0x88004000, 2) == 0x7386 && m.read(sar, 4) == 0x88003002 &&
                   m.read(dar, 4) == 0x88004002 && m.read(count, 4) == 0 && (m.read(chcr, 4) & 2u),
               "DMA updates address, remaining count and completion");
        m.write(chcr, 4, 0);
        m.write(chcr, 4, 2);
        expect(!(m.read(chcr, 4) & 2u), "DMA TE cannot be set by software");
        m.write(count, 4, 1);
        m.write(chcr, 4, 0x5001);
        expect(m.read(count, 4) == 1, "DMA waits for an unmodeled external request");
        m.write(0xa4080010, 2, 0xa000);
        m.write(0xa40800c4, 1, 3);
        for (u32 offset : {0x10u, 0u}) {
            m.write(chcr + offset, 4, 0);
            m.write(sar + offset, 4, 0x88003000);
            m.write(dar + offset, 4, 0x88004000 + offset);
            m.write(count + offset, 4, 1);
            m.write(chcr + offset, 4, 0x5405);
        }
        m.set_sr(MD);
        m.run(2);
        expect(m.cpu.interrupts == 1 && m.read(0xff000028, 4) == 0x800,
               "DMA channel 0 wins simultaneous completion, regardless of request order");
        m.write(chcr, 4, 0);
        m.set_sr(MD);
        m.run(2);
        expect(m.cpu.interrupts == 2 && m.read(0xff000028, 4) == 0x820,
               "DMA channel 1 stays pending");
    }
    {
        Machine m(rom, true);
        peripheral_loop(m);
        // KEYSC and DMA4/5 have separate priority fields in IPRF.
        m.write(0xa4080014, 2, 0x9900);
        m.write(0xa40800d4, 1, 0xb0);
        m.write(0xa44b000c, 2, 0x8000);
        m.write(0xa44b0010, 2, 0x800);
        m.write(0xa44b0014, 2, 0x0200);
        m.run(20);
        m.write(0xfe008060, 4, 1);
        for (u32 base : {0xfe008080u, 0xfe008070u}) {
            m.write(base, 4, 0x88003000);
            m.write(base + 4, 4, 0x88004000);
            m.write(base + 8, 4, 1);
            m.write(base + 12, 4, 0x5405);
        }
        const auto next_event = [&] {
            m.set_sr(MD);
            m.run(2);
            return m.read(0xff000028, 4);
        };
        expect(next_event() == 0xbe0, "Equal-priority KEYSC stays ahead of DMA4 and DMA5");
        m.write(0xa44b0014, 2, 0);
        expect(next_event() == 0xb80, "DMA4 precedes DMA5 even if DMA5 completed first");
        m.write(0xfe00807c, 4, 0);
        expect(next_event() == 0xba0, "DMA5 remains pending after KEYSC and DMA4");
    }
}
static void clock_semantics(const std::vector<u8>& rom) {
    constexpr u32 frqcr = 0xa4150000, mstp = 0xa4150030;
    constexpr u32 tstr = 0xa4490004, tcnt = 0xa449000c, tcor = 0xa4490008;
    constexpr u32 etstr = 0xa44d00d0, etcnt = 0xa44d00d8, etcor = 0xa44d00d4;
    Machine m(rom, true);
    peripheral_loop(m);
    m.cpu.sleeping = true;
    m.run(m.profile.model_ips);
    expect(m.read(etstr, 1) == 0 && m.read(etcnt, 4) == 0 && m.read(0xa44d00c8, 4) == 0,
           "An unconfigured ETMU5 is not a synthetic running clock");
    m.write(etcor, 4, 0xffffffffu);
    m.write(etcnt, 4, 0xffffffffu);
    m.write(etstr, 1, 1);
    const auto count = m.read(etcnt, 4);
    m.run(m.profile.model_ips);
    expect(count - m.read(etcnt, 4) == 32768 && m.read(0xa44d00c8, 4) == m.read(etcnt, 4),
           "ETMU5 ticks exactly 32768 times per virtual second and alias agrees");
    m.write(tcor, 4, 0xffffffffu);
    m.write(tcnt, 4, 0xffffffffu);
    m.write(tstr, 1, 1);
    const auto tmu_start = m.read(tcnt, 4);
    m.run(m.profile.model_ips);
    expect(tmu_start - m.read(tcnt, 4) == 7'372'800u, "TMU fractional clock is exact per second");
    m.write(tstr, 1, 0);
    m.write(tcor, 4, 1000);
    m.write(tcnt, 4, 1000);
    m.write(tstr, 1, 1);
    const auto tick = [&](u64 rate) { return m.cpu.cycles * rate / m.profile.model_ips; };
    auto phase = tick(7'372'800);
    m.run(8);
    auto expected = 1000u - u32(tick(7'372'800) - phase);
    expect(m.read(tcnt, 4) == expected, "TMU nominal divider");
    m.write(frqcr, 4, 0x0f011113);
    phase = tick(7'372'800);
    m.run(8);
    expected -= u32(tick(7'372'800) - phase);
    expect(m.read(tcnt, 4) == expected, "FRQCR changes wait for KICK");
    m.write(frqcr, 4, 0x8f011113);
    phase = tick(3'686'400);
    m.run(8);
    expected -= u32(tick(3'686'400) - phase);
    expect(m.read(tcnt, 4) == expected && !(m.read(frqcr, 4) & 0x80000000u),
           "FRQCR KICK applies new peripheral divider without losing count");
    m.write(mstp, 4, 0x8000);
    m.run(64);
    expect(m.read(tcnt, 4) == expected && m.read(tstr, 1) == 1,
           "Module stop freezes TMU independently of TSTR");
    m.write(mstp, 4, 0);
    phase = tick(3'686'400);
    m.run(8);
    expected -= u32(tick(3'686'400) - phase);
    expect(m.read(tcnt, 4) == expected, "TMU resumes after clock gate opens");
    m.write(tstr, 1, 0);
    m.write(mstp, 4, 0x8000);
    m.write(tstr, 1, 1);
    m.run(64);
    expect(m.read(tcnt, 4) == expected, "TSTR written while gated cannot advance the counter");
    m.write(tstr, 1, 0);
    m.write(mstp, 4, 0);
    m.run(64);
    expect(m.read(tcnt, 4) == expected, "Stopped TSTR remains stopped after ungate");
}
static void delay_semantics(const std::vector<u8>& rom) {
    Machine m(rom, true);
    peripheral_loop(m);
    constexpr u32 base = 0xa44a0000, gate = 0xa4150030;
    expect(m.read(base + 0x60, 2) == 0, "Unstarted delay is not complete");
    m.write(base + 0x60, 2, 0x8005);
    expect(m.read(base + 0x60, 2) == 5, "Software cannot set match flag");
    m.write(base + 0x64, 4, 0);
    m.write(base + 0x68, 4, 100);
    m.write(base, 2, 0x20);
    expect(m.read(base + 0x60, 2) == 0x2005, "Delay busy while counting");
    m.run(1000);
    const auto count = m.read(base + 0x64, 4);
    expect(count == 30 && !(m.read(base + 0x60, 2) & 0x8000u), "Delay advances at nominal clock");
    m.write(gate, 4, 0x4000);
    m.run(10000);
    expect(m.read(base + 0x64, 4) == count && !(m.read(base + 0x60, 2) & 0xa000u),
           "Module stop freezes delay counter");
    m.write(gate, 4, 0);
    m.run(3000);
    expect(m.read(base + 0x64, 4) == 100 && m.read(base + 0x60, 2) == 0x8005,
           "Delay completes on compare match after resuming");
    m.write(base, 2, 0);
    m.write(base + 0x60, 2, 5);
    expect(m.read(base + 0x60, 2) == 5, "Match flag clears without a new completion");
}
static void bus_waits(const std::vector<u8>& rom) {
    Machine m(rom, true);
    Machine::BusTiming bus;
    bus.bus_hz = u32(m.profile.model_ips);
    m.configure_bus(bus);
    m.write(0xfec10024, 4, 0x05c0);
    m.write(0xfec1002c, 4, 0x24d0);
    m.cpu.pc = 0x88002000;
    m.write(m.cpu.pc, 2, 0x6011);
    m.write(m.cpu.pc + 2, 2, 0x6011);
    m.cpu.r[1] = 0xa0000000;
    m.step();
    expect(m.bus_stats().stalls == 6 + 19 && m.cpu.cycles == 26, "BSC RAM and flash beat delays");
    m.write(0xfec10024, 4, 0);
    m.step();
    expect(m.bus_stats().stalls == 25 + 6 + 1 && m.cpu.cycles == 34,
           "Changed CS0 wait takes effect");
    m.write(0xa4080004, 2, 0);
    m.write(0xa461008c, 2, 0x8000);
    m.write(m.cpu.pc, 2, 0x001b); // SLEEP has six outstanding fetch waits.
    m.step();
    expect(m.cpu.sleeping && !m.cpu.idle && m.cpu.cycles == 41, "SLEEP fetch waits precede idle");
    m.run(m.profile.model_ips / 2 - 1);
    expect(m.read(0xa461008c, 2) == 0x8000, "SLEEP fetch waits cannot advance idle ADC");
    m.step();
    expect(m.read(0xa4610088, 2) == 0x8000, "Single-step finishes idle ADC");
}
static void key_ownership(const std::vector<u8>& rom) {
    Machine m(rom, true);
    peripheral_loop(m);
    m.cpu.sleeping = true;
    const auto held = [&] { return (m.read(0xa44b0000, 2) & (1 << 10)) != 0; };
    const auto scan = m.profile.model_ips / 33;
    m.key("EXE", "down");
    m.run(2 * scan);
    m.key("EXE", "down");
    m.key("EXE", "up");
    m.key("EXE", "up");
    expect(held(), "Redundant key-up cancelled hardware hold time");
    m.key("EXE");
    m.run(2 * scan);
    expect(held(), "Deferred release interrupted another tap");
    m.run(2 * scan);
    expect(!held(), "Duplicate down extended release or tap did not expire");
    m.key("", "release-all");
    m.key("EXE");
    m.run(20);
    expect(held(), "Reset left the next tap behind an old inter-key delay");
    m.key("EXE", "down");
    m.run(4 * scan);
    expect(held(), "Tap completion released a physical hold");
    m.key("EXE", "up");
    expect(!held(), "Duplicate hold extended release");
}

static void adc_gate(const std::vector<u8>& rom) {
    Machine m(rom, true);
    peripheral_loop(m);
    constexpr u32 gate = 0xa4150038, stop = 0x08000000, status = 0xa4610088;
    const auto length = m.profile.model_ips / 10000;
    m.write(gate, 4, stop);
    m.write(status, 2, 0x2000);
    m.run(length * 2);
    expect(!(m.read(status, 2) & 0x8000), "Gated ADC cannot finish");
    m.write(gate, 4, 0);
    m.run(length / 2);
    m.write(gate, 4, stop);
    m.run(length * 3);
    expect(!(m.read(status, 2) & 0x8000), "ADC partial conversion freezes");
    m.write(gate, 4, 0);
    m.run(length / 2 + 1);
    expect(m.read(status, 2) & 0x8000, "ADC conversion resumes with remaining time");
}
static void adc_idle(const std::vector<u8>& rom) {
    Machine m(rom, true);
    peripheral_loop(m);
    constexpr u32 ch2 = 0xa4610084, csr = 0xa4610088, cr = 0xa461008a, tr = 0xa461008c;
    const auto software = m.profile.model_ips / 10000;
    const auto idle = m.profile.model_ips / 2;
    m.set_adc_input(2, 567);
    m.write(csr, 2, 0x6042);
    m.run(software);
    expect(m.read(csr, 2) == 0xc042, "Software ADC completes while CPU runs");
    m.write(csr, 2, 0x42);
    expect(m.read(ch2, 2) == 0x8dc0 && m.read(csr, 2) == 0x42 && !m.read(cr, 2) && !m.read(tr, 2),
           "GII SD software sample after acknowledgment");
    auto arm = [&] {
        m.write(cr, 2, m.read(cr, 2) & ~0x2000u);
        m.write(tr, 2, 0);
        m.write(csr, 2, 0x42);
        m.write(tr, 2, 0x8000);
        m.write(cr, 2, 0x1cf);
    };
    auto pending = [&] {
        for (u32 offset : {0u, 0x10u})
            expect(!m.read(ch2 + offset, 2) && !m.read(csr + offset, 2) &&
                       m.read(cr + offset, 2) == 0x1cf && m.read(tr + offset, 2) == 0x8000,
                   "GII SD GetKey idle trigger hides stale sample and control");
    };
    arm();
    pending();
    m.cpu.sleeping = true;
    m.run(idle - 1);
    m.cpu.sleeping = false;
    // One tick left. Busy execution must not finish this conversion.
    for (unsigned i = 0; i < 4; ++i) {
        m.run(32768);
        pending();
    }
    m.set_adc_input(2, 123);
    m.cpu.sleeping = true;
    m.run(1);
    expect(m.read(ch2, 2) == (123u << 6) && m.read(csr, 2) == 0x8042 && !m.read(tr, 2) &&
               !m.read(cr, 2),
           "Idle ADC samples selected input on last sleep tick");
    m.cpu.sleeping = false;
    arm();
    pending();
    m.write(tr, 2, 0);
    expect(!m.read(cr, 2) && !(m.read(csr, 2) & 0x8000), "Cancel clears trigger configuration");
    m.set_adc_input(1, 271);
    m.write(csr, 2, 0x2041);
    arm();
    m.run(software + 1);
    pending();
    m.write(csr, 2, 0x2041);
    m.run(software);
    expect(m.read(ch2 - 2, 2) == (271u << 6) && m.read(csr, 2) == 0x8041 && !m.read(cr, 2) &&
               !m.read(tr, 2),
           "ADST takes over from idle trigger on another channel");
}
static void irq_lifecycle(const std::vector<u8>& rom) {
    {
        Machine m(rom, true);
        peripheral_loop(m);
        m.write(0xa4080000, 2, 0x9000);
        m.write(0xa4490008, 4, 1000000);
        m.write(0xa449000c, 4, 0);
        m.write(0xa4490010, 2, 0x20);
        m.write(0xa4490004, 1, 1);
        m.run(20);
        m.write(0xa4080090, 1, 0x10);
        m.cpu.pc = 0x88001000;
        m.write(m.cpu.pc, 2, 9);          // NOP
        m.write(m.cpu.pc + 2, 2, 0x001b); // SLEEP
        const auto start = m.cpu.cycles;
        m.run(2);
        expect(m.cpu.cycles == start + 2 && m.cpu.sleeping && !m.cpu.idle,
               "SLEEP at the cycle budget does not consume an extra cycle");
        m.run(3);
        expect(m.cpu.cycles == start + 5 && m.cpu.idle == 3,
               "Masked pending interrupts respect the sleeping cycle budget");
    }
    for (unsigned mode = 0; mode < 3; ++mode) {
        Machine m(rom, true);
        peripheral_loop(m);
        m.write(0xa4080028, 2, mode == 2 ? 0 : 0x9000);
        if (mode == 0)
            m.write(0xa40800a8, 1, 2);
        m.write(0xa413fede, 1, 0x19);
        m.run(m.profile.model_ips / 256 + 20);
        expect(m.read(0xa413fede, 1) & 0x80, "RTC periodic flag latches while masked");
        if (mode == 0)
            m.write(0xa40800e8, 1, 2);
        else if (mode == 1)
            m.write(0xa413fede, 1, 0x19);
        else
            m.write(0xa4080028, 2, 0x9000);
        m.cpu.sr = MD;
        m.run(20);
        expect(m.cpu.interrupts == (mode == 1 ? 0u : 1u),
               "RTC pending request follows periodic flag and current mask/priority");
    }
    for (unsigned mode = 0; mode < 3; ++mode) {
        Machine m(rom, true);
        peripheral_loop(m);
        m.write(0xa4080014, 2, 0x9000);
        if (mode == 0)
            m.write(0xa4080094, 1, 0x80);
        m.write(0xa44b000c, 2, 0x8000);
        m.write(0xa44b0010, 2, 0x800);
        m.write(0xa44b0014, 2, 0x0200);
        m.run(20);
        expect(m.read(0xa44b0014, 2) & 2, "KEYSC scan-complete flag");
        if (mode == 0)
            m.write(0xa40800d4, 1, 0x80);
        else if (mode == 1)
            m.write(0xa44b0014, 2, 0x0202);
        else
            m.write(0xa44b0014, 2, 0);
        m.cpu.sr = MD;
        m.run(20);
        expect(m.cpu.interrupts == (mode == 0 ? 1u : 0u),
               "KEYSC request follows enable, acknowledge and mask");
    }
    for (unsigned mode = 0; mode < 2; ++mode) {
        Machine m(rom, true);
        peripheral_loop(m);
        m.cpu.sr = MD;
        m.write(0xa4080000, 2, 0x9000);
        m.write(0xa4490008, 4, 1000000);
        m.write(0xa449000c, 4, 0);
        m.write(0xa4490010, 2, 0x20);
        m.write(0xa4490004, 1, 1);
        if (mode == 0)
            m.run(20);
        else
            while (m.cpu.cycles < 20)
                m.step();
        expect(m.cpu.cycles == 20 && m.cpu.interrupts == 1 && (m.read(0xa4490010, 2) & 0x100u),
               "Single-step and run both process timer requests");
    }
    for (unsigned mode = 0; mode < 3; ++mode) {
        Machine m(rom, true);
        peripheral_loop(m);
        m.write(0xa4080004, 2, 0x9000);
        m.run(60'000);
        expect(!(m.read(0xa4610088, 2) & 0x8000), "ADC cannot finish an unstarted conversion");
        if (mode == 0)
            m.write(0xa4080090, 1, 8);
        m.write(0xa4610088, 2, mode == 2 ? 0x6000 : 0x2000);
        expect(!(m.read(0xa4610088, 2) & 0x8000), "ADC start does not set completion");
        m.run(m.profile.model_ips / 10000 + 20);
        expect((m.read(0xa4610088, 2) & 0xc000u) == (mode == 2 ? 0xc000u : 0x8000u),
               "ADC completion does not modify bit 14");
        if (mode == 0)
            m.write(0xa40800d0, 1, 8);
        else if (mode == 1)
            m.write(0xa4610088, 2, 0);
        m.cpu.sr = MD;
        m.run(20);
        expect(m.cpu.interrupts == (mode == 1 ? 0u : 1u),
               "ADC request follows conversion end and mask");
    }
}
static void surveying_keys(std::vector<u8> image) {
    std::copy_n("01.00", 5, image.begin() + 0x10020);
    std::copy_n("CASIOABS", 8, image.begin() + 0x22ff18);
    u32 sum = 0;
    for (auto i = 0x10000; i < 0x22fff8; ++i)
        sum += image[i];
    for (unsigned i = 0; i < 4; ++i)
        image[0x22fff8 + i] = u8(sum >> (24 - 8 * i));
    auto unit = Machine::open_image(image);
    expect(unit->board == BoardVariant::fd10_pro, "FD10 descriptor");
    // Independent KEYSC expectations, in physical faceplate order.
    // Check all six words so a stuck or aliased contact fails too.
    struct Contact {
        const char* key;
        unsigned word, mask;
    };
    constexpr Contact contacts[] = {
        {"F1", 4, 0x4000},        {"F2", 4, 0x2000},      {"F3", 4, 0x0400},
        {"F4", 4, 0x0200},        {"F5", 4, 0x1000},      {"F6", 4, 0x0800},
        {"SHIFT", 4, 0x0040},     {"OPTN", 4, 0x0020},    {"MENU", 4, 0x0010},
        {"AC/ON", 0, 0x0001},     {"ALPHA", 3, 0x4000},   {"PROG", 3, 0x2000},
        {"EXIT", 4, 0x0008},      {"DEL", 3, 0x1000},     {"UP", 4, 0x0002},
        {"DOWN", 3, 0x0400},      {"LEFT", 4, 0x0004},    {"RIGHT", 3, 0x0200},
        {"7", 2, 0x0020},         {"8", 2, 0x0002},       {"9", 2, 0x0010},
        {"/", 2, 0x0008},         {"DMS", 1, 0x4000},     {"4", 1, 0x2000},
        {"5", 1, 0x0200},         {"6", 1, 0x1000},       {"*", 1, 0x0800},
        {"SQUARE", 2, 0x0040},    {"1", 1, 0x0020},       {"2", 1, 0x0002},
        {"3", 1, 0x0010},         {"-", 1, 0x0008},       {",", 1, 0x0040},
        {"0", 0, 0x2000},         {".", 0, 0x0200},       {"ANS", 0, 0x4000},
        {"+", 0, 0x0800},         {"EXE", 0, 0x0400},     {"SIDE_UP", 2, 0x0004},
        {"SIDE_DOWN", 1, 0x0400}, {"SIDE_EXE", 1, 0x0004}};
    for (const auto& contact : contacts) {
        unit->key(contact.key, "down");
        for (unsigned i = 0; i < 6; ++i)
            expect(unit->read(0xa44b0000 + 2 * i, 2) == (i == contact.word ? contact.mask : 0u),
                   contact.key);
        unit->key("", "release-all");
    }
}
int main() {
    try {
        std::vector<u8> rom(0x400000, 255);
        const char magic[] = "CASIOWIN";
        std::copy_n(magic, 8, rom.begin() + 0x10000);
        surveying_keys(rom);
        ml9801a_semantics();
        bsc_cmod_semantics(rom);
        peripheral_semantics(rom);
        clock_semantics(rom);
        bus_waits(rom);
        key_ownership(rom);
        adc_gate(rom);
        adc_idle(rom);
        delay_semantics(rom);
        irq_lifecycle(rom);
        Machine m(rom);
        m.cpu.pc = 0x88001000;
        m.cpu.sr = MD | IMASK;
        const u16 ops[] = {0xe002, 0x7003, 0x6103, 0xa001, 0x7101, 0xe1ff, 0x0009};
        for (unsigned i = 0; i < std::size(ops); ++i)
            m.write(m.cpu.pc + 2 * i, 2, ops[i]);
        m.run(5);
        expect(m.cpu.r[0] == 5 && m.cpu.r[1] == 6 && m.cpu.pc == 0x8800100e,
               "CPU arithmetic/branch slot");
        m.write(0x88002000, 4, 0x11223344);
        expect(m.peek(0xa8002000, 4) == 0x11223344, "RAM alias endian");
        m.write(0xb4000000, 1, 4);
        m.write(0xb4010000, 1, 0xc4);
        m.write(0xb4010000, 1, 3);
        m.write(0xb4000000, 1, 7);
        m.write(0xb4010000, 1, 0xa5);
        m.write(0xb4010000, 1, 0x5a);
        const auto pixels = m.lcd;
        const auto gen = m.lcd_generation;
        m.write(0xb4000000, 1, 6);
        m.write(0xb4010000, 1, 0xa8);
        expect(m.lcd_contrast_offset() == 1 && m.lcd == pixels && m.lcd_generation == gen + 1,
               "T6K11 contrast");
        m.write(0xb4010000, 1, 0xa7);
        expect(m.lcd[67] == 0xa5 && m.lcd[68] == 0x5a, "LCD addressing");
        expect(m.lcd_display_enabled() && m.visible_lcd() == m.lcd, "Legacy LCD output default");
        const auto generation = m.lcd_generation;
        m.write(0xb4000000, 1, 0);
        m.write(0xb4010000, 1, 0x0e);
        expect(!m.lcd_display_enabled() && m.lcd_generation == generation + 1 &&
                   std::ranges::all_of(m.visible_lcd(), [](u8 value) { return value == 0; }) &&
                   m.lcd[67] == 0xa5,
               "LCD DP disables output without clearing controller RAM");
        m.write(0xb4000000, 1, 4);
        m.write(0xb4010000, 1, 0xc4);
        m.write(0xb4010000, 1, 3);
        m.write(0xb4000000, 1, 7);
        m.write(0xb4010000, 1, 0x33);
        expect(m.visible_lcd()[67] == 0 && m.lcd[67] == 0x33, "LCD RAM writable while off");
        m.write(0xb4000000, 1, 0);
        m.write(0xb4010000, 1, 0x0f);
        expect(m.lcd_display_enabled() && m.visible_lcd()[67] == 0x33 &&
                   m.lcd_generation == generation + 3,
               "LCD DP reenables retained output");
        m.key("EXE", "down");
        expect(m.read(0xa44b0000, 2) == 1 << 10, "keyboard EXE");
        m.key("", "release-all");
        expect(m.read(0xa44b0000, 2) == 0, "keyboard release");
        // SH7305 PQDR: external idle inputs must not alias the output latch.
        m.write(0xa405011a, 2, 0x5555);
        m.write(0xa405013a, 1, 0x25);
        expect(m.read(0xa405013a, 1) == 0x25, "Port Q outputs follow latch");
        m.write(0xa405011a, 2, 0xffff);
        expect(m.read(0xa405013a, 1) == 0x01, "Port Q input levels");
        m.write(0xa405011a, 2, 0x55fa);
        m.write(0xa405013a, 1, 0x3e);
        expect(m.read(0xa405013a, 1) == 0x31, "Port Q mixed input/output modes");
        m.write(0xa405011a, 2, 0x5555);
        expect(m.read(0xa405013a, 1) == 0x3e, "Port Q latch survives direction change");
        // Board descriptors are independent of mutable storage and appearance.
        {
            auto french = rom;
            for (unsigned i = 0; i < 8; ++i)
                french.at(0x338 + i) = u8("CASIOABS"[i]);
            for (unsigned i = 0; i < 4; ++i)
                french.at(0x300 + i) = u8("801B"[i]);
            french[0x304] = 0;
            french[0x305] = 0x55;
            french[0x337] = 2;
            Machine graph(french, true);
            expect(graph.board == BoardVariant::graph35e, "Graph35 board descriptor");
            graph.write(0xa405011a, 2, 0xffff);
            expect(graph.read(0xa405013a, 1) == 0, "Graph35 Q0-low strap");
            graph.write(0xa405011a, 2, 0x5555);
            graph.write(0xa405013a, 1, 1);
            expect(graph.read(0xa405013a, 1) == 1, "Graph35 GPIO output latch");
            graph.write(0xa44c0000, 2, 0xc003);
            graph.write(0xa44c0020, 1, 1);
            expect(graph.exam_led_level() == 1 && graph.read(0xa44c0000, 2) == 0xc003,
                   "Graph35 clock triggers minimum LED");
            graph.cpu.cycles += graph.profile.model_ips / 10;
            expect(graph.exam_led_level() == 0, "LED envelope expires in guest cycles");
            graph.write(0xa44c0020, 1, 0);
            graph.write(0xa44c0000, 2, 0xc001);
            graph.write(0xa44c0020, 1, 1);
            expect(graph.exam_led_level() == 2, "LED clock retrigger");
            graph.write(0xa44c0020, 1, 0);
            expect(!graph.exam_led_level(), "Disable clears LED");
            french[0x338] = 0;
            expect(identify_board(french) == BoardVariant::generic_gii, "Invalid board marker");
        }
        {
            Machine standby(rom);
            standby.cpu.pc = 0x88001000;
            standby.write(standby.cpu.pc, 2, 0x001b); // SLEEP
            standby.write(0xa4150020, 4, 0x20);
            standby.run(2);
            expect(standby.deep_standby(), "Native OFF distinguished from ordinary sleep");
            const auto executed = standby.cpu.cycles - standby.cpu.idle;
            standby.raise_irq(0x560, 8);
            standby.run(100'000);
            expect(standby.deep_standby() && standby.cpu.cycles - standby.cpu.idle == executed,
                   "ADC does not wake deep standby");
            standby.write(0xa4150020, 4, 0x80);
            expect(!standby.deep_standby(), "Ordinary sleep is not OFF");
        }
        // An RTC-clock ETMU3 can wake OFF only on an enabled, unmasked
        // native underflow, not merely because the timer is configured.
        for (unsigned mode = 0; mode < 4; ++mode) {
            Machine standby(rom);
            standby.cpu.pc = 0x88001000;
            standby.cpu.sr = MD | BL;
            standby.cpu.vbr = 0x88002000;
            standby.write(standby.cpu.vbr + 0x600, 4, 0xaffe0009);
            standby.write(0x88001000, 2, 0x001b); // SLEEP
            standby.write(0x88001002, 2, 0xaffe); // BRA to itself
            standby.write(0x88001004, 2, 0x0009);
            standby.write(0xa4080010, 2, 0x0080);
            standby.write(0xa4080088, 1, 1);
            if (mode != 2)
                standby.write(0xa40800c8, 1, 1);
            standby.write(0xa44d0094, 4, 3);
            standby.write(0xa44d0098, 4, 3);
            standby.write(0xa44d009c, 1, mode == 1 ? 0 : 1);
            standby.write(0xa44d0090, 1, mode == 3 ? 0 : 1);
            standby.write(0xa4150020, 4, 0x20);
            standby.run(2);
            expect(standby.deep_standby(), "Native timer starts in standby");
            standby.run(10'000);
            expect(standby.deep_standby() == (mode != 0), "ETMU3 OFF wake source gating");
            if (mode == 0)
                expect(standby.cpu.interrupts == 1 && standby.cpu.spc == 0x88001002 &&
                           (standby.cpu.ssr & BL) && standby.read(0xff000028, 4) == 0x900,
                       "Standby wake takes the pending vector, preserving BL and the return PC");
        }
        {
            Machine idle(rom);
            idle.cpu.pc = 0x88001000;
            idle.cpu.sr = MD | BL;
            idle.write(0x88001000, 2, 0x001b);
            idle.write(0xa4080004, 2, 0); // Inspect completion without waking the CPU.
            idle.write(0xa4150020, 4, 0x80);
            idle.write(0xa461008c, 2, 0x8000);
            idle.run(idle.profile.model_ips / 4);
            expect(!(idle.read(0xa4610088, 2) & 0x8000),
                   "Background ADC must not preempt the quarter-second timer sequence");
            idle.run(idle.profile.model_ips / 4 + 10);
            expect(idle.read(0xa4610088, 2) & 0x8000, "Background ADC eventually completes");
        }
        auto unlock = [&] {
            m.write(0xa0000aaa, 2, 0xaa);
            m.write(0xa0000554, 2, 0x55);
        };
        unlock();
        m.write(0xa0000aaa, 2, 0xa0);
        m.write(0xa0270000, 2, 0x1234);
        expect(m.read(0xa0270000, 2) == 0x1234 && rom[0x270000] == 255, "NOR private copy");
        unlock();
        m.write(0xa0000aaa, 2, 0x80);
        unlock();
        m.write(0xa0270000, 2, 0x30);
        for (int i = 0; i < 64; ++i)
            expect(m.read(0xa0270000, 2) != 0xffff, "Polling cannot accelerate erase");
        m.cpu.sleeping = true;
        m.run(4095);
        expect(m.peek(0xa0270000, 2) == 0x1234, "No early erase commit");
        m.run(1);
        expect(m.read(0xa0270000, 2) == 0xffff, "NOR erase");
        m.write(0xa4cb0004, 4, 0x99999999);
        m.write(0xa4cb0008, 4, 1);
        m.write(0xa4cb0000, 2, 1);
        expect(m.read(0xa4cb000c, 4) == 0 && m.read(0xa4cb0000, 4) == 0x10040000, "BCD carry");
        Machine other(rom);
        expect(other.lcd[67] == 0 && other.peek(0xa8002000, 4) == 0,
               "isolated machine instances"); // The elapsed cycles, not host time, drive
                                              // countdown/underflow.
        other.cpu.sr = MD | IMASK;
        other.cpu.pc = 0x88001000;
        other.write(0x88001000, 2, 0xaffe);
        other.write(0x88001002, 2, 0x0009);
        other.write(0xa44d0034, 4, 2);
        other.write(0xa44d0038, 4, 2);
        other.write(0xa44d003c, 1, 0);
        other.write(0xa44d0030, 1, 1);
        other.run(915);
        expect(other.read(0xa44d0038, 4) == 2, "ETMU first fractional clock boundary");
        other.run(1);
        expect(other.read(0xa44d0038, 4) == 1, "ETMU countdown");
        other.run(1831);
        expect(other.read(0xa44d003c, 1) & 2, "ETMU underflow");
        other.write(0xa44d003c, 1, 0);
        expect(!(other.read(0xa44d003c, 1) & 2), "ETMU flag clear");
        other.write(0xa4490008, 4, 3);
        other.write(0xa449000c, 4, 3);
        other.write(0xa4490004, 1, 1);
        other.run(17);
        expect(other.read(0xa4490010, 2) & 0x100, "TMU underflow");
        std::cout << "core tests passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
