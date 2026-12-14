#include "emu98/machine.hpp"
#include "emu98/serial_pair.hpp"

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
    throw Fault("Expected virtual serial refusal");
}
void configure(Machine& m) {
    m.enable_serial();
    m.cpu.pc = 0x88001000;
    m.set_sr(MD | IMASK);
    m.write(m.cpu.pc, 2, 0xaffe);
    m.write(m.cpu.pc + 2, 2, 9);
    if (m.profile.architecture == CpuArchitecture::sh4a)
        m.write(0xa4150000, 4, 0x8f011113); // Native LINK nominal P-clock.
    m.write(Scif::base, 2, 9);
    m.write(Scif::base + 4, 1, m.profile.architecture == CpuArchitecture::sh3 ? 23 : 11);
    m.write(Scif::base + 8, 2, 0x30);
}
void exercise() {
    std::vector<u8> rom(gii_sh4a.flash_bytes, 255);
    constexpr std::array<u8, 8> signature{'C', 'A', 'S', 'I', 'O', 'W', 'I', 'N'};
    std::copy(signature.begin(), signature.end(), rom.begin() + 0x10000);
    Machine a(rom), b(rom), disabled(rom);
    configure(a);
    configure(b);
    refused([&] { (void)run_serial_pair(a, a, 1); });
    refused([&] { (void)run_serial_pair(a, disabled, 1); });
    refused([&] { (void)run_serial_pair(a, b, 50'000'001); });
    b.set_breakpoint(b.cpu.pc);
    refused([&] { (void)run_serial_pair(a, b, 1); });
    b.clear_breakpoint();
    const auto period = a.serial()->frame_cycles();
    a.write(Scif::base + 0xc, 1, 0x31);
    a.write(Scif::base + 0xc, 1, 0x32);
    b.write(Scif::base + 0xc, 1, 0x41);
    const auto early = run_serial_pair(a, b, period - 1024);
    require(!early.left_to_right && !early.right_to_left, "Serial pair early delivery");
    const auto sent = run_serial_pair(a, b, period * 4);
    require(sent.left_to_right == 2 && sent.right_to_left == 1 && !sent.left_dropped &&
                !sent.right_dropped,
            "Serial pair delivered counts");
    require(a.read(Scif::base + 0x14, 1) == 0x41 && b.read(Scif::base + 0x14, 1) == 0x31 &&
                b.read(Scif::base + 0x14, 1) == 0x32,
            "Serial pair FIFO order and direction");
    require(!a.serial()->outgoing() && !b.serial()->outgoing(), "Serial pair drained outputs");
    b.write(Scif::base + 8, 2, 0x20);
    a.write(Scif::base + 0xc, 1, 0x99);
    const auto lost = run_serial_pair(a, b, period * 3);
    require(lost.left_dropped == 1 && !lost.left_to_right && !b.serial()->incoming(),
            "Disabled receiver drops bytes explicitly");
    b.write(Scif::base + 8, 2, 0x78);
    b.write(0xa4150000, 4, 0x8f011112); // Receiver at twice the sender baud.
    a.write(Scif::base + 0xc, 1, 0x00);
    (void)run_serial_pair(a, b, period * 4);
    auto status = b.read(Scif::base + 0x10, 2);
    require((status & 0x88u) == 0x88u && b.serial()->error_irq(),
            "Mismatched baud samples a low stop bit and raises framing error");
    b.write(Scif::base + 0x10, 2, status & ~0x88u);
    require(!b.serial()->error_irq(), "Framing error acknowledgement");
    (void)b.read(Scif::base + 0x14, 1);
    b.write(0xa4150000, 4, 0x8f011113);
    a.write(Scif::base, 2, 0x29); // 8E2
    b.write(Scif::base, 2, 0x39); // 8O2
    a.write(Scif::base + 0xc, 1, 0x55);
    (void)run_serial_pair(a, b, period * 4);
    status = b.read(Scif::base + 0x10, 2);
    require((status & 0x84u) == 0x84u && b.read(Scif::base + 0x14, 1) == 0x55,
            "Parity mismatch is visible without inventing a dropped byte");
    require(std::ranges::equal(rom, a.flash_image()) && std::ranges::equal(rom, b.flash_image()),
            "Serial pair flash identity");
}
void mixed_clocks(bool reverse) {
    std::vector<u8> sh4rom(gii_sh4a.flash_bytes, 0xff);
    std::copy_n("CASIOWIN", 8, sh4rom.begin() + gii_sh4a.signature_offset);
    auto sh3rom = sh4rom;
    constexpr std::array<u8, 12> literals{0xff, 0xff, 0xff, 0x82, 0xff, 0xff,
                                          0xff, 0xec, 0xff, 0xff, 0xfe, 0xc0};
    std::copy(literals.begin(), literals.end(), sh3rom.begin() + 0x100);
    Machine sh4(sh4rom), sh3(sh3rom, true, std::nullopt, fx_sh3_boot.id);
    configure(sh4);
    configure(sh3);
    auto& left = reverse ? sh3 : sh4;
    auto& right = reverse ? sh4 : sh3;
    // Independent boot history must not be mistaken for a clock offset.
    sh3.run(1234);
    const auto sh4_start = sh4.cpu.cycles, sh3_start = sh3.cpu.cycles;
    SerialPairClock clock(left.profile.model_ips, right.profile.model_ips, left.cpu.cycles,
                          right.cpu.cycles);
    require(clock.reference_ips() == gii_sh4a.model_ips, "Mixed pair timebase");
    for (unsigned i = 0; i < 4001; ++i)
        (void)run_serial_pair(left, right, 1, clock);
    require(sh4.cpu.cycles - sh4_start == 4001 &&
                sh3.cpu.cycles - sh3_start == 4001 * fx_sh3_boot.model_ips / gii_sh4a.model_ips,
            "Mixed pair fractional cycles survive tiny advances");
    require(sh4.serial()->baud() == sh3.serial()->baud(), "Mixed pair equivalent baud");
    sh4.write(Scif::base + 0x0c, 1, 0x17);
    sh3.write(Scif::base + 0x20, 1, 0x93);
    const auto sent = run_serial_pair(left, right, sh4.serial()->frame_cycles() * 4, clock);
    require(sent.left_to_right == 1 && sent.right_to_left == 1 && !sent.left_dropped &&
                !sent.right_dropped,
            "Mixed pair bidirectional delivery");
    require(sh4.read(Scif::base + 0x14, 1) == 0x93 && sh3.read(Scif::base + 0x24, 1) == 0x17,
            "Mixed pair data identity");
    const auto before = sh4.cpu.cycles;
    refused([&] { (void)run_serial_pair(left, right, 50'000'001, clock); });
    require(sh4.cpu.cycles == before, "Invalid budget leaves clocks unchanged");
}
} // namespace
int main() {
    try {
        exercise();
        mixed_clocks(false);
        mixed_clocks(true);
        std::cout << "Virtual serial cable: two-way FIFO, timing, drop and isolation passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
