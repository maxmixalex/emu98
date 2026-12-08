#pragma once
#include "emu98/types.hpp"

#include <array>
#include <optional>

namespace emu98 {
// SH7709S reference TMU and the three timer sources of IPRA. Time is supplied
// in peripheral-clock ticks, not CPU instructions. No Casio clock-tree claim.
class Sh3Tmu {
  public:
    static constexpr u32 tocr = 0xfffffe90, tstr = 0xfffffe92, ipra = 0xfffffee2;
    static constexpr u32 intevt2 = 0xa4000000;
    static constexpr u32 tcor(unsigned channel) {
        return 0xfffffe94 + 12 * channel;
    }
    static constexpr u32 tcnt(unsigned channel) {
        return tcor(channel) + 4;
    }
    static constexpr u32 tcr(unsigned channel) {
        return tcor(channel) + 8;
    }
    struct Interrupt {
        u32 event;
        unsigned level;
    };

    static bool contains(u32 address) noexcept;
    u32 read(u32 address, unsigned width) const;
    void write(u32 address, unsigned width, u32 value);
    void advance(u64 clocks) noexcept;
    std::optional<Interrupt> pending() const noexcept;
    void accepted(Interrupt irq) noexcept {
        intevt2_ = irq.event;
    }

  private:
    struct Channel {
        u32 reload = 0xffffffff, counter = 0xffffffff;
        u16 control = 0;
        unsigned phase = 0;
    };
    std::array<Channel, 3> channels_{};
    u16 priority_ = 0;
    u8 start_ = 0, output_ = 0;
    u32 intevt2_ = 0;
};
} // namespace emu98
