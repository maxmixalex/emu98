#include "emu98/machine.hpp"
#include <algorithm>
namespace emu98 {
namespace {
constexpr u16 vbint = 0x8000, dvst = 0x1000, ctrt = 0x800, bemp = 0x400, brdy = 0x100, valid = 8,
              frdy = 0x2000, bval = 0x8000, bclr = 0x4000;
unsigned fifo_select(u32 o) {
    switch (o & ~3u) {
    case 0x14:
        return 0x20;
    case 0x18:
        return 0x28;
    case 0x1c:
        return 0x2c;
    default:
        return 0;
    }
}
void check_width(unsigned n) {
    if (n != 1 && n != 2 && n != 4)
        throw Fault("invalid USB FIFO width");
}
} // namespace
std::uint16_t UsbController::summary() const {
    return u16(flags_ | ((regs_[0x46 / 2] & regs_[0x36 / 2]) ? brdy : 0) |
               ((regs_[0x4a / 2] & regs_[0x3a / 2]) ? bemp : 0));
}
bool UsbController::ready() const {
    if (byte_controller_)
        return attached_ && !(regs_[0x60 / 2] & 1);
    return attached_ && (regs_[0] & 0x411) == 0x411;
}
bool UsbController::irq() const {
    if (byte_controller_)
        return (byte_flags0() & regs_[0x34 / 2] & ~regs_[0x44 / 2]) ||
               (byte_flags1() & regs_[0x38 / 2] & ~regs_[0x48 / 2] & 7u);
    return (summary() & regs_[0x30 / 2] & 0xff00) != 0;
}
bool UsbController::irq_secondary() const {
    return byte_controller_ && ((byte_flags0() & regs_[0x34 / 2] & regs_[0x44 / 2]) ||
                                (byte_flags1() & regs_[0x38 / 2] & regs_[0x48 / 2] & 7u));
}
void UsbController::connect(bool on) {
    if (attached_ == on)
        return;
    attached_ = on;
    active_ = false;
    if (byte_controller_) {
        regs_[0x1c / 2] |= 1;
        if (!on) {
            pipes_ = {};
            state_ = stage_ = speed_ = config_ = 0;
            control_bytes_ = 0;
            control_complete_ = false;
            regs_[0x18 / 2] = 0;
            regs_[0x30 / 2] = 0;
        }
        return;
    }
    flags_ |= vbint;
    if (!on) {
        state_ = stage_ = speed_ = config_ = 0;
        control_bytes_ = 0;
        control_complete_ = false;
        regs_[0x50 / 2] = 0;
        pipes_ = {};
        for (unsigned a : {0x46, 0x48, 0x4a})
            regs_[a / 2] = 0;
        for (unsigned a = 0x90; a <= 0xa2; a += 2)
            regs_[a / 2] = 0;
    }
}
void UsbController::power_off() {
    if (byte_controller_) {
        regs_[0x60 / 2] = 1;
        pipes_ = {};
        active_ = false;
        state_ = stage_ = speed_ = config_ = 0;
        control_bytes_ = 0;
        control_complete_ = false;
        regs_[0x18 / 2] = 0;
        return;
    }
    // Module power-off drops the pull-up but does not remove the cable.
    regs_[0] &= 0xffefu;
    active_ = false;
    flags_ = state_ = stage_ = speed_ = config_ = 0;
    control_bytes_ = 0;
    control_complete_ = false;
    pipes_ = {};
    for (unsigned a : {0x50, 0x46, 0x48, 0x4a, 0x20, 0x28, 0x2c, 0x64})
        regs_[a / 2] = 0;
    for (unsigned a = 0x90; a <= 0xa2; a += 2)
        regs_[a / 2] = 0;
}
void UsbController::reset_bus() {
    if (!ready())
        throw Fault("USB device is not attached and enabled");
    if (byte_controller_) {
        active_ = false;
        state_ = 0x10;
        stage_ = config_ = 0;
        speed_ = 2;
        control_bytes_ = 0;
        control_complete_ = false;
        pipes_ = {};
        regs_[0x18 / 2] = 0x80;
        regs_[0x30 / 2] = 0;
        return;
    }
    active_ = false;
    flags_ = dvst;
    state_ = 0x10;
    stage_ = 0;
    speed_ = 2;
    config_ = 0;
    control_bytes_ = 0;
    control_complete_ = false;
    // A bus reset clears endpoint state, not the driver's programmed
    // DCP configuration. gint sets these before receiving the reset event.
    const auto dcp_maxp = pipes_[0].maxp;
    const auto dcp_cfg = pipes_[0].cfg;
    pipes_ = {};
    pipes_[0].maxp = dcp_maxp;
    pipes_[0].cfg = dcp_cfg;
    for (unsigned a : {0x50, 0x46, 0x48, 0x4a, 0x20, 0x28, 0x2c, 0x64})
        regs_[a / 2] = 0;
    for (unsigned a = 0x90; a <= 0xa2; a += 2)
        regs_[a / 2] = 0;
}
UsbController::Pipe& UsbController::fifo(u32 sel) {
    unsigned i = regs_[sel / 2] & 15;
    if (i >= pipes_.size())
        throw Fault("invalid USB FIFO pipe");
    return pipes_[i];
}
UsbController::Pipe& UsbController::window() {
    unsigned i = regs_[0x64 / 2] & 15;
    if (!i || i >= pipes_.size())
        throw Fault("invalid USB PIPESEL");
    return pipes_[i];
}
u32 UsbController::fifo_read(u32 sel, unsigned n) {
    check_width(n);
    auto& p = fifo(sel);
    if (p.rx.empty())
        throw Fault("USB FIFO underflow");
    auto count = std::min<std::size_t>(p.rx.size(), n);
    u32 v = 0;
    for (unsigned i = 0; i < count; ++i)
        v |= u32(p.rx[i]) << (8 * ((regs_[sel / 2] & 0x100) ? n - 1 - i : i));
    p.rx.erase(p.rx.begin(), p.rx.begin() + count);
    return v;
}
void UsbController::fifo_write(u32 sel, unsigned n, u32 v) {
    check_width(n);
    auto& p = fifo(sel);
    if (p.valid || p.tx.size() + n > 2048)
        throw Fault("USB TX buffer busy or overflow");
    for (unsigned i = 0; i < n; ++i)
        p.tx.push_back(u8(v >> (8 * ((regs_[sel / 2] & 0x100) ? n - 1 - i : i))));
    unsigned cap = p.cfg & 0x100 ? ((p.buf >> 10 & 31) + 1) * 64 : p.maxp & 0x7ff;
    if (cap && p.tx.size() >= cap)
        p.valid = true;
}
u32 UsbController::read(u32 off, unsigned n) {
    if (byte_controller_)
        return byte_read(off, n);
    if (auto sel = fifo_select(off))
        return fifo_read(sel, n);
    // CG100 samples the status pair with one big-endian longword load.
    if (n == 4 && off == 4)
        return (read(4, 2) << 16) | regs_[3];
    if (n != 2 || (off & 1) || off >= 0x100)
        throw Fault("unsupported USB register read");
    switch (off) {
    case 0:
    case 2:
    case 0xc:
    case 0x20:
    case 0x28:
    case 0x2c:
    case 0x30:
    case 0x32:
    case 0x36:
    case 0x38:
    case 0x3a:
    case 0x3c:
    case 0x42:
    case 0x46:
    case 0x48:
    case 0x4a:
    case 0x4c:
    case 0x4e:
    case 0x50:
    case 0x54:
    case 0x56:
    case 0x58:
    case 0x5a:
    case 0x64:
    case 0xc2:
        return regs_[off / 2];
    case 4:
        return ready() ? 1 : 0;
    case 8:
        return (regs_[4] & ~7u) | speed_;
    case 0x22:
    case 0x2a:
    case 0x2e: {
        auto& p = fifo(off - 2);
        return u32(p.rx.size()) | (p.valid ? bval : frdy);
    }
    case 0x40:
        return summary() | state_ | stage_ | (attached_ ? 0x80 : 0);
    case 0x5c:
        return pipes_[0].cfg;
    case 0x5e:
        return pipes_[0].maxp;
    case 0x60:
        return pipes_[0].ctr | (control_complete_ ? 4 : 0);
    case 0x68:
        return (regs_[0x64 / 2] & 15) ? window().cfg : 0;
    case 0x6a:
        return (regs_[0x64 / 2] & 15) ? window().buf : 0;
    case 0x6c:
        return (regs_[0x64 / 2] & 15) ? window().maxp : 0;
    case 0x6e:
        return (regs_[0x64 / 2] & 15) ? window().peri : 0;
    default:
        if (off >= 0x90 && off <= 0xa2)
            return regs_[off / 2];
        if (off >= 0x70 && off <= 0x80)
            return pipes_[1 + (off - 0x70) / 2].ctr;
        throw Fault("unsupported USB register read offset " + std::to_string(off));
    }
}
void UsbController::ctr(Pipe& p, u16 v, bool dcp) {
    p.ctr = (p.ctr & 0x40) | (v & 3);
    if (v & 0x100)
        p.ctr &= ~0x40u;
    if (v & 0x80)
        p.ctr |= 0x40;
    if (!dcp && (v & 0x200)) {
        p.tx.clear();
        p.rx.clear();
        p.valid = false;
    }
}
void UsbController::write(u32 off, unsigned n, u32 v) {
    if (byte_controller_) {
        byte_write(off, n, v);
        return;
    }
    if (auto sel = fifo_select(off)) {
        fifo_write(sel, n, v);
        return;
    }
    if (n != 2 || (off & 1) || off >= 0x100)
        throw Fault("unsupported USB register write");
    u16 a = u16(v);
    switch (off) {
    case 0:
    case 2:
    case 8:
    case 0xc:
    case 0x20:
    case 0x28:
    case 0x2c:
    case 0x30:
    case 0x32:
    case 0x36:
    case 0x38:
    case 0x3a:
    case 0x3c:
    case 0x64:
    case 0xc2:
        regs_[off / 2] = a;
        return;
    case 0x22:
    case 0x2a:
    case 0x2e: {
        auto& p = fifo(off - 2);
        if (a & bclr) {
            p.tx.clear();
            p.rx.clear();
            p.valid = false;
        }
        if (a & bval)
            p.valid = true;
        return;
    }
    case 0x42:
    case 0x46:
    case 0x48:
    case 0x4a:
        regs_[off / 2] &= a;
        return;
    case 0x4c:
        // Clear frame overrun/CRC error flags; frame number is read-only.
        regs_[off / 2] &= u16(a | 0x07ffu);
        return;
    case 0x40:
        flags_ &= a;
        return;
    case 0x5c:
        pipes_[0].cfg = a;
        return;
    case 0x5e:
        pipes_[0].maxp = a;
        return;
    case 0x60:
        ctr(pipes_[0], a, true);
        if (a & 4)
            control_complete_ = true;
        return;
    case 0x68:
        if (regs_[0x64 / 2] & 15)
            window().cfg = a;
        return;
    case 0x6a:
        if (regs_[0x64 / 2] & 15)
            window().buf = a;
        return;
    case 0x6c:
        if (regs_[0x64 / 2] & 15)
            window().maxp = a;
        return;
    case 0x6e:
        if (regs_[0x64 / 2] & 15)
            window().peri = a;
        return;
    default:
        // Transaction counter registers are saved and cleared by gint.
        // Transfer-count timing is not modeled by this packet-level controller.
        if (off >= 0x90 && off <= 0xa2) {
            if ((off & 3u) == 0) {
                if (a & 0x100u)
                    regs_[off / 2 + 1] = 0;
                regs_[off / 2] = a & 0x200u;
            } else {
                regs_[off / 2] = a;
            }
            return;
        }
        if (off >= 0x70 && off <= 0x80) {
            ctr(pipes_[1 + (off - 0x70) / 2], a, false);
            return;
        }
        throw Fault("unsupported USB register write offset " + std::to_string(off));
    }
}
void UsbController::setup(u8 bm, u8 req, u16 value, u16 index, u16 length) {
    if (!ready() || !state_)
        throw Fault("USB device not reset");
    if (stage_)
        throw Fault("previous USB control stage incomplete");
    if (byte_controller_) {
        // SET_ADDRESS and SET_CONFIGURATION are automatically processed by the UDC.
        if (!bm && !index && !length && req == 5 && value <= 127) {
            state_ = value ? 0x20 : 0x10;
            return;
        }
        if (!bm && !index && !length && req == 9 && value <= 1) {
            config_ = value;
            state_ = value ? 0x30 : 0x20;
            return;
        }
        pipes_[0] = {};
        pipes_[5] = {};
        pipes_[5].rx = {bm,         req,
                        u8(value),  u8(value >> 8),
                        u8(index),  u8(index >> 8),
                        u8(length), u8(length >> 8)};
        regs_[0x30 / 2] &= ~1u;
        regs_[0x18 / 2] = u16((regs_[0x18 / 2] & ~7u) | 8u);
        stage_ = length ? (bm & 0x80 ? 1 : 3) : 5;
        control_bytes_ = 0;
        control_complete_ = false;
        return;
    }
    regs_[0x54 / 2] = u16(req << 8 | bm);
    regs_[0x56 / 2] = value;
    regs_[0x58 / 2] = index;
    regs_[0x5a / 2] = length;
    pipes_[0].tx.clear();
    pipes_[0].rx.clear();
    pipes_[0].valid = false;
    control_bytes_ = 0;
    control_complete_ = false;
    // The pipe controller handles SET_ADDRESS itself. No firmware-generated
    // endpoint-zero reply is needed; the new address is announced through DVST.
    if (!bm && req == 5 && !index && !length && value <= 127 && state_ != 0x30) {
        regs_[0x50 / 2] = value;
        state_ = value ? 0x20 : 0x10;
        flags_ |= dvst;
        return;
    }
    stage_ = length ? (bm & 0x80 ? 1 : 3) : 5;
    flags_ |= ctrt | valid;
}
std::vector<u8> UsbController::take_in(unsigned pipe) {
    if (byte_controller_)
        return byte_take_in(pipe);
    if (!ready() || pipe >= pipes_.size())
        throw Fault("invalid USB IN token");
    auto& p = pipes_[pipe];
    if (pipe && (state_ != 0x30 || !(p.cfg & 0x10) || !(p.cfg & 0xc000)))
        throw Fault("unconfigured USB IN pipe");
    if ((p.ctr & 3) >= 2)
        throw Fault("USB STALL IN");
    if ((p.ctr & 3) != 1 || !p.valid)
        throw UsbNak{};
    auto n = std::min<std::size_t>(p.maxp & 0x7ff, p.tx.size());
    if (!n && !p.tx.empty())
        throw Fault("invalid USB maximum packet size");
    std::vector<u8> result(p.tx.begin(), p.tx.begin() + n);
    p.tx.erase(p.tx.begin(), p.tx.begin() + n);
    p.ctr ^= 0x40;
    if (p.tx.empty()) {
        p.valid = false;
        regs_[0x4a / 2] |= u16(1u << pipe);
    }
    if (!pipe)
        control_bytes_ += n;
    return result;
}
void UsbController::control_read_status() {
    if (byte_controller_) {
        if (stage_ != 1 || !control_complete_ || pipes_[0].valid)
            throw Fault("byte USB control read status not ready");
        stage_ = 2;
        regs_[0x18 / 2] |= 4;
        return;
    }
    if (stage_ != 1 || !control_bytes_ || (pipes_[0].ctr & 3) != 1 || pipes_[0].valid)
        throw Fault("USB control read status not ready");
    stage_ = 2;
    flags_ |= ctrt;
}
void UsbController::finish_read_status() {
    if (byte_controller_) {
        // The hardware ACKs the zero-byte OUT; firmware may mask EP0oTS.
        if (stage_ != 2)
            throw Fault("byte USB control status handler incomplete");
        stage_ = 0;
        control_complete_ = false;
        return;
    }
    if (stage_ != 2 || !control_complete_ || (flags_ & ctrt))
        throw Fault("USB control status handler incomplete");
    stage_ = 0;
    control_complete_ = false;
}
void UsbController::control_write_status() {
    if (byte_controller_) {
        // Automatically handled requests have already completed their status.
        if (!stage_)
            return;
        if (stage_ != 5 || !byte_take_in(0).empty())
            throw Fault("byte USB control write status not armed");
        stage_ = 0;
        control_complete_ = false;
        return;
    }
    if (stage_ != 5 || !control_complete_ || (pipes_[0].ctr & 3) != 1)
        throw Fault("USB control write status not armed");
    auto req = regs_[0x54 / 2] >> 8, bm = regs_[0x54 / 2] & 255;
    if (!bm) {
        if (req == 5) {
            regs_[0x50 / 2] = regs_[0x56 / 2] & 127;
            state_ = regs_[0x50 / 2] ? 0x20 : 0x10;
            flags_ |= dvst;
        } else if (req == 9) {
            config_ = regs_[0x56 / 2] & 255;
            state_ = config_ ? 0x30 : 0x20;
            flags_ |= dvst;
        }
    }
    stage_ = 0;
    control_complete_ = false;
}
void UsbController::bulk_out(u8 endpoint, std::span<const u8> data) {
    if (byte_controller_) {
        byte_bulk_out(endpoint, data);
        return;
    }
    if (!ready() || state_ != 0x30)
        throw Fault("USB not configured");
    for (unsigned i = 1; i < pipes_.size(); ++i) {
        auto& p = pipes_[i];
        if ((p.cfg & 0xc01fu) != (0x4000u | (endpoint & 15u)))
            continue;
        if ((p.ctr & 3) >= 2)
            throw Fault("USB STALL OUT");
        if ((p.ctr & 3) != 1 || !p.rx.empty())
            throw UsbNak{};
        if (data.empty() || data.size() > (p.maxp & 0x7ff))
            throw Fault("invalid USB OUT packet length");
        p.rx.assign(data.begin(), data.end());
        p.ctr ^= 0x40;
        if ((p.cfg & 0x80) && data.size() < (p.maxp & 0x7ff))
            p.ctr &= ~3u;
        regs_[0x46 / 2] |= u16(1u << i);
        return;
    }
    throw Fault("unconfigured USB OUT endpoint");
}
} // namespace emu98
