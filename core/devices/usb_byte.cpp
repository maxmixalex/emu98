#include "emu98/machine.hpp"
#include <utility>

namespace emu98 {
// SH7705 USB function module, hardware manual section 18. The SH7337
// firmware accesses the same byte registers. Model host tokens and FIFO
// ownership, not a device-specific USB descriptor or file protocol.
// Reuse serialized buffers: 0=EP0, 5=SETUP, 4/7=EP1 banks,
// 3/6=EP2 banks, 8=EP3. EP1 valid persists until RDFN, even after reading.
u16 UsbController::byte_flags0() const {
    return u16(regs_[0x18 / 2] | (pipes_[4].valid ? 0x40 : 0) |
               (!pipes_[3].valid || !pipes_[6].valid ? 0x10 : 0));
}
u16 UsbController::byte_flags1() const {
    return u16(regs_[0x1c / 2] | (attached_ ? 8 : 0));
}
u32 UsbController::byte_read(u32 off, unsigned width) {
    if (width != 1)
        throw Fault("unsupported byte USB access width");
    auto pop = [](Pipe& p) -> u32 {
        if (p.rx.empty())
            throw Fault("byte USB RX FIFO underflow");
        const auto v = p.rx.front();
        p.rx.erase(p.rx.begin());
        return v;
    };
    switch (off) {
    case 4:
        return pop(pipes_[0]);
    case 8:
        return pop(pipes_[5]);
    case 0xc:
        return pop(pipes_[4]);
    case 0x18:
        return byte_flags0();
    case 0x1c:
        return byte_flags1();
    case 0x28:
        return pipes_[0].buf;
    case 0x2c:
        return (pipes_[0].valid ? 1u : 0u) |
               (pipes_[3].valid || pipes_[6].valid ? 0x10u : 0u) |
               (pipes_[8].valid ? 0x20u : 0u);
    case 0x3c:
        return pipes_[4].buf;
    case 0x30:
    case 0x34:
    case 0x38:
    case 0x40:
    case 0x44:
    case 0x48:
    case 0x60:
        return regs_[off / 2];
    default:
        throw Fault("unsupported byte USB register read " + std::to_string(off));
    }
}
void UsbController::byte_write(u32 off, unsigned width, u32 value) {
    if (width != 1)
        throw Fault("unsupported byte USB access width");
    const auto v = u8(value);
    auto push = [v](Pipe& p, std::size_t limit) {
        if (p.valid || p.tx.size() >= limit)
            throw Fault("byte USB TX FIFO busy or overflow");
        p.tx.push_back(v);
    };
    auto& tx = pipes_[3].valid ? pipes_[6] : pipes_[3];
    switch (off) {
    case 0:
        push(pipes_[0], 8);
        return;
    case 0x10:
        push(tx, 64);
        return;
    case 0x14:
        push(pipes_[8], 8);
        return;
    case 0x18:
        regs_[off / 2] &= v;
        return;
    case 0x1c:
        regs_[off / 2] &= v & 7u;
        return;
    case 0x20:
        if (v & 1)
            pipes_[0].valid = true;
        if (v & 2) {
            pipes_[0].rx.clear();
            pipes_[0].buf = 0;
        }
        if (v & 4) {
            pipes_[5].rx.clear();
            control_complete_ = true; // setup FIFO released for data/status
        }
        if (v & 0x10) {
            if (tx.valid)
                throw Fault("byte USB TX buffers full");
            tx.valid = true;
        }
        if (v & 0x20) {
            pipes_[4] = std::move(pipes_[7]);
            pipes_[7] = {};
        }
        if (v & 0x40)
            pipes_[8].valid = true;
        return;
    case 0x24:
        if (v & 1) {
            pipes_[0].tx.clear();
            pipes_[0].valid = false;
        }
        if (v & 2) {
            pipes_[0].rx.clear();
            pipes_[0].buf = 0;
        }
        if (v & 0x10)
            pipes_[3] = pipes_[6] = {};
        if (v & 0x20)
            pipes_[4] = pipes_[7] = {};
        if (v & 0x40)
            pipes_[8] = {};
        return;
    case 0x30:
        regs_[off / 2] = v & 15u;
        return;
    case 0x34:
    case 0x44:
        regs_[off / 2] = v;
        return;
    case 0x38:
    case 0x48:
        regs_[off / 2] = v & 7u;
        return;
    case 0x40:
        if (v & 3)
            throw Fault("byte USB DMA requests not implemented");
        regs_[off / 2] = 0;
        return;
    case 0x60:
        regs_[off / 2] = v & 1u;
        return;
    default:
        throw Fault("unsupported byte USB register write " + std::to_string(off));
    }
}
std::vector<u8> UsbController::byte_take_in(unsigned pipe) {
    if (!ready() || (pipe != 0 && pipe != 3 && pipe != 8))
        throw Fault("invalid byte USB IN token");
    if (pipe && state_ != 0x30)
        throw Fault("byte USB not configured");
    const auto stall = pipe == 0 ? 1u : pipe == 3 ? 4u : 8u;
    if (regs_[0x30 / 2] & stall)
        throw Fault("byte USB STALL IN");
    auto& p = pipes_[pipe];
    if (!p.valid || (!pipe && !control_complete_)) {
        if (pipe == 8)
            regs_[0x1c / 2] |= 4;
        else
            regs_[0x18 / 2] |= pipe ? 0x20 : 2;
        throw UsbNak{};
    }
    auto data = std::move(p.tx);
    p = {};
    if (!pipe) {
        regs_[0x18 / 2] |= 1;
        control_bytes_ += data.size();
    } else if (pipe == 3) {
        pipes_[3] = std::move(pipes_[6]);
        pipes_[6] = {};
    } else
        regs_[0x1c / 2] |= 2;
    return data;
}
void UsbController::byte_bulk_out(u8 endpoint, std::span<const u8> data) {
    if (!ready() || state_ != 0x30 || endpoint != 1 || data.size() > 64)
        throw Fault("invalid byte USB OUT token");
    if (regs_[0x30 / 2] & 2)
        throw Fault("byte USB STALL OUT");
    auto& p = pipes_[4].valid ? pipes_[7] : pipes_[4];
    if (p.valid)
        throw UsbNak{};
    p.rx.assign(data.begin(), data.end());
    p.buf = u16(data.size());
    p.valid = true;
}
} // namespace emu98
