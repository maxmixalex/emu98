#pragma once
#include "emu98/machine.hpp"

#include <chrono>
#include <memory>
#include <string>

namespace emu98 {
// Exclusive, nonblocking (bounded on Windows) COM/TTY endpoint. The host
// UART handles electrical framing; the guest SCIF remains the protocol owner.
class HostSerialPort {
  public:
    explicit HostSerialPort(const std::string& path);
    ~HostSerialPort();
    HostSerialPort(const HostSerialPort&) = delete;
    HostSerialPort& operator=(const HostSerialPort&) = delete;
    void configure(SerialFormat format);
    std::size_t read(std::span<u8> bytes);
    std::size_t write(std::span<const u8> bytes);
    bool output_idle();

  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
struct HostSerialStats {
    u64 sent = 0, received = 0, dropped = 0;
};
// Owner-thread only. The machine must outlive the link; detach before
// replacing, restoring, or restarting it. Never serializes host state.
class HostSerialLink {
  public:
    HostSerialLink(Machine& machine, const std::string& path);
    ~HostSerialLink();
    HostSerialLink(const HostSerialLink&) = delete;
    HostSerialLink& operator=(const HostSerialLink&) = delete;
    void pump();
    // Check for port/peer failure without transferring bytes or advancing the guest.
    void check_connection();
    // A physical peer has its own clock. Only accelerate while there is
    // input already received from that peer; never accelerate a wire wait.
    u64 execution_budget(u64 nominal, bool accelerate);
    const HostSerialStats& stats() const noexcept {
        return stats_;
    }
    SerialFormat format() const noexcept {
        return format_;
    }

  private:
    Machine& machine_;
    HostSerialPort port_;
    SerialFormat format_{9600, 8, 2, SerialParity::none};
    std::deque<SerialFrame> pending_;
    HostSerialStats stats_;
    std::chrono::steady_clock::time_point last_write_{};
};
} // namespace emu98
