// SPDX-License-Identifier: GPL-3.0-only
#include "emu98/classpad_bw.hpp"

#include <algorithm>

namespace emu98::classpad_bw {
namespace {
constexpr u32 fl = 0xa44b0000;
constexpr u32 cmt = 0xa4000070;
constexpr u32 column = 0xb4004000;
constexpr u32 rows = 0xb400c000;
constexpr unsigned page_size = 512 + 16, page_count = 32768;
bool flash_port(u32 a, unsigned width) {
    return (width == 4 && !(a & 3) && a >= fl && a <= fl + 40) || (width == 1 && a == fl + 44);
}
bool display_clock(u32 a, unsigned width) {
    return (width == 2 && !(a & 1) && a >= 0xa44c0000 && a <= 0xa44c0004) ||
           (width == 1 && (a == 0xa44c0006 || a == 0xa44c0008 || a == 0xa44c0020));
}
bool display_control(u32 a, unsigned width) {
    return width == 1 && (a & ~0x13u) == 0xb7000000;
}
unsigned control_index(u32 a) {
    return (a & 3) + ((a & 16) >> 2);
}
} // namespace

void Probe::attach_nand_9873(std::vector<u8> pages) {
    if (!map_.sh7291_init || cpu_.cycles || terminal_ || !nand_.pages.empty())
        throw Fault("NAND requires a fresh SH7291 probe");
    if (pages.size() != page_count * page_size)
        throw Fault("Expected 32768 raw NAND pages of 512+16 bytes");
    nand_.pages = std::move(pages);
}

// SH7291 small-page flash controller. FLDATAR returns the ID low byte
// first, whereas the word FIFO is consumed as big-endian bytes. Only
// completed, read-only, single-page transfers are exposed to the guest.
void Probe::nand_transfer() {
    auto& r = nand_.regs;
    const auto mode = r[1], command = r[2], address = r[3], count = r[5];
    if (!(r[0] & 8) || !(mode & 0x10000) || (mode & 0x220000))
        throw Fault("Unsupported NAND operation or chip select");
    if (command == 0xff && !count) {
        r[4] = 0;
    } else if (command == 0x90 && mode == 0x110000 && !address && count == 2) {
        r[4] = 0x7398;
    } else if ((command == 0x50 || command == 0 || command == 1) && mode == 0x061d0000) {
        const auto page = address >> 8;
        const auto start = (address & 255) + (command == 0x50 ? 512u : command * 256);
        const auto limit = command == 0x50 ? page_size : 512u;
        if (page >= page_count || start >= limit || !count || count > limit - start || (count & 3))
            throw Fault("Invalid NAND page read");
        nand_.cursor = page * page_size + start;
        nand_.left = count / 4;
    } else {
        throw Fault("Unsupported read-only NAND command");
    }
    r[11] = 2;
}

// The 3.06 delay loop programs CKS=3 and polls CMF. Use the SH 16-bit
// compare timer divisors with one model cycle per peripheral clock.
void Probe::sync_cmt() {
    if (!cmt_.running)
        return;
    const u64 divisor = 8ull << (2 * (cmt_.status & 3));
    const auto ticks = (cpu_.cycles - cmt_.origin) / divisor;
    cmt_.origin += ticks * divisor;
    const auto first = u64(u16(cmt_.compare - cmt_.count)) + 1;
    if (ticks < first) {
        cmt_.count = u16(cmt_.count + ticks);
        return;
    }
    cmt_.status |= 0x80;
    cmt_.count = u16((ticks - first) % (u64(cmt_.compare) + 1));
}

std::optional<u32> Probe::sh7291_read(u32 a, unsigned width) {
    if (width == 1 && a == column)
        return panel_cursor_;
    if (width == 1 && a >= rows && a < rows + lcd_height)
        return display_ram_[(a - rows) * lcd_stride + panel_cursor_];
    if (display_clock(a, width))
        return boot_registers_[a];
    if (display_control(a, width))
        return lcd_control_[control_index(a)];
    if (width == 2 && !(a & 3) && a >= cmt && a <= cmt + 12) {
        sync_cmt();
        switch (a - cmt) {
        case 0:
            return cmt_.running;
        case 4:
            return cmt_.status;
        case 8:
            return cmt_.count;
        default:
            return cmt_.compare;
        }
    }
    if (nand_.pages.empty() || !flash_port(a, width))
        return {};
    const auto offset = a - fl;
    if (offset == 20)
        return nand_.regs[5] | (std::min(255u, nand_.left) << 16);
    if (offset == 36) {
        if (!nand_.left)
            throw Fault("NAND data FIFO empty");
        --nand_.left;
        u32 result = 0;
        for (int i = 0; i < 4; ++i)
            result = (result << 8) | nand_.pages.at(nand_.cursor++);
        return result;
    }
    if (offset == 40)
        throw Fault("NAND ECC FIFO unavailable");
    return nand_.regs[offset / 4];
}

bool Probe::sh7291_write(u32 a, unsigned width, u32 value) {
    // OS 3.06 copies 20 vertical strips of 240 bytes with one column
    // selector write per strip. Each byte covers eight horizontal pixels.
    if (width == 1 && a == column) {
        if (value >= lcd_stride)
            throw Fault("LCD column outside panel");
        panel_cursor_ = value;
    } else if (width == 1 && a >= rows && a < rows + lcd_height) {
        display_ram_[(a - rows) * lcd_stride + panel_cursor_] = u8(value);
        ++panel_writes_;
    } else if (display_clock(a, width)) {
        boot_registers_[a] = value;
    } else if (display_control(a, width)) {
        lcd_control_[control_index(a)] = u8(value);
    } else if (width == 2 && !(a & 3) && a >= cmt && a <= cmt + 12) {
        sync_cmt();
        switch (a - cmt) {
        case 0:
            if (value & ~1u)
                throw Fault("Unknown CMT channel");
            if (!cmt_.running)
                cmt_.origin = cpu_.cycles;
            cmt_.running = (value & 1) != 0;
            break;
        case 4:
            if (value & ~0x83u)
                throw Fault("Unsupported CMT control or interrupt enable");
            cmt_.status = u16((value & 3) | (value & cmt_.status & 0x80));
            cmt_.origin = cpu_.cycles;
            break;
        case 8:
            cmt_.count = u16(value);
            break;
        default:
            cmt_.compare = u16(value);
            break;
        }
    } else if (!nand_.pages.empty() && flash_port(a, width)) {
        const auto offset = a - fl;
        if (offset == 44 && value == 1) {
            if (nand_.left)
                throw Fault("Unread NAND data");
            nand_transfer();
        } else {
            if ((offset == 44 && value) || offset == 32 || offset == 36 || offset == 40)
                throw Fault("Unsupported NAND register write");
            if (offset == 24 && (value & 0x40000))
                nand_.left = 0;
            nand_.regs[offset / 4] = value;
        }
    } else
        return false;
    return true;
}
} // namespace emu98::classpad_bw
