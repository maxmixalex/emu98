#include "emu98/machine.hpp"

#include <algorithm>
namespace emu98 {
namespace {
void width(u32 off, unsigned n) {
    if (n != 2 || (off & 1) || off >= 0x100)
        throw Fault("SDHI requires aligned x16 register access");
}
std::array<u8, 16> csd(u64 size, bool writable) {
    std::array<u8, 16> b{};
    auto set = [&](unsigned hi, unsigned lo, u32 value) {
        for (unsigned i = lo; i <= hi; ++i)
            if (value & (1u << (i - lo)))
                b[15 - i / 8] |= u8(1u << (i % 8));
    };
    set(119, 112, 0x0e);
    set(103, 96, 0x32);
    set(95, 84, 0x5b5);
    unsigned block = 9, mult = 4;
    if (size > 2ull * 1024 * 1024 * 1024) {
        set(127, 126, 1); // CSD version 2 (SDHC)
        set(83, 80, 9);
        set(69, 48, u32(size / (512 * 1024) - 1));
    } else {
        while (size / (u64{1} << (block + mult + 2)) > 4096) {
            if (mult < 7)
                ++mult;
            else
                ++block;
        }
        set(83, 80, block);
        set(79, 79, block > 9 ? 1u : 0u);
        set(73, 62, u32(size / (u64{1} << (block + mult + 2)) - 1));
        set(49, 47, mult);
    }
    set(46, 46, 1);
    set(45, 39, 127);
    set(25, 22, block);
    set(21, 21, block > 9 ? 1u : 0u);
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
SdController::SdController(SparseSdImage image, bool writable)
    : sparse_(std::move(image)), writable_(writable) {}
SdController::SdController(std::shared_ptr<FileSdImage> image)
    : file_(std::move(image)), writable_(file_ && file_->writable()) {
    if (!file_)
        throw Fault("Missing file-backed SD image");
}
std::string SdController::media_digest() const {
    return file_ ? file_->digest() : sparse_ ? sparse_->digest() : sha256(image_);
}
void SdController::flush_media() const {
    if (file_)
        file_->flush();
}
void SdController::export_file_image(const std::filesystem::path& path,
                                     const FileSdImage::Progress& progress) const {
    if (!file_ || busy())
        throw Fault("Export requires an idle file-backed SD card");
    file_->export_image(path, progress);
}
void SdController::read_media(u64 offset, std::span<u8> out) const {
    if (file_) {
        file_->read(offset, out);
        return;
    }
    if (sparse_) {
        sparse_->read(offset, out);
        return;
    }
    if (offset > image_.size() || out.size() > image_.size() - offset)
        throw Fault("SD media read outside capacity");
    std::copy_n(image_.begin() + std::size_t(offset), out.size(), out.begin());
}
void SdController::apply_media_changes(const SdSectorChanges& changes) {
    if (!present() || !writable_ || busy() || file_write_blocked_)
        throw Fault("SD editing requires an idle, writable card");
    if (changes.empty())
        return;
    for (const auto& [lba, sector] : changes) {
        (void)sector;
        if (lba >= capacity() / 512)
            throw Fault("SD edit outside media capacity");
    }
    if (file_) {
        file_->apply_sector_changes(changes);
    } else if (sparse_) {
        auto staged = *sparse_;
        for (const auto& [lba, sector] : changes)
            if (!staged.write(lba * 512, sector))
                throw Fault("SD copy-backed media exhausted its resident storage");
        sparse_ = std::move(staged);
    } else {
        // Bounds and resources have been checked before this non-throwing copy.
        for (const auto& [lba, sector] : changes)
            std::copy(sector.begin(), sector.end(), image_.begin() + std::size_t(lba * 512));
    }
    modified_ = true;
    ++media_change_count_;
    cached_sector_.reset();
}
void SdController::set_inserted(bool inserted) {
    if (inserted_ == inserted)
        return;
    inserted_ = inserted;
    clear_transfer();
    response_.fill(0);
    app_ = ready_ = selected_ = four_bit_ = false;
    written_blocks_ = 0;
    info1_ &= ~5u;
    info2_ &= ~0x37fu;
    // SDHI INFO1 card-remove and card-insert are latched status bits. Keep
    // unacknowledged card events even when the physical detect level changes.
    info1_ |= inserted ? 0x10u : 0x08u;
}
void SdController::clear_transfer() {
    source_ = TransferSource::none;
    fifo_offset_ = 0;
    fifo_size_ = pos_ = 0;
    block_size_ = 512;
    info2_ &= ~0x300u;
    write_block_.fill(0);
    cached_sector_.reset();
}
u32 SdController::read(u32 off, unsigned n) {
    width(off, n);
    switch (off) {
    case 0x1c:
        return info1_ | (present() ? 0x20 : 0) | (present() && writable_ ? 0x80 : 0);
    case 0x1e:
        return info2_ | 0x2080;
    case 0x30: {
        if (source_ == TransferSource::none || source_ == TransferSource::media_write ||
            pos_ + 2 > fifo_size_)
            throw Fault("SDHI FIFO underflow");
        std::array<u8, 2> data{};
        try {
            if (source_ == TransferSource::scr)
                std::copy_n(scr_.begin() + pos_, 2, data.begin());
            else if (source_ == TransferSource::status) {
                // SD Status [511:510] DAT_BUS_WIDTH. No protected area or
                // performance class is advertised by the emulated card.
                if (!pos_ && four_bit_)
                    data[0] = 0x80;
            } else if (source_ == TransferSource::written) {
                data[0] = u8(written_blocks_ >> (24 - pos_ * 8));
                data[1] = u8(written_blocks_ >> (16 - pos_ * 8));
            } else if (file_) {
                // The hardware FIFO exposes halfwords, but the backing file is
                // read once per sector, not once per guest MMIO access.
                const u64 offset = fifo_offset_ + pos_;
                const u64 sector = offset & ~u64{511};
                if (cached_sector_ != sector) {
                    file_->read(sector, read_sector_);
                    cached_sector_ = sector;
                }
                std::copy_n(read_sector_.begin() + std::size_t(offset - sector), 2, data.begin());
            } else
                read_media(fifo_offset_ + pos_, data);
        } catch (const Fault&) {
            // Preserve the diagnostic and let the user detach the failed media.
            clear_transfer();
            info2_ |= 8;
            throw;
        }
        const u16 value = u16(u16(data[0]) << 8 | data[1]);
        pos_ += 2;
        // Count media sectors actually delivered, not commands that may be stopped.
        if (source_ == TransferSource::media && pos_ % 512 == 0)
            ++sectors_read_;
        if (pos_ == fifo_size_) {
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
            app_ = ready_ = selected_ = four_bit_ = false;
            written_blocks_ = 0;
            regs_[0xd8 / 2] = 0;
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
    case 0xd8: // CC_EXT_MODE: DMA request enable
        if (v & ~2u)
            throw Fault("Unsupported SDHI extended mode bits");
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
    const auto block_offset = pos_ % 512;
    write_block_[block_offset] = u8(value >> 8);
    write_block_[block_offset + 1] = u8(value);
    pos_ += 2;
    // Only commit full sectors; reset/stop discards the incomplete sector.
    if (pos_ % 512 == 0) {
        try {
            const u64 offset = fifo_offset_ + pos_ - 512;
            std::array<u8, 512> previous{};
            read_media(offset, previous);
            if (write_block_ != previous) {
                if (file_) {
                    if (file_write_blocked_)
                        throw Fault("External SD write refused in disposable transaction");
                    file_->write(offset, write_block_);
                } else if (sparse_) {
                    if (!sparse_->write(offset, write_block_)) {
                        clear_transfer();
                        info2_ |= 8;
                        return;
                    }
                } else {
                    std::copy(write_block_.begin(), write_block_.end(),
                              image_.begin() + std::size_t(offset));
                }
                modified_ = true;
            }
        } catch (const Fault&) {
            // The previous complete sectors remain committed. Never leave a
            // failed final sector at pos_ == fifo_size_ with an active FIFO.
            clear_transfer();
            info2_ |= 8;
            throw;
        }
        ++sectors_written_;
        ++written_blocks_;
        ++media_change_count_;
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
    if (trace_.size() == 1024)
        trace_.pop_front();
    trace_.push_back({word, arg, app});
    response_.fill(0);
    info1_ &= ~5u;
    info2_ &= ~0x37fu;
    clear_transfer();
    if (cmd == 0) {
        selected_ = ready_ = four_bit_ = false;
        written_blocks_ = 0;
        info1_ |= 1;
        return;
    }
    if (!present()) {
        info2_ |= 0x40;
        return;
    }
    if (app) {
        if (cmd == 41) {
            // SDHC is ready only when the host advertises high-capacity support.
            ready_ = !high_capacity() || (arg & 0x40000000u);
            response_short(0x00ff8000u | (ready_ ? 0x80000000u : 0u) |
                           (ready_ && high_capacity() ? 0x40000000u : 0u));
            info1_ |= 1;
            return;
        }
        // SD Physical Layer §4.3.9: only defined application commands
        // acknowledge APP_CMD. Others retain the ordinary CMD meaning.
        if (selected_ &&
            (cmd == 6 || cmd == 13 || cmd == 22 || cmd == 23 || cmd == 42 || cmd == 51)) {
            u32 status = 0x920; // TRAN, READY_FOR_DATA, APP_CMD
            if (cmd == 6) {
                if (arg & 1)
                    status |= 1u << 22; // Reserved data bus width.
                else
                    four_bit_ = (arg & 2) != 0;
            } else if (cmd == 13 || cmd == 22 || cmd == 51) {
                source_ = cmd == 13   ? TransferSource::status
                          : cmd == 22 ? TransferSource::written
                                      : TransferSource::scr;
                fifo_size_ = block_size_ = cmd == 13 ? 64 : cmd == 22 ? 4 : u32(scr_.size());
                info2_ |= 0x100;
            }
            response_short(status);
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
        response_short(selected_ ? 0x920 : 0x120);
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
        response_long(csd(capacity(), writable_));
        break;
    case 7:
        selected_ = arg == 0x10000 && (!high_capacity() || ready_);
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
        if (writing && file_write_blocked_)
            throw Fault("External SD write refused in disposable transaction");
        if (writing && !writable_) {
            response_short(0x04000000);
            info2_ |= 8;
            return;
        }
        u32 count = cmd == 17 || cmd == 24 ? 1 : regs_[5];
        const u64 offset = high_capacity() ? u64(arg) * 512 : arg;
        if (!count || count > 128 || !selected_ || regs_[0x26 / 2] != 512 || offset % 512 ||
            offset + u64(count) * 512 > capacity()) {
            response_short(0x80000000);
            info2_ |= 8;
            return;
        }
        if (writing)
            written_blocks_ = 0;
        source_ = writing ? TransferSource::media_write : TransferSource::media;
        fifo_offset_ = offset;
        fifo_size_ = count * 512;
        block_size_ = 512;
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
