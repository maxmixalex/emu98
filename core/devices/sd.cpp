#include "emu98/machine.hpp"
namespace emu98 {
namespace {
void width(u32 off, unsigned n) {
    if (n != 2 || (off & 1) || off >= 0x100)
        throw Fault("SDHI requires aligned x16 register access");
}
std::array<u8, 16> csd() {
    std::array<u8, 16> b{};
    auto set = [&](unsigned hi, unsigned lo, u32 value) {
        for (unsigned i = lo; i <= hi; ++i)
            if (value & (1u << (i - lo)))
                b[15 - i / 8] |= u8(1u << (i % 8));
    };
    set(119, 112, 0x0e);
    set(103, 96, 0x32);
    set(95, 84, 0x5b5);
    set(83, 80, 9);
    set(73, 62, 1023);
    set(49, 47, 4);
    set(46, 46, 1);
    set(45, 39, 127);
    set(25, 22, 9);
    set(13, 13, 1);
    b[15] = 1;
    return b;
}
} // namespace
SdController::SdController(std::span<const u8> image) : image_(image.begin(), image.end()) {
    if (!image.empty() && image.size() != image_size)
        throw Fault("SDHI expects a 32 MiB SDSC image or no card");
}
std::span<const u8> SdController::fifo() const {
    switch (source_) {
    case TransferSource::none:
        return {};
    case TransferSource::scr:
        return std::span<const u8>(scr_).subspan(fifo_offset_, fifo_size_);
    case TransferSource::media:
        return std::span<const u8>(image_).subspan(fifo_offset_, fifo_size_);
    }
    throw Fault("Invalid SD transfer source");
}
void SdController::clear_transfer() {
    source_ = TransferSource::none;
    fifo_offset_ = fifo_size_ = pos_ = 0;
    info2_ &= ~0x100u;
}
u32 SdController::read(u32 off, unsigned n) {
    width(off, n);
    switch (off) {
    case 0x1c:
        return info1_ | (image_.empty() ? 0 : 0x20);
    case 0x1e:
        return info2_ | 0x2000;
    case 0x30: {
        const auto data = fifo();
        if (pos_ + 2 > data.size())
            throw Fault("SDHI FIFO underflow");
        u16 value = u16(u16(data[pos_]) << 8 | data[pos_ + 1]);
        pos_ += 2;
        if (pos_ == data.size()) {
            clear_transfer();
            info1_ |= 4;
        } else if (pos_ % block_size_ == 0)
            info2_ |= 0x100;
        return value;
    }
    default:
        if (off >= 0xc && off <= 0x1a)
            return response_[(off - 0xc) / 2];
        return regs_[off / 2];
    }
}
void SdController::write(u32 off, unsigned n, u32 value) {
    width(off, n);
    u16 v = u16(value);
    switch (off) {
    case 0x1c:
        info1_ &= v;
        return;
    case 0x1e:
        info2_ &= v;
        return;
    case 0xe0:
        if (!(v & 1)) {
            info1_ = info2_ = 0;
            response_.fill(0);
            app_ = ready_ = selected_ = false;
            clear_transfer();
        }
        break;
    case 8:
        if (v & 1) {
            clear_transfer();
            info1_ |= 4;
        }
        break;
    case 0x30:
        throw Fault("SDHI media is read-only");
    case 0xd8:
        if (v)
            throw Fault("SDHI DMA not modeled");
        break;
    default:
        break;
    }
    regs_[off / 2] = v;
    if (!off)
        command(v);
}
void SdController::response_short(u32 v) {
    response_.fill(0);
    response_[0] = u16(v);
    response_[1] = u16(v >> 16);
}
void SdController::response_long(const std::array<u8, 16>& b) {
    for (int i = 0; i < 8; ++i) {
        const int p = 13 - 2 * i;
        response_[i] = u16((p >= 0 ? u16(b[p]) << 8 : 0) | b[p + 1]);
    }
}
void SdController::command(u16 word) {
    u32 arg = regs_[2] | (u32(regs_[3]) << 16);
    unsigned cmd = word & 63;
    bool app = app_;
    app_ = false;
    if (trace_.size() < 1024)
        trace_.push_back({word, arg, app});
    response_.fill(0);
    info1_ &= ~5u;
    info2_ &= ~0x17fu;
    clear_transfer();
    if (cmd == 0) {
        selected_ = ready_ = false;
        info1_ |= 1;
        return;
    }
    if (image_.empty()) {
        info2_ |= 0x40;
        return;
    }
    if (app) {
        if (cmd == 41) {
            ready_ = true;
            response_short(0x80ff8000);
            info1_ |= 1;
            return;
        }
        if (selected_ && cmd == 6) {
            response_short(0x900);
            info1_ |= 1;
            return;
        }
        if (selected_ && cmd == 51) {
            response_short(0x900);
            source_ = TransferSource::scr;
            fifo_size_ = u32(scr_.size());
            block_size_ = 8;
            info2_ |= 0x100;
            info1_ |= 1;
            return;
        }
    }
    switch (cmd) {
    case 8:
        response_short(arg & 0xfff);
        break;
    case 55:
        app_ = true;
        response_short(0x120);
        break;
    case 2:
    case 10:
        if (!ready_) {
            info2_ |= 0x40;
            return;
        }
        response_long({0x7f, 'V', 'S', 'I', 'M', 'S', 'D', '0', 0x10, 0, 0, 0, 1, 0x11, 1, 1});
        break;
    case 3:
        response_short(0x00010600);
        break;
    case 9:
        response_long(csd());
        break;
    case 7:
        selected_ = arg == 0x10000;
        [[fallthrough]];
    case 13:
        response_short(selected_ ? 0x900 : 0x700);
        break;
    case 16:
        response_short(arg == 512 ? 0x900 : 0x20000000);
        break;
    case 12:
        response_short(0x900);
        info1_ |= 4;
        break;
    case 17:
    case 18: {
        u32 count = cmd == 17 ? 1 : regs_[5];
        if (!count || count > 128 || !selected_ || regs_[0x26 / 2] != 512 || arg % 512 ||
            u64(arg) + u64(count) * 512 > image_.size()) {
            response_short(0x80000000);
            info2_ |= 8;
            return;
        }
        source_ = TransferSource::media;
        fifo_offset_ = arg;
        fifo_size_ = count * 512;
        block_size_ = 512;
        sectors_read_ += count;
        info2_ |= 0x100;
        response_short(0x900);
        break;
    }
    case 24:
    case 25:
    case 32:
    case 33:
    case 38:
        response_short(0x04000000);
        info2_ |= 8;
        return;
    default:
        info2_ |= 0x40;
        return;
    }
    info1_ |= 1;
}
} // namespace emu98
