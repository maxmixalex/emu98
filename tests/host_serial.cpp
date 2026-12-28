#include "emu98/host_serial.hpp"
#include "emu98/runtime.hpp"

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

#ifndef _WIN32
namespace emu98 {
// A delayed wake (>= 8.34 ms at 30 MHz) can consume the whole 250k
// quantum at nominal speed. Drive the first slice at exactly 2 ms on the
// owner thread, then let the ordinary scheduler drain the FIFO.
struct RuntimeTestClock {
    static void first_slice(SessionRuntime& runtime) {
        runtime.call([&runtime](Session&) {
            runtime.running_ = true;
            runtime.reset_clock();
            runtime.slice(runtime.last_slice_ + std::chrono::milliseconds(2));
        });
    }
};
} // namespace emu98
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
    m.write(0xa4150000, 4, 0x8f011113); // Native LINK nominal P-clock.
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
        require(link.execution_budget(period, true) == period, "Idle physical link stays nominal");
        constexpr std::array<u8, 8> burst{1, 2, 3, 4, 5, 6, 7, 8};
        require(write(pty.fd, burst.data(), burst.size()) == std::ssize(burst), "Write PTY burst");
        for (unsigned i = 0; i < 100 && link.stats().received < 9; ++i) {
            link.pump();
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        // A just-written physical frame must finish before acceleration starts.
        for (unsigned i = 0; i < 100 && link.execution_budget(period, true) == period; ++i) {
            link.pump();
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        require(link.stats().received == 9 && link.execution_budget(period, false) == period &&
                    link.execution_budget(8 * period, true) == 8 * period &&
                    link.execution_budget(period, true) == 4 * period,
                "Only buffered physical input enables bounded acceleration");
        m.run(period * burst.size() + 10);
        for (const auto expected : burst)
            require(m.read(Scif::base + 0x14, 1) == expected, "Physical burst byte order");
        require(link.execution_budget(period, true) == period && !link.stats().dropped,
                "Acceleration stops after physical buffer drained");
        // Simulate the owner having nearly a full software input queue when
        // another physical burst arrives. Consume only the available byte,
        // leaving the remaining bytes in the OS TTY queue until room exists.
        std::vector<u8> queued(Scif::host_limit - 1, 0x79);
        m.serial_inject(queued);
        constexpr std::array<u8, 4> extra{0x91, 0x92, 0x93, 0x94};
        require(write(pty.fd, extra.data(), extra.size()) == std::ssize(extra),
                "Write PTY burst at input queue limit");
        for (unsigned i = 0; i < 100 && link.stats().received == 9; ++i) {
            link.pump();
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        require(link.stats().received == 10 && m.serial()->incoming() == Scif::host_limit,
                "Physical reads are limited by available software queue capacity");
        link.pump();
        require(link.stats().received == 10 && m.serial()->incoming() == Scif::host_limit,
                "Full queue leaves unread bytes with the operating system");
        m.run(period * extra.size() + 10);
        for (unsigned i = 0; i < extra.size(); ++i)
            require(m.read(Scif::base + 0x14, 1) == 0x79, "Existing queued data stays ordered");
        for (unsigned i = 0; i < 100 && link.stats().received < 13; ++i) {
            link.pump();
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        require(link.stats().received == 13 && !link.stats().dropped &&
                    m.serial()->incoming() == Scif::host_limit - 1,
                "Physical queue resumes reading after guest time advances");
    }
    require(!m.serial_attached() && m.serial()->control() == 0x30, "Unplug preserves SCIF");
    {
        HostSerialLink again(m, name);
        require(again.stats().sent == 0 && again.stats().received == 0,
                "No stale bytes on reattach");
        m.serial_inject(std::vector<u8>(Scif::host_limit, 0x55));
        require(m.serial()->incoming() == Scif::host_limit, "Full queue before peer loss");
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
void paced_runtime() {
    Terminal pty;
    require(pty.fd >= 0 && grantpt(pty.fd) == 0 && unlockpt(pty.fd) == 0, "Open runtime PTY");
    const auto* name = ptsname(pty.fd);
    require(name != nullptr, "Runtime PTY name");
    std::vector<u8> rom(gii_sh4a.flash_bytes, 0xff);
    std::copy_n("CASIOWIN", 8, rom.begin() + 0x10000);
    rom[0] = 0xaf;
    rom[1] = 0xfe;
    rom[2] = 0;
    rom[3] = 9;
    auto machine = std::make_unique<Machine>(rom);
    machine->set_sr(MD | IMASK);
    machine->write(Scif::base, 2, 9);
    // At 9600 baud an eight-byte burst can be shorter than a single 2 ms
    // owner-thread scheduling budget on some hosts. Use 1200 baud here so
    // a burst spans several slices without exceeding the guest FIFO.
    machine->write(Scif::base + 4, 1, 95);
    machine->write(Scif::base + 8, 2, 0x30);
    SessionRuntime runtime{Session(std::move(machine))};
    runtime.connect_host_serial(name, true);
    require(runtime.observation().physical_serial && !runtime.observation().physical_accelerated,
            "Physical attachment is published while paused");
    const auto unchanged = runtime.observation().cpu.cycles;
    bool refused = false;
    try {
        runtime.call([](Session& session) { session.restart(); });
    } catch (const Fault&) {
        refused = true;
    }
    require(refused && runtime.observation().cpu.cycles == unchanged,
            "Cannot replace attached machine under host link");
    constexpr std::array<u8, 8> payload{0xab, 0xcd, 3, 4, 5, 6, 7, 8};
    require(write(pty.fd, payload.data(), payload.size()) == std::ssize(payload),
            "Send paced runtime burst");
    // Pausing may monitor the port, but must not execute guest cycles or consume
    // pending input. The exact same burst must arrive after resuming.
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    const auto paused = runtime.observation();
    require(paused.physical_serial && !paused.running && paused.fault.empty() &&
                paused.cpu.cycles == unchanged && !paused.physical_stats.received &&
                !paused.physical_pending_input,
            "Paused physical runtime does not execute or consume input");
    RuntimeTestClock::first_slice(runtime);
    runtime.start(400); // Physical cable remains nominal except received-buffer budget.
    for (unsigned i = 0; i < 500; ++i) {
        const auto obs = runtime.observation();
        if (obs.physical_stats.received == payload.size() && obs.physical_boost_cycles &&
            !obs.physical_pending_input && !obs.physical_accelerated)
            break;
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    runtime.pause();
    const auto result = runtime.observation();
    require(result.physical_stats.received == payload.size() && result.physical_boost_cycles &&
                !result.physical_stats.dropped && !result.physical_pending_input &&
                !result.physical_accelerated,
            "Real runtime accelerates buffered input and then returns to nominal");
    const auto actual = runtime.call([](Session& session) {
        std::array<u8, 8> bytes{};
        for (auto& byte : bytes)
            byte = u8(session.machine().read(Scif::base + 0x14, 1));
        return bytes;
    });
    require(actual == payload, "Paced physical runtime exact received bytes");
    runtime.set_host_acceleration(false);
    const auto boost = result.physical_boost_cycles;
    require(write(pty.fd, payload.data(), payload.size()) == std::ssize(payload),
            "Send nonaccelerated burst");
    runtime.start();
    for (unsigned i = 0; i < 500 && runtime.observation().physical_stats.received < 16; ++i)
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    require(runtime.observation().physical_stats.received == 16 &&
                runtime.observation().physical_boost_cycles == boost,
            "Disabled acceleration never boosts incoming data");
    close(pty.fd);
    pty.fd = -1;
    for (unsigned i = 0; i < 500 && runtime.observation().physical_serial; ++i)
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    require(!runtime.observation().physical_serial && !runtime.observation().running &&
                !runtime.observation().fault.empty(),
            "Peer loss pauses and detaches runtime");
    runtime.call([](Session& session) { session.restart(); });

    Terminal paused_pty;
    require(paused_pty.fd >= 0 && grantpt(paused_pty.fd) == 0 && unlockpt(paused_pty.fd) == 0,
            "Open paused runtime PTY");
    const auto* paused_name = ptsname(paused_pty.fd);
    require(paused_name != nullptr, "Paused runtime PTY name");
    runtime.connect_host_serial(paused_name, false);
    const auto before_loss = runtime.observation().cpu.cycles;
    close(paused_pty.fd);
    paused_pty.fd = -1;
    for (unsigned i = 0; i < 500 && runtime.observation().physical_serial; ++i)
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    const auto lost = runtime.observation();
    require(!lost.physical_serial && !lost.running && !lost.fault.empty() &&
                lost.cpu.cycles == before_loss && lost.physical_port.empty(),
            "Paused peer loss detaches without executing guest cycles");
    runtime.call([](Session& session) { session.restart(); });

    Terminal replacement_pty;
    require(replacement_pty.fd >= 0 && grantpt(replacement_pty.fd) == 0 &&
                unlockpt(replacement_pty.fd) == 0,
            "Open replacement runtime PTY");
    const auto* replacement_name = ptsname(replacement_pty.fd);
    require(replacement_name != nullptr, "Replacement runtime PTY name");
    runtime.connect_host_serial(replacement_name, false);
    require(runtime.observation().physical_serial && runtime.observation().fault.empty(),
            "Paused runtime reconnects after peer loss");
    runtime.disconnect_host_serial();
    require(!runtime.observation().physical_serial && runtime.observation().fault.empty(),
            "Normal paused detach does not report a fault");
}

#endif
} // namespace
int main() {
    try {
        frames();
#ifndef _WIN32
        terminal();
        paced_runtime();
#endif
        std::cout << "Host serial frame and endpoint tests passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
