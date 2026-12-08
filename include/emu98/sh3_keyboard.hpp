#pragma once
#include "emu98/types.hpp"

#include <array>

namespace emu98 {
// Experimental Casio SH3 matrix wiring: A[7:0] columns, B[7:0] rows 0..7,
// M[3:0] rows 8..11. Only the keyboard-facing subset of PFC is modeled.
class Sh3Keyboard {
  public:
    static constexpr u32 pacr = 0xa4000100, pbcr = 0xa4000102, pmcr = 0xa4000118;
    static constexpr u32 padr = 0xa4000120, pbdr = 0xa4000122, pmdr = 0xa4000138;
    static bool contains(u32 address) noexcept;
    u32 read(u32 address, unsigned width) const;
    void write(u32 address, unsigned width, u32 value);
    void set_key(unsigned row, unsigned column, bool pressed);

  private:
    struct Port {
        u16 control = 0;
        u8 latch = 0;
        bool drives_low(unsigned bit) const noexcept;
        u8 pins(u8 external_low) const noexcept;
    };
    Port a_, b_, m_;
    std::array<u8, 12> rows_{};
    u8 low_columns() const noexcept;
};
} // namespace emu98
