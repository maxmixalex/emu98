#pragma once
#include "emu98/types.hpp"

#include <deque>
#include <limits>
#include <span>
#include <vector>

namespace emu98 {
enum class SerialParity : u8 { none, even, odd };
struct SerialFormat {
    u32 baud;
    unsigned data_bits, stop_bits;
    SerialParity parity;
    bool operator==(const SerialFormat&) const = default;
};
struct SerialFrame {
    u8 byte;
    SerialFormat format;
};
// SH7305 SCIF0 and SH3 SCIF2 asynchronous byte transport. No DMA, electrical
// signals or protocol emulation. Clock frequencies are reference models.
class Scif {
  public:
    static constexpr u32 base = 0xa4410000;
    static constexpr u32 event = 0xc00;
    static constexpr u64 never = std::numeric_limits<u64>::max();
    static constexpr std::size_t fifo_size = 16, host_limit = 65536;
    explicit Scif(u64 model_ips, bool sh3 = false) : ips_(model_ips), sh3_(sh3) {
        if (!ips_ || ips_ > 1'000'000'000)
            throw Fault("Invalid SCIF model clock");
    }
    u32 read(u32 offset, unsigned width, u64 now);
    void write(u32 offset, unsigned width, u32 value, u64 now);
    void advance(u64 now);
    // Effective byte-clock calibration, derived from the applied CPG state.
    // Preserve pending work when a module clock is divided or stopped.
    void configure_clock(u64 hz, bool enabled, u64 now);
    u64 deadline() const noexcept;
    u64 frame_cycles() const noexcept;
    u32 baud() const noexcept;
    SerialFormat format() const noexcept;
    bool irq() const noexcept;
    bool rx_irq() const noexcept;
    bool tx_irq() const noexcept;
    bool error_irq() const noexcept;
    bool receiving() const noexcept {
        return (control_ & 0x10) && !(fifo_control_ & 2);
    }
    bool external_receiver_available() const noexcept {
        return clock_enabled_ && receiving() && !(fifo_control_ & 1);
    }
    void inject(std::span<const u8> bytes, u64 now);
    void inject_frames(std::span<const SerialFrame> frames, u64 now);
    std::vector<u8> drain();
    std::vector<SerialFrame> drain_frames();
    // Unplug only the external wire; leave guest registers and FIFOs intact.
    void connect() noexcept {
        connected_ = true;
    }
    bool connected() const noexcept {
        return connected_;
    }
    void disconnect() noexcept;
    bool has_guest_state() const noexcept;
    u16 mode() const noexcept {
        return mode_;
    }
    u16 control() const noexcept {
        return control_;
    }
    std::size_t incoming() const noexcept {
        return incoming_.size();
    }
    bool transmit_pending() const noexcept {
        return !tx_.empty() || !outgoing_.empty();
    }
    std::size_t outgoing() const noexcept {
        return outgoing_.size();
    }

  private:
    friend class SnapshotCodec;
    bool connected_ = false;
    u64 peripheral_hz_ = 14'745'600;
    bool clock_enabled_ = true;
    u64 frozen_at_ = 0;
    u64 snapshot_deadline(u64 deadline, u64 now) const;
    u64 clock_now(u64 now) const noexcept {
        return clock_enabled_ ? now : frozen_at_;
    }
    static constexpr u16 tend = 0x40, tdfe = 0x20, rdf = 2, dr = 1;
    static constexpr u16 er = 0x80, fer = 8, per = 4;
    static constexpr u16 status_mask = tend | tdfe | rdf | dr | er | fer | per;
    u64 ips_;
    bool sh3_;
    std::size_t capacity() const noexcept {
        return sh3_ ? 64u : fifo_size;
    }
    u16 valid_status() const noexcept {
        return u16(status_mask | (sh3_ ? 0x200u : 0u));
    }
    u16 valid_control() const noexcept {
        return sh3_ ? 0x7f8u : 0xf8u;
    }
    u16 mode_ = 0, control_ = 0, status_ = tend | tdfe, read_flags_ = 0;
    u16 fifo_control_ = 0, line_status_ = 0;
    u8 rate_ = 0xff;
    u64 rx_deadline_ = never, tx_deadline_ = never, idle_deadline_ = never;
    std::deque<u8> rx_, tx_;
    std::deque<SerialFrame> incoming_, outgoing_;
    bool transmitting() const noexcept {
        return (control_ & 0x20) && !(fifo_control_ & 4);
    }
    u64 bit_cycles(unsigned bits) const noexcept;
    unsigned rx_trigger() const noexcept;
    unsigned tx_trigger() const noexcept;
    static u64 after(u64 now, u64 delta);
    void arm(u64 now);
    void receive_byte(u8 byte, u64 now, u16 errors = 0);
    void receive_frame(const SerialFrame&, u64 now);
};
} // namespace emu98
