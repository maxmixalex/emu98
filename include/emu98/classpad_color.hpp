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
} // namespace emu98::classpad_bw
