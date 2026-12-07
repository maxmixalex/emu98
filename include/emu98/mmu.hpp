#pragma once
#include "emu98/types.hpp"

#include <array>

namespace emu98 {
struct MmuFault {
    u32 va, code, vector;
};
struct TlbEntry {
    u32 vpn = 0, asid = 0, data = 0, ptea = 0;
};
// SH4A UTLB model. No Machine, CPU, physical bus or frontend dependency.
// The caller supplies the architecturally visible control/context registers.
class Sh4Mmu {
  public:
    bool enabled() const noexcept {
        return enabled_;
    }
    bool translates(u32 address) const noexcept {
        return enabled_ &&
               (address < 0x80000000 || (address >= 0xc0000000 && address < 0xe0000000));
    }
    u32 translate(u32 address, bool write, bool privileged, u32 pteh, u32 mmucr);
    u32 write_control(u32 value) noexcept;
    void load_entry(u32 mmucr, u32 pteh, u32 ptel, u32 ptea) noexcept;
    u32 read_array(u32 address) const;
    void write_array(u32 address, u32 value, u32 mmucr);

  private:
    friend class SnapshotCodec;
    std::array<TlbEntry, 64> entries_{};
    unsigned last_ = 0;
    bool enabled_ = false;
};
} // namespace emu98
