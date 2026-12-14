#include "emu98/scif.hpp"

#include <algorithm>

namespace emu98 {
u64 Scif::after(u64 now, u64 delta) {
    if (delta >= never - now)
        throw Fault("SCIF deadline overflow");
    return now + delta;
}
u32 Scif::baud() const noexcept {
    const u64 divisor = (sh3_ ? 16ull : 32ull) * (1ull << (2 * (mode_ & 3))) * (u64(rate_) + 1);
    return u32(peripheral_hz_ / divisor);
}
SerialFormat Scif::format() const noexcept {
    const auto parity = (mode_ & 0x20) ? ((mode_ & 0x10) ? SerialParity::odd : SerialParity::even)
                                       : SerialParity::none;
    return {baud(), (mode_ & 0x40) ? 7u : 8u, (mode_ & 8) ? 2u : 1u, parity};
}
u64 Scif::frame_cycles() const noexcept {
    const unsigned bits =
        1 + ((mode_ & 0x40) ? 7 : 8) + ((mode_ & 0x20) ? 1 : 0) + ((mode_ & 8) ? 2 : 1);
    const u64 divisor = (sh3_ ? 16ull : 32ull) * (1ull << (2 * (mode_ & 3))) * (u64(rate_) + 1);
    return (ips_ * divisor * bits + peripheral_hz_ - 1) / peripheral_hz_;
}
unsigned Scif::rx_trigger() const noexcept {
    constexpr unsigned levels[] = {1, 4, 8, 14};
    constexpr unsigned sh3_levels[] = {1, 16, 32, 48};
    return (sh3_ ? sh3_levels : levels)[(fifo_control_ >> 6) & 3];
}
unsigned Scif::tx_trigger() const noexcept {
    constexpr unsigned levels[] = {8, 4, 2, 0};
    constexpr unsigned sh3_levels[] = {32, 16, 8, 0};
    return (sh3_ ? sh3_levels : levels)[(fifo_control_ >> 4) & 3];
}
u64 Scif::deadline() const noexcept {
    return clock_enabled_ ? std::min({rx_deadline_, tx_deadline_, idle_deadline_}) : never;
}
u64 Scif::snapshot_deadline(u64 deadline, u64 now) const {
    if (clock_enabled_ || deadline == never)
        return deadline;
    return after(now, deadline - frozen_at_);
}
void Scif::configure_clock(u64 hz, bool enabled, u64 now) {
    if (!hz || hz > 1'000'000'000)
        throw Fault("Invalid SCIF peripheral clock");
    if (hz == peripheral_hz_ && enabled == clock_enabled_)
        return;
    advance(now);
    const auto old_now = clock_now(now);
    const auto rebase = [&](u64 deadline) {
        if (deadline == never)
            return never;
        const auto remaining = deadline - old_now;
        // Scale remaining time rather than restarting the current frame.
        // The quotient/remainder calculation avoids multiplying a long delay
        // by the full clock frequency.
        const auto whole = remaining / hz;
        const auto tail = ((remaining % hz) * peripheral_hz_ + hz - 1) / hz;
        if (whole > (never - tail) / peripheral_hz_)
            throw Fault("SCIF clock transition overflow");
        return after(now, whole * peripheral_hz_ + tail);
    };
    const auto rx = rebase(rx_deadline_), tx = rebase(tx_deadline_), idle = rebase(idle_deadline_);
    rx_deadline_ = rx;
    tx_deadline_ = tx;
    idle_deadline_ = idle;
    peripheral_hz_ = hz;
    clock_enabled_ = enabled;
    frozen_at_ = now;
}
bool Scif::rx_irq() const noexcept {
    return ((control_ & 0x40) && (status_ & rdf)) ||
           ((control_ & (sh3_ ? 0x140u : 0x40u)) && (status_ & dr));
}
bool Scif::tx_irq() const noexcept {
    return (control_ & 0x80) && (status_ & tdfe);
}
bool Scif::error_irq() const noexcept {
    return sh3_ ? ((control_ & 0x440u) && (status_ & 0x200u)) : ((control_ & 0x48) && line_status_);
}
bool Scif::irq() const noexcept {
    return rx_irq() || tx_irq() || error_irq();
}
void Scif::arm(u64 now) {
    if (!receiving()) {
        rx_deadline_ = idle_deadline_ = never;
        incoming_.clear();
    } else if (!incoming_.empty() && rx_deadline_ == never) {
        rx_deadline_ = after(now, frame_cycles());
    }
    if (!transmitting()) {
        tx_deadline_ = never;
    } else if (!tx_.empty() && tx_deadline_ == never) {
        tx_deadline_ = after(now, frame_cycles());
    }
}
void Scif::receive_byte(u8 byte, u64 now) {
    if (!receiving())
        return;
    if (rx_.size() == capacity()) {
        if (sh3_)
            status_ |= 0x200u;
        else
            line_status_ |= 1;
        return;
    }
    rx_.push_back(byte);
    if (rx_.size() >= rx_trigger())
        status_ |= rdf;
    // A short packet must become visible even below the FIFO threshold.
    idle_deadline_ = after(now, 4 * frame_cycles());
}
void Scif::advance(u64 now) {
    while (deadline() != never && deadline() <= now) {
        const auto at = deadline();
        if (rx_deadline_ == at) {
            rx_deadline_ = never;
            const auto byte = incoming_.front();
            incoming_.pop_front();
            receive_byte(byte, at);
        }
        if (tx_deadline_ == at) {
            if (connected_ && !(fifo_control_ & 1) && outgoing_.size() == host_limit)
                throw Fault("SCIF host output queue full; drain serial output");
            tx_deadline_ = never;
            const auto byte = tx_.front();
            tx_.pop_front();
            if (fifo_control_ & 1)
                receive_byte(byte, at);
            else if (connected_)
                outgoing_.push_back({byte, format()});
            if (tx_.size() <= tx_trigger())
                status_ |= tdfe;
            if (tx_.empty())
                status_ |= tend;
        }
        if (idle_deadline_ == at) {
            idle_deadline_ = never;
            if (!rx_.empty())
                status_ |= dr;
        }
        arm(at);
    }
}
void Scif::inject(std::span<const u8> bytes, u64 now) {
    advance(now);
    if (!connected_ || !external_receiver_available())
        throw Fault("SCIF receiver not available to external transport");
    if (bytes.size() > host_limit - incoming_.size())
        throw Fault("SCIF host input queue limit");
    incoming_.insert(incoming_.end(), bytes.begin(), bytes.end());
    arm(now);
}
std::vector<SerialFrame> Scif::drain_frames() {
    std::vector<SerialFrame> frames(outgoing_.begin(), outgoing_.end());
    outgoing_.clear();
    return frames;
}
std::vector<u8> Scif::drain() {
    std::vector<u8> bytes;
    bytes.reserve(outgoing_.size());
    for (const auto& frame : outgoing_)
        bytes.push_back(frame.byte);
    outgoing_.clear();
    return bytes;
}
void Scif::disconnect() noexcept {
    connected_ = false;
    incoming_.clear();
    outgoing_.clear();
    rx_deadline_ = never;
}
bool Scif::has_guest_state() const noexcept {
    return mode_ != 0 || control_ != 0 || status_ != (tend | tdfe) || read_flags_ != 0 ||
           fifo_control_ != 0 || line_status_ != 0 || rate_ != 0xff || !rx_.empty() ||
           !tx_.empty() || tx_deadline_ != never || idle_deadline_ != never;
}
u32 Scif::read(u32 offset, unsigned width, u64 now) {
    advance(now);
    if (width == 1) {
        if (offset == 4)
            return rate_;
        if (offset == 0x14) {
            if (rx_.empty())
                return 0;
            const auto byte = rx_.front();
            rx_.pop_front();
            if (rx_.empty())
                idle_deadline_ = never;
            return byte;
        }
    } else if (width == 2) {
        switch (offset) {
        case 0:
            return mode_;
        case 8:
            return control_;
        case 0x10:
            read_flags_ |= status_;
            return status_;
        case 0x18:
            return fifo_control_;
        case 0x1c:
            return (u32(tx_.size()) << 8) | u32(rx_.size());
        case 0x24:
            return line_status_;
        default:
            break;
        }
    }
    throw Fault("Unsupported SCIF register read or width");
}
void Scif::write(u32 offset, unsigned width, u32 value, u64 now) {
    advance(now);
    if (width == 1) {
        if (offset == 4)
            rate_ = u8(value);
        else if (offset == 0x0c) {
            if (tx_.size() == capacity() || (fifo_control_ & 4))
                throw Fault("SCIF transmit FIFO unavailable");
            tx_.push_back(u8(value));
            status_ &= ~tend;
            if (tx_.size() > tx_trigger())
                status_ &= ~tdfe;
        } else
            throw Fault("Unsupported SCIF byte write");
    } else if (width == 2) {
        switch (offset) {
        case 0:
            if (value & ~0x7bu)
                throw Fault("Unsupported SCIF serial mode");
            mode_ = u16(value);
            break;
        case 8:
            if (value & ~u32(valid_control()))
                throw Fault("Unsupported SCIF clock or control mode");
            control_ = u16(value);
            break;
        case 0x10:
            status_ &= u16(value | ~read_flags_);
            read_flags_ &= status_;
            if (rx_.size() >= rx_trigger())
                status_ |= rdf;
            break;
        case 0x18:
            if (value & 8)
                throw Fault("SCIF hardware flow control is not modeled");
            fifo_control_ = u16(value & 0x7f7);
            if (value & 2) {
                rx_.clear();
                status_ &= ~(rdf | dr);
                rx_deadline_ = idle_deadline_ = never;
            }
            if (value & 4) {
                tx_.clear();
                status_ |= tend | tdfe;
                tx_deadline_ = never;
            }
            break;
        case 0x24:
            line_status_ &= u16(value);
            break;
        default:
            throw Fault("Unsupported SCIF register write");
        }
    } else
        throw Fault("Unsupported SCIF access width");
    status_ &= valid_status();
    arm(clock_now(now));
}
} // namespace emu98
