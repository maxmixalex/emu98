#include "emu98/machine.hpp"

#include <algorithm>
namespace emu98 {
namespace {
void width(u32 off, unsigned n) {
    if (n != 2 || (off & 1) || off >= 0x100)
        throw Fault("SDHI requires aligned x16 register access");
}
std::array<u8, 16> csd(std::size_t size, bool writable) {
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
    set(73, 62, u32(size / (32 * 1024) - 1));
    set(49, 47, 4);
    set(46, 46, 1);
    set(45, 39, 127);
    set(25, 22, 9);
    set(13, 13, writable ? 0u : 1u);
    b[15] = 1;
    return b;
}
} // namespace
std::vector<u8> make_sd_image(std::size_t size) {
    if (!SdController::supported_size(size))
        throw Fault("Unsupported SDSC image capacity");
    std::vector<u8> image(size);
    constexpr u32 start = 32;
    const u32 sectors = u32(size / 512) - start;
    constexpr unsigned cluster_sectors = 4;
    // FAT16 requires at least 4085 and fewer than 65525 data clusters.
    // 128 MiB: use 8-sector clusters to leave ample room below the limit.
    const unsigned cluster = size == SdController::max_image_size ? 8 : cluster_sectors;
    const unsigned fat_sectors = (sectors / cluster + 2 + 255) / 256;
    const u32 clusters = (sectors - 1 - 2 * fat_sectors - 32) / cluster;
    if (clusters < 4085 || clusters >= 65525 || fat_sectors * 256 < clusters + 2)
        throw Fault("Invalid FAT16 geometry");
    const auto put16 = [&](std::size_t offset, u16 value) {
        image[offset] = u8(value);
        image[offset + 1] = u8(value >> 8);
    };
    const auto put32 = [&](std::size_t offset, u32 value) {
        put16(offset, u16(value));
        put16(offset + 2, u16(value >> 16));
    };
    const auto signature = [&](std::size_t base) {
        image[base + 510] = 0x55;
        image[base + 511] = 0xaa;
    };
    constexpr unsigned partition = 446, boot = start * 512;
    // Standard FAT16 partition, with 32 sectors/track, 64 heads, LBA bounds.
    image[partition + 1] = 1;
    image[partition + 2] = 1;
    image[partition + 4] = 0x06;
    const u32 last = start + sectors - 1;
    const u32 cylinder = last / (32 * 64);
    image[partition + 5] = u8((last / 32) % 64);
    image[partition + 6] = u8((last % 32 + 1) | ((cylinder >> 2) & 0xc0));
    image[partition + 7] = u8(cylinder);
    put32(partition + 8, start);
    put32(partition + 12, sectors);
    signature(0);
    image[boot] = 0xeb;
    image[boot + 1] = 0x3c;
    image[boot + 2] = 0x90;
    std::copy_n("MSDOS5.0", 8, image.begin() + boot + 3);
    put16(boot + 11, 512);
    image[boot + 13] = u8(cluster);
    put16(boot + 14, 1);
    image[boot + 16] = 2;
    put16(boot + 17, 512);
    if (sectors <= 0xffffu)
        put16(boot + 19, u16(sectors));
    else
        put32(boot + 32, sectors);
    image[boot + 21] = 0xf8;
    put16(boot + 22, u16(fat_sectors));
    put16(boot + 24, 32);
    put16(boot + 26, 64);
    put32(boot + 28, start);
    image[boot + 36] = 0x80;
    image[boot + 38] = 0x29;
    put32(boot + 39, 0x45393801);
    std::copy_n("NO NAME    ", 11, image.begin() + boot + 43);
    std::copy_n("FAT16   ", 8, image.begin() + boot + 54);
    signature(boot);
    for (unsigned fat : {start + 1, start + 1 + fat_sectors}) {
        put16(fat * 512, 0xfff8);
        put16(fat * 512 + 2, 0xffff);
    }
    return image;
}
SdController::SdController(std::span<const u8> image, bool writable)
    : image_(image.begin(), image.end()), writable_(writable && !image.empty()) {
    if (!image.empty() && !supported_size(image.size()))
        throw Fault("SDHI expects a 16, 32, 64 or 128 MiB SDSC image or no card");
}
std::span<const u8> SdController::fifo() const {
    switch (source_) {
    case TransferSource::none:
    case TransferSource::media_write:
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
    info2_ &= ~0x300u;
    write_block_.fill(0);
}
u32 SdController::read(u32 off, unsigned n) {
    width(off, n);
    switch (off) {
    case 0x1c:
        return info1_ | (image_.empty() ? 0 : 0x20) | (writable_ ? 0x80 : 0);
    case 0x1e:
        return info2_ | 0x2080;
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
        write_fifo(v);
        return;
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
void SdController::write_fifo(u16 value) {
    if (!writable_ || source_ != TransferSource::media_write || pos_ + 2 > fifo_size_)
        throw Fault("SDHI FIFO write outside an active writable transfer");
    auto offset = pos_ % 512;
    write_block_[offset] = u8(value >> 8);
    write_block_[offset + 1] = u8(value);
    pos_ += 2;
    // Only commit full sectors; reset/stop discards the incomplete sector.
    if (pos_ % 512 == 0) {
        auto dest = image_.begin() + fifo_offset_ + pos_ - 512;
        if (!std::equal(write_block_.begin(), write_block_.end(), dest)) {
            std::copy(write_block_.begin(), write_block_.end(), dest);
            modified_ = true;
        }
        ++sectors_written_;
        write_block_.fill(0);
        if (pos_ == fifo_size_) {
            clear_transfer();
            info1_ |= 4;
        } else {
            info2_ |= 0x200;
        }
    }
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
    info2_ &= ~0x37fu;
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
        if (selected_ && (cmd == 6 || cmd == 23 || cmd == 42)) {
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
        response_long(csd(image_.size(), writable_));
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
    case 18:
    case 24:
    case 25: {
        const bool writing = cmd == 24 || cmd == 25;
        if (writing && !writable_) {
            response_short(0x04000000);
            info2_ |= 8;
            return;
        }
        u32 count = cmd == 17 || cmd == 24 ? 1 : regs_[5];
        if (!count || count > 128 || !selected_ || regs_[0x26 / 2] != 512 || arg % 512 ||
            u64(arg) + u64(count) * 512 > image_.size()) {
            response_short(0x80000000);
            info2_ |= 8;
            return;
        }
        source_ = writing ? TransferSource::media_write : TransferSource::media;
        fifo_offset_ = arg;
        fifo_size_ = count * 512;
        block_size_ = 512;
        if (!writing)
            sectors_read_ += count;
        info2_ |= writing ? 0x200 : 0x100;
        response_short(0x900);
        break;
    }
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
