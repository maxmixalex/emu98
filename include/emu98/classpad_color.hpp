// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "emu98/cpu.hpp"
#include <array>
#include <span>
#include <vector>

namespace emu98::classpad_bw {
// The reset sequence clears a larger surface before selecting the visible
// rectangle. Store pixels in physical window order and crop at presentation.
class ColorPanel {
  public:
    static constexpr unsigned width = 320, height = 528, left = 40;
    // Printed icons share the digitizer but are outside the LCD framebuffer.
    static constexpr unsigned touch_height = height + 48;
    u16 read();
    void write(bool data, u16 value);
    std::span<const u16> pixels() const noexcept {
        return pixels_;
    }
    std::vector<u8> rgb() const;
    u64 writes() const noexcept {
        return writes_;
    }
    bool memory_write() const noexcept {
        return command_ == 0x2c;
    }

  private:
    std::vector<u16> pixels_ = std::vector<u16>(width * height);
    std::array<unsigned, 2> start_{}, end_{399, 639}, pos_{};
    unsigned command_ = 0, part_ = 0;
    std::array<std::array<u8, 16>, 256> registers_{};
    u64 writes_ = 0;
};

// SH Mobile IIC0 and the register device at 7-bit address 0x40.
// The device command subset is inferred from startup bus traffic.
class ColorIic {
  public:
    void write(unsigned index, u8 value, u64 now);
    u8 read(unsigned index, u64 now);
    u64 deadline() const noexcept {
        return deadline_;
    }
    unsigned pending() const noexcept {
        return regs_[2] & regs_[3] & 15;
    }
    void advance(u64 now);
    void contact(u16 x, u16 y);

  private:
    enum class Phase : u8 { idle, address, index, transmit, receive };
    Phase phase_ = Phase::idle;
    std::array<u8, 6> regs_{};
    std::array<u8, 256> device_{};
    u8 cursor_ = 0, completion_ = 0;
    u64 deadline_ = ~u64{0};
};
} // namespace emu98::classpad_bw
