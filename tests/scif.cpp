#include "emu98/machine.hpp"
#include "emu98/session.hpp"

#include <algorithm>
#include <array>
#include <iostream>

using namespace emu98;
namespace {
void require(bool condition, const char* message) {
    if (!condition)
        throw Fault(message);
}
template <typename F> void refused(F f) {
    try {
        f();
    } catch (const Fault&) {
        return;
    }
    throw Fault("Expected SCIF refusal");
}
void fifo_test() {
    Scif port(30'000'000);
    port.connect();
    require(port.read(0x10, 2, 0) == 0x60, "SCIF reset status");
    port.write(0, 2, 9, 0);
    port.write(4, 1, 11, 0);
    require(port.baud() == 9600 && port.frame_cycles() == 34375, "SCIF clock and frame");
    port.write(0x18, 2, 0xb0, 0);
    port.write(8, 2, 0x70, 0);
    const auto period = port.frame_cycles();
    port.write(0xc, 1, 0x5a, 0);
    require(port.read(0x1c, 2, 0) == 0x100 && !(port.read(0x10, 2, 0) & 0x40),
            "SCIF pending transmit");
    port.advance(period - 1);
    require(port.drain().empty(), "SCIF early output");
    port.advance(period);
    require(port.drain() == std::vector<u8>{0x5a}, "SCIF timed byte output");
    require(port.read(0x10, 2, period) == 0x60, "SCIF transmit empty");
    constexpr std::array<u8, 6> input{5, '0', '0', '0', '7', '0'};
    port.inject(input, period);
    port.advance(7 * period);
    require(port.read(0x1c, 2, 7 * period) == 6 && !port.irq(), "SCIF below RX threshold");
    port.advance(11 * period);
    require(port.irq() && (port.read(0x10, 2, 11 * period) & 1), "SCIF receive idle IRQ");
    for (const auto byte : input)
        require(port.read(0x14, 1, 11 * period) == byte, "SCIF receive FIFO order");
    port.write(0x10, 2, 0x60, 11 * period);
    require(!port.irq(), "SCIF receive status acknowledgement");
    std::array<u8, 17> overrun{};
    port.inject(overrun, 11 * period);
    port.advance(28 * period);
    require(port.read(0x1c, 2, 28 * period) == 16 && port.read(0x24, 2, 28 * period) == 1,
            "SCIF receive overrun");
    port.write(0x18, 2, 6, 28 * period);
    port.write(0x24, 2, 0, 28 * period);
    require(port.read(0x1c, 2, 28 * period) == 0 && !port.irq(), "SCIF FIFO reset");
    port.write(0x18, 2, 1, 28 * period);
    port.write(0xc, 1, 0x42, 28 * period);
    port.advance(29 * period);
    require(port.drain().empty() && port.read(0x14, 1, 29 * period) == 0x42, "SCIF loopback");
    refused([&] { port.inject(input, 29 * period); });
    refused([&] { port.read(0x10, 4, 29 * period); });
    refused([&] { port.write(0, 2, 0x80, 29 * period); });
}
void clock_test() {
    std::vector<u8> rom(gii_sh4a.flash_bytes, 255);
    for (unsigned i = 0; i < 8; ++i)
        rom.at(0x10000 + i) = u8("CASIOWIN"[i]);
    Machine m(rom, true);
    m.cpu.sleeping = true;
    m.set_sr(MD | IMASK);
    m.enable_serial();
    constexpr u32 frqcr = 0xa4150000, mstp = 0xa4150030;
    m.write(Scif::base, 2, 9);
    m.write(Scif::base + 4, 1, 11);
    m.write(Scif::base + 8, 2, 0x30);
    require(m.serial()->baud() == 19200, "SCIF follows reset P-clock");
    m.write(frqcr, 4, 0x8f011113);
    const auto period = m.serial()->frame_cycles();
    require(m.serial()->baud() == 9600 && period == 34375, "SCIF reference calibration");
    m.write(Scif::base + 0xc, 1, 0x42);
    m.run(1000);
    m.write(frqcr, 4, 0x0f011114);
    require(m.serial()->baud() == 9600 && m.serial()->deadline() == period,
            "Staged FRQCR leaves serial bit clock unchanged");
    m.write(frqcr, 4, 0x8f011114);
    const auto remaining = 2 * (period - 1000);
    require(m.serial()->baud() == 4800 && m.serial()->frame_cycles() == 2 * period &&
                m.serial()->deadline() == m.cpu.cycles + remaining,
            "KICK changes rate and scales the current frame's remaining time");
    m.write(mstp, 4, 0x80);
    m.run(3 * period);
    require(m.serial()->deadline() == Scif::never && m.serial_drain().empty() &&
                !m.serial()->external_receiver_available(),
            "SCIF module gate freezes transmission and removes external receiver");
    const auto saved = SnapshotCodec::save(m, rom);
    auto resumed = SnapshotCodec::load(saved, rom);
    require(SnapshotCodec::save(*resumed, rom) == saved &&
                resumed->serial()->deadline() == Scif::never && resumed->serial()->baud() == 4800,
            "Gated SCIF snapshot preserves remaining work and applied clock");
    resumed->enable_serial();
    for (auto* guest : {&m, resumed.get()}) {
        guest->write(mstp, 4, 0);
        require(guest->serial()->deadline() == guest->cpu.cycles + remaining,
                "Clock ungate preserves the pending frame's remaining time");
        guest->run(remaining - 1);
        require(guest->serial_drain().empty(), "No early output after clock ungate");
        guest->run(2);
        const auto frames = guest->serial_drain_frames();
        require(frames.size() == 1 && frames[0].byte == 0x42 && frames[0].format.baud == 4800,
                "In-flight byte completes once at the new baud");
        guest->write(frqcr, 4, 0x8f011113);
        require(guest->serial()->baud() == 9600, "Restored default CPG restores original baud");
    }
}
void frame_edges() {
    for (const auto sh3 : {false, true}) {
        Scif port(14'745'600, sh3);
        port.connect();
        port.write(4, 1, sh3 ? 95 : 47, 0);
        port.write(0, 2, 0x40, 0); // 7N1, at 9600 baud
        port.write(0x18, 2, 0x40, 0);
        port.write(8, 2, 0x70, 0);
        constexpr u64 bit = 1536, frame = 9 * bit;
        constexpr std::array<u8, 1> data{0xf7};
        port.write(0x0c, 1, 0xde, 0);
        port.inject(data, 0);
        port.advance(frame);
        require(port.drain() == std::vector<u8>{0x5e}, "Seven-bit TX drops bit 7");
        port.advance(frame + 15 * bit - 1);
        require(!port.rx_irq(), "Idle IRQ waits for the complete 15 ETU");
        const auto at = frame + 15 * bit;
        port.advance(at);
        require(port.rx_irq() && (port.read(0x10, 2, at) & 1), "Idle IRQ counts bits, not frames");
        require(port.read(0x14, 1, at) == 0x77, "Seven-bit host RX discards bit 7");
        port.write(0x10, 2, 0, at);
        port.inject(data, at);
        port.write(0x18, 2, 1, at); // Unplug external line, enter loopback.
        port.write(0x0c, 1, 0xfa, at);
        port.advance(at + frame);
        require(port.read(0x1c, 2, at + frame) == 1 && port.incoming() == 0 &&
                    port.read(0x14, 1, at + frame) == 0x7a,
                "Loopback cannot deliver a pending external frame");
        port.write(0x10, 2, 0, at + frame);
        port.write(0x18, 2, 0, at + frame);
        port.inject(data, at + frame);
        const auto end = at + frame * 8;
        port.advance(end);
        require((port.read(0x10, 2, end) & 3) == 2,
                "No DR timeout while RDF threshold is still met");
        port.write(0x18, 2, 2, end);
        port.write(0x18, 2, 0, end);
        port.inject(data, end);
        port.advance(end + frame);
        require(port.read(0x14, 1, end + frame) == 0x77, "FIFO receives after reset");
        port.write(0x10, 2, 0, end + frame);
        require(port.rx_irq(), "Pre-reset status read cannot clear a new receive event");
        (void)port.read(0x10, 2, end + frame);
        port.write(0x10, 2, 0, end + frame);
        require(!port.rx_irq(), "Fresh read and acknowledge clears receive event");
        port.write(0x18, 2, 0x40, end + frame);
        port.inject(data, end + frame);
        port.advance(end + 2 * frame);
        require(!port.rx_irq(), "Byte below trigger");
        port.write(0x18, 2, 0, end + 2 * frame);
        require(port.rx_irq(), "Lowering receive threshold exposes buffered byte");
    }
}
void sh3_fifo_test() {
    Scif port(fx_sh3_boot.model_ips, true);
    port.connect();
    port.write(0, 2, 8, 0);
    port.write(4, 1, 95, 0);
    port.write(8, 2, 0x170, 0);
    require(port.baud() == 9600 && port.frame_cycles() == 16896, "SH3 SCIF2 baud and frame");
    std::array<u8, 65> bytes{};
    for (unsigned i = 0; i < bytes.size(); ++i)
        bytes[i] = u8(i);
    const auto period = port.frame_cycles();
    port.inject(bytes, 0);
    port.advance(period * bytes.size());
    require(port.read(0x1c, 2, period * bytes.size()) == 64 &&
                (port.read(0x10, 2, period * bytes.size()) & 0x200u) && port.error_irq(),
            "SH3 SCIF2 64-byte FIFO and ORER flag");
    for (unsigned i = 0; i < 64; ++i)
        require(port.read(0x14, 1, period * bytes.size()) == bytes[i], "SH3 FIFO byte order");
    port.write(0x10, 2, 0x60, period * bytes.size());
    require(!port.irq(), "SH3 SCIF2 overrun/RDF acknowledgement");
}
void sh3_machine_test() {
    std::vector<u8> rom(fx_sh3_boot.flash_bytes, 255);
    std::copy_n("CASIOWIN", 8, rom.begin() + fx_sh3_boot.signature_offset);
    const std::array<u8, 12> literals{0xff, 0xff, 0xff, 0x82, 0xff, 0xff,
                                      0xff, 0xec, 0xff, 0xff, 0xfe, 0xc0};
    std::copy(literals.begin(), literals.end(), rom.begin() + 0x100);
    Machine m(rom, true, std::nullopt, fx_sh3_boot.id);
    m.enable_serial();
    m.cpu.pc = 0x88001000;
    m.cpu.vbr = 0x88002000;
    m.set_sr(MD | IMASK);
    m.write(m.cpu.pc, 2, 0xaffe);
    m.write(m.cpu.pc + 2, 2, 9);
    m.write(m.cpu.vbr + 0x600, 2, 0xaffe);
    m.write(m.cpu.vbr + 0x602, 2, 9);
    m.write(Scif::base, 2, 8);
    m.write(Scif::base + 4, 1, 95);
    m.write(Scif::base + 8, 2, 0x170);
    m.write(0xa400001a, 2, 0xd0);
    m.write(Scif::base + 0x20, 1, 0x42);
    const auto period = m.serial()->frame_cycles();
    m.run(period + 2);
    require(m.serial_drain() == std::vector<u8>{0x42}, "SH3 SCFTDR address");
    constexpr std::array<u8, 1> incoming{0x39};
    m.serial_inject(incoming);
    m.set_sr(MD);
    m.run(period + 4);
    require(m.cpu.interrupts == 1 && m.read(0xa4000000, 4) == 0x920, "SH3 SCIF2 native RXI vector");
    const auto state = SnapshotCodec::save(m, rom);
    auto restored = SnapshotCodec::load(state, rom);
    require(!restored->serial_attached() && restored->read(Scif::base + 0x24, 1) == 0x39 &&
                m.read(Scif::base + 0x24, 1) == 0x39,
            "SH3 SCIF2 guest state survives independent snapshot without wire");
}
void machine_test() {
    std::vector<u8> rom(gii_sh4a.flash_bytes, 255);
    constexpr std::array<u8, 8> signature{'C', 'A', 'S', 'I', 'O', 'W', 'I', 'N'};
    std::copy(signature.begin(), signature.end(), rom.begin() + 0x10000);
    Machine m(rom);
    m.enable_serial();
    m.cpu.pc = 0x88001000;
    m.cpu.vbr = 0x88002000;
    m.set_sr(MD | IMASK);
    m.write(0xa4080004, 2, 0); // Disable the unrelated default ADC interrupt.
    m.write(0xa4080090, 1, 8);
    m.write(m.cpu.pc, 2, 0x2100); // MOV.B R0,@R1
    m.write(m.cpu.pc + 2, 2, 0xaffe);
    m.write(m.cpu.pc + 4, 2, 0x0009);
    m.write(m.cpu.vbr + 0x600, 2, 0xaffe);
    m.write(m.cpu.vbr + 0x602, 2, 0x0009);
    m.write(Scif::base + 0x8, 2, 0x70);
    m.cpu.r[0] = 0x7e;
    m.cpu.r[1] = Scif::base + 0xc;
    m.run(m.serial()->frame_cycles() + 10);
    require(m.serial_drain() == std::vector<u8>{0x7e}, "Guest MOV.B transmitted");
    m.write(0xa4080018, 2, 0xd000);
    m.write(0xa4080094, 1, 1);
    constexpr std::array<u8, 1> input{0x33};
    m.serial_inject(input);
    m.set_sr(MD);
    m.run(m.serial()->frame_cycles() + 10);
    require(m.cpu.interrupts == 0, "SCIF IMR5 mask");
    m.write(0xa40800d4, 1, 1);
    m.run(5);
    require(m.cpu.interrupts == 1 && m.read(0xff000028, 4) == Scif::event,
            "SCIF IPRG and native interrupt event");
    require(m.read(Scif::base + 0x14, 1) == 0x33, "SCIF MMIO receive");
    // Hold one guest RX byte, one TX byte in flight, and external bytes that
    // have not reached the receiving FIFO. Only the guest state is portable.
    m.set_sr(MD | IMASK);
    m.write(Scif::base + 8, 2, 0x30);
    const auto period = m.serial()->frame_cycles();
    m.serial_inject(input);
    m.run(period + 2);
    m.write(Scif::base + 0xc, 1, 0x58);
    m.serial_inject(input);
    const auto state = SnapshotCodec::save(m, rom);
    auto restored = SnapshotCodec::load(state, rom);
    require(state[8] == 4 && !restored->serial_attached() &&
                restored->serial()->control() == m.serial()->control() &&
                restored->serial()->incoming() == 0 && restored->serial()->outgoing() == 0 &&
                SnapshotCodec::save(*restored, rom) == state,
            "SCIF v4 preserves guest state without restoring external wire queues");
    require(restored->read(Scif::base + 0x14, 1) == 0x33, "Snapshot preserves guest RX FIFO");
    require(restored->read(Scif::base + 0x1c, 2) == 0x100, "Snapshot preserves guest TX FIFO");
    restored->enable_serial();
    restored->run(period + 2);
    require(restored->serial_drain() == std::vector<u8>{0x58},
            "Restored in-flight guest TX completes after reconnect");
    restored->serial_disconnect();
    restored->write(Scif::base + 0xc, 1, 0x71);
    restored->run(period + 2);
    require(restored->serial_drain().empty(), "Unplugged output does not accumulate");
    restored->enable_serial();
    require(restored->serial_drain().empty(), "Hotplug does not replay stale output");
    // Reject rechecksummed malformed FIFO count rather than trusting the digest.
    auto malformed = state;
    const auto count = malformed.size() - 5;
    malformed[count] = 17;
    const auto digest = sha256(std::span<const u8>(malformed).subspan(80));
    std::copy(digest.begin(), digest.end(), malformed.begin() + 16);
    refused([&] { (void)SnapshotCodec::load(malformed, rom); });
    const auto fresh = m.cold_restart();
    require(fresh->serial() && !fresh->serial()->control() && fresh->serial()->incoming() == 0,
            "SCIF cold restart discards transport state");
    require(std::ranges::equal(rom, m.flash_image()), "SCIF flash unchanged");
}
} // namespace
int main() {
    try {
        frame_edges();
        fifo_test();
        clock_test();
        machine_test();
        sh3_fifo_test();
        sh3_machine_test();
        std::cout << "SCIF timing, FIFO, interrupt and isolation tests passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
