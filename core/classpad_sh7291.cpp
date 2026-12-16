// SPDX-License-Identifier: GPL-3.0-only
#include "emu98/classpad_bw.hpp"
#include "emu98/detail/sh3_mmu.hpp"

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
bool mmu_register(u32 a, unsigned width) {
    return width == 4 && !(a & 3) &&
           (a == 0xffffffd0 || a == 0xffffffd4 || a == 0xffffffe0 || a >= 0xffffffec ||
            (a >= 0xf2000000 && a < 0xf4000000));
}
bool alarm_field(u32 a, unsigned width) {
    return (width == 1 && ((a >= 0xfffffed0 && a <= 0xfffffeda && !(a & 1)) || a == 0xa413fee4)) ||
           (width == 2 && a == 0xa413fee0);
}
// SCIF2 moves both data ports and separates the error and status words.
std::optional<u32> serial_port(u32 a, unsigned width) {
    if (a < Scif::base || a > Scif::base + 0x24)
        return {};
    auto offset = a - Scif::base;
    if (width == 1) {
        if (offset == 4)
            return 4;
        if (offset == 0x20)
            return 0xc;
        if (offset == 0x24)
            return 0x14;
    } else if (width == 2) {
        if (offset == 0 || offset == 8 || offset == 0x18 || offset == 0x1c)
            return offset;
        if (offset == 0x10)
            return 0x24;
        if (offset == 0x14)
            return 0x10;
    }
    return {};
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
// read operations are exposed. Sector mode addresses pages directly and
// supplies separate queues for their 512 data and 16 spare bytes.
void Probe::nand_transfer() {
    auto& r = nand_.regs;
    const auto mode = r[1], command = r[2], address = r[3], count = r[5];
    if (!(r[0] & 8) || !(mode & 0x10000) || (mode & 0x220000))
        throw Fault("Unsupported NAND operation or chip select");
    if (command == 0xff && !count) {
        r[4] = 0;
    } else if (command == 0x90 && mode == 0x110000 && !address && count == 2) {
        r[4] = 0x7398;
    } else if (!command && (mode >> 16) == 0x21d && !count) {
        const unsigned pages = mode & 0xffff;
        if (!pages || address >= page_count || pages > page_count - address)
            throw Fault("Invalid NAND sector range");
        nand_.cursor = address * page_size;
        nand_.left = pages * 128;
        nand_.spare_cursor = nand_.cursor + 512;
        nand_.spare_left = pages * 4;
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
    if (alarm_field(a, width))
        return detail::sh3::lookup(boot_registers_, a);
    if (scif_) {
        if (auto port = serial_port(a, width))
            return scif_->read(*port, width, cpu_.cycles);
    }
    if (mmu_register(a, width)) {
        if (a >= 0xf2000000 && a < 0xf4000000) {
            auto key = detail::sh3::array_address(boot_registers_, a);
            const auto data = detail::sh3::lookup(boot_registers_, key);
            return a < 0xf3000000
                       ? data
                       : data | (detail::sh3::lookup(boot_registers_, key - 0x1000000) & 0x100u);
        }
        return detail::sh3::lookup(boot_registers_, a);
    }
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
        return (nand_.regs[5] & 0xffff) | (std::min(128u, nand_.left) << 16) |
               (std::min(4u, nand_.spare_left) << 24);
    if (offset == 36 || offset == 40) {
        const bool spare = offset == 40;
        auto& left = spare ? nand_.spare_left : nand_.left;
        auto& cursor = spare ? nand_.spare_cursor : nand_.cursor;
        if (!left)
            throw Fault("NAND FIFO empty");
        --left;
        u32 result = 0;
        for (int i = 0; i < 4; ++i)
            result = (result << 8) | nand_.pages.at(cursor++);
        if (left && cursor % page_size == (spare ? 0u : 512u))
            cursor += spare ? 512u : 16u;
        return result;
    }
    return nand_.regs[offset / 4];
}

bool Probe::sh7291_write(u32 a, unsigned width, u32 value) {
    if (alarm_field(a, width)) {
        boot_registers_[a] = value;
        return true;
    }
    if (scif_) {
        if (auto port = serial_port(a, width)) {
            scif_->write(*port, width, value, cpu_.cycles);
            return true;
        }
    }
    // Shared executor emits the SH4 addresses for TRA and EXPEVT.
    if (width == 4 && (a == 0xff000020 || a == 0xff000024))
        a = 0xffffffd0 + (a - 0xff000020);
    if (mmu_register(a, width)) {
        if (a == 0xffffffec)
            value &= 7u; // CCR1 purge is a command, no cache data retained
        if (a == 0xffffffe0) {
            detail::sh3::control_write(boot_registers_, mmu_, value);
            return true;
        }
        if (a >= 0xf2000000 && a < 0xf4000000) {
            value &= a >= 0xf3000000 ? 0x1ffffc7eu : 0xfffe0dffu;
            a = detail::sh3::array_address(boot_registers_, a);
        } else if (a == 0xfffffff0)
            value &= 0xfffffcffu;
        else if (a == 0xfffffff4)
            value &= 0x1ffffd7eu;
        boot_registers_[a] = value;
        return true;
    }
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
            if (nand_.left || nand_.spare_left)
                throw Fault("Unread NAND data");
            nand_transfer();
        } else {
            if ((offset == 44 && value) || offset == 32 || offset == 36 || offset == 40)
                throw Fault("Unsupported NAND register write");
            if (offset == 24 && (value & 0x40000))
                nand_.left = 0;
            if (offset == 24 && (value & 0x80000))
                nand_.spare_left = 0;
            nand_.regs[offset / 4] = value;
        }
    } else
        return false;
    return true;
}
} // namespace emu98::classpad_bw
