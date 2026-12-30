#pragma once
#include "emu98/types.hpp"

#include <array>

namespace emu98 {
struct TlbEntry {
    u32 vpn = 0, asid = 0, data = 0, ptea = 0;
};
// SH4A UTLB model. No Machine, CPU, physical bus or frontend dependency.
// The caller supplies the architecturally visible control/context registers.
class Sh4Mmu {
  public:
    bool instruction_miss(u32* mmucr = nullptr) noexcept;
    u32 last_page() const {
        return entries_[last_].data;
    }
    bool enabled() const noexcept {
        return enabled_;
    }
    bool translates(u32 address) const noexcept {
        return enabled_ &&
               (address < 0x80000000 || (address >= 0xc0000000 && address < 0xe0000000));
    }
    u32 translate(u32 address, bool write, bool privileged, u32 pteh, u32 mmucr);
    u32 write_control(u32 value, u32 previous = 0) noexcept;
    void load_entry(u32 mmucr, u32 pteh, u32 ptel, u32 ptea) noexcept;
    u32 read_array(u32 address) const;
    void write_array(u32 address, u32 value, u32 mmucr);

  private:
    friend class SnapshotCodec;
    // Most recently used first, 64 denotes an empty slot. Translation
    // and permissions still come from the UTLB, including duplicate hits.
    std::array<u8, 4> instruction_{64, 64, 64, 64};
    void invalidate_instruction(unsigned index) noexcept;
    std::array<TlbEntry, 64> entries_{};
    // Derived only. Each cached hit was checked against all entries for
    // the same 1 KiB virtual subpage and ASID/supervisor context.
    struct Hit {
        u32 key = 0;
        unsigned index = 0;
    };
    std::array<Hit, 16> hits_{};
    unsigned last_ = 0;
    bool enabled_ = false;
};
} // namespace emu98
