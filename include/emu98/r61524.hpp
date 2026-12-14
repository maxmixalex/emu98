#pragma once
#include "emu98/cpu.hpp"
#include <array>
#include <cstddef>
#include <span>

namespace emu98 {
// Functional parallel RGB565 GRAM model, not an electrical/timing model.
// Register addressing follows the documented CG50 R61524 bus.
class R61524 {
  public:
    static constexpr unsigned width = 396, height = 224;
    static constexpr u32 rs_gpio = 0xa405013c;
    static constexpr u32 physical_port = 0x14000000;
    static bool is_port(u32 address) noexcept {
        if (address >= 0xc0000000u)
            return false;
        const u32 physical = address & 0x1fffffffu;
        return physical >= physical_port && physical < physical_port + 0x80000;
    }
    R61524() {
        regs_[0x211] = width - 1;
        regs_[0x213] = height - 1;
    }
    bool display_enabled() const noexcept {
        return (regs_[7] & 0x100) != 0;
    }
    std::span<const u16> pixels() const noexcept {
        return pixels_;
    }
    u64 writes() const noexcept {
        return writes_;
    }
    u64 generation() const noexcept {
        return generation_;
    }
    u16 read(bool rs) const noexcept {
        if (!rs)
            return index_;
        if (index_ == 0x202)
            return 0; // GRAM read protocol is not characterized yet.
        return index_ < regs_.size() ? regs_[index_] : 0;
    }
    void write(bool rs, u16 data) {
        if (!rs) {
            index_ = data;
            return;
        }
        if (index_ == 0x202) {
            write_pixel(data);
            return;
        }
        if (index_ >= regs_.size())
            return;
        const bool before = display_enabled();
        regs_[index_] = data;
        if (before != display_enabled())
            ++generation_;
        if (index_ == 3 || index_ == 0x200 || index_ == 0x201 ||
            (index_ >= 0x210 && index_ <= 0x213))
            update_cursor();
    }

  private:
    friend class SnapshotCodec;
    std::array<u16, 0x600> regs_{};
    std::array<u16, width * height> pixels_{};
    u16 index_ = 0;
    int h_ = 0, v_ = 0;
    u64 writes_ = 0, generation_ = 0;
    bool hi() const noexcept {
        return (regs_[3] & 0x10) != 0;
    }
    bool vi() const noexcept {
        return (regs_[3] & 0x20) != 0;
    }
    bool valid_window() const noexcept {
        return regs_[0x210] <= regs_[0x211] && regs_[0x211] < width &&
               regs_[0x212] <= regs_[0x213] && regs_[0x213] < height;
    }
    void update_cursor() noexcept {
        h_ = regs_[0x200];
        v_ = regs_[0x201];
        if (regs_[3] & 0x80) {
            h_ = hi() ? int(regs_[0x210]) + h_ : int(regs_[0x211]) - h_;
            v_ = vi() ? int(regs_[0x212]) + v_ : int(regs_[0x213]) - v_;
        }
    }
    static bool advance(int& pos, int lo, int high, bool inc) noexcept {
        pos += inc ? 1 : -1;
        if (pos >= lo && pos <= high)
            return false;
        pos = inc ? lo : high;
        return true;
    }
    void write_pixel(u16 data) {
        if (!valid_window() || h_ < regs_[0x210] || h_ > regs_[0x211] || v_ < regs_[0x212] ||
            v_ > regs_[0x213])
            return;
        // Panel left-to-right coordinates reverse controller H.
        auto& pixel = pixels_[std::size_t(v_) * width + (width - 1 - unsigned(h_))];
        ++writes_;
        if (pixel != data) {
            pixel = data;
            ++generation_;
        }
        if (regs_[3] & 8) {
            if (advance(v_, regs_[0x212], regs_[0x213], vi()))
                advance(h_, regs_[0x210], regs_[0x211], hi());
        } else {
            if (advance(h_, regs_[0x210], regs_[0x211], hi()))
                advance(v_, regs_[0x212], regs_[0x213], vi());
        }
        if (regs_[3] & 0x80) {
            regs_[0x200] = u16(hi() ? h_ - regs_[0x210] : regs_[0x211] - h_);
            regs_[0x201] = u16(vi() ? v_ - regs_[0x212] : regs_[0x213] - v_);
        } else {
            regs_[0x200] = u16(h_);
            regs_[0x201] = u16(v_);
        }
    }
};
} // namespace emu98
