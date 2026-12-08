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
    m.write(Scif::base, 2, 9);
    m.write(Scif::base + 4, 1, 11);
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
    require(std::ranges::equal(rom, a.flash_image()) && std::ranges::equal(rom, b.flash_image()),
            "Serial pair flash identity");
}
} // namespace
int main() {
    try {
        exercise();
        std::cout << "Virtual serial cable: two-way FIFO, timing, drop and isolation passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
