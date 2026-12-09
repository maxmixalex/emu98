#include "emu98/host_serial.hpp"

#include <array>
#include <chrono>
#include <iostream>
#include <thread>
#ifndef _WIN32
#include <cstdlib>
#include <fcntl.h>
#include <poll.h>
#include <unistd.h>
#endif

using namespace emu98;
namespace {
void require(bool condition, const char* message) {
    if (!condition)
        throw Fault(message);
}
void frames() {
    Scif serial(30'000'000);
    serial.connect();
    serial.write(0, 2, 9, 0);
    serial.write(4, 1, 11, 0);
    serial.write(8, 2, 0x30, 0);
    serial.write(0xc, 1, 0x55, 0);
    auto now = serial.frame_cycles();
    serial.advance(now);
    serial.write(0, 2, 32, now);
    serial.write(4, 1, 3, now);
    serial.write(0xc, 1, 0xaa, now);
    now += serial.frame_cycles();
    serial.advance(now);
    const auto data = serial.drain_frames();
    require(data.size() == 2 && data[0].byte == 0x55 && data[1].byte == 0xaa,
            "SCIF framing preserves byte order");
    require(data[0].format == SerialFormat{9600, 8, 2, SerialParity::none} &&
                data[1].format == SerialFormat{115200, 8, 1, SerialParity::even},
            "SCIF records framing before and after baud negotiation");
}
#ifndef _WIN32
struct Terminal {
    int fd = posix_openpt(O_RDWR | O_NOCTTY | O_NONBLOCK);
    ~Terminal() {
        if (fd >= 0)
            close(fd);
    }
};
void terminal() {
    Terminal pty;
    require(pty.fd >= 0 && grantpt(pty.fd) == 0 && unlockpt(pty.fd) == 0, "Open test PTY");
    const auto* name = ptsname(pty.fd);
    require(name != nullptr, "PTY name");
    std::vector<u8> rom(gii_sh4a.flash_bytes, 0xff);
    std::copy_n("CASIOWIN", 8, rom.begin() + 0x10000);
    rom[0] = 0xaf;
    rom[1] = 0xfe;
    rom[2] = 0;
    rom[3] = 9;
    Machine m(rom);
    m.set_sr(MD | IMASK);
    m.run(100);
    m.write(Scif::base, 2, 9);
    m.write(Scif::base + 4, 1, 11);
    m.write(Scif::base + 8, 2, 0x30);
    const auto start = m.cpu.cycles;
    const auto period = m.serial()->frame_cycles();
    {
        HostSerialLink link(m, name);
        require(m.cpu.cycles == start && m.serial_attached(), "Live host attach preserves CPU");
        constexpr std::array<u8, 1> input{0x12};
        require(write(pty.fd, input.data(), input.size()) == 1, "Write PTY peer");
        for (unsigned i = 0; i < 100 && link.stats().received == 0; ++i) {
            link.pump();
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        require(link.stats().received == 1, "Host serial receives PTY byte");
        m.run(period + 10);
        require(m.read(Scif::base + 0x14, 1) == 0x12, "Guest receives host byte");
        m.write(Scif::base + 0xc, 1, 0x34);
        m.run(period + 10);
        link.pump();
        pollfd ready{pty.fd, POLLIN, 0};
        u8 byte = 0;
        require(poll(&ready, 1, 1000) == 1 && read(pty.fd, &byte, 1) == 1 && byte == 0x34,
                "Guest byte reaches PTY peer");
        require(link.stats().sent == 1 && !link.stats().dropped, "Host byte counters");
    }
    require(!m.serial_attached() && m.serial()->control() == 0x30, "Unplug preserves SCIF");
    {
        HostSerialLink again(m, name);
        require(again.stats().sent == 0 && again.stats().received == 0,
                "No stale bytes on reattach");
        close(pty.fd);
        pty.fd = -1;
        bool disconnected = false;
        for (unsigned i = 0; i < 200 && !disconnected; ++i) {
            try {
                again.pump();
            } catch (const Fault&) {
                disconnected = true;
            }
            if (!disconnected)
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        require(disconnected, "Physical peer loss is reported");
    }
    require(!m.serial_attached(), "Physical disconnect releases guest endpoint");
}
#endif
} // namespace
int main() {
    try {
        frames();
#ifndef _WIN32
        terminal();
#endif
        std::cout << "Host serial frame and endpoint tests passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
