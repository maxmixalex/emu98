#pragma once
#include "emu98/types.hpp"

#include <array>

namespace emu98 {
// Independent SH7709S-class reference MMU. Calculator-specific topology and
// CPU exception entry are deliberately outside this component.
class Sh3Mmu {
  public:
    static constexpr u32 mmucr_address = 0xffffffe0;
    static constexpr u32 pteh_address = 0xfffffff0;
    static constexpr u32 ptel_address = 0xfffffff4;
    static constexpr u32 ttb_address = 0xfffffff8;
    static constexpr u32 tea_address = 0xfffffffc;
    static constexpr unsigned sets = 32, ways = 4;

    u32 read_register(u32 address) const;
    void write_register(u32 address, u32 value);
    void load_entry() noexcept;
    // As in Sh4Mmu, translated results use the canonical P2 bus alias.
    // Direct segments remain virtual; the physical bus handles their aliases.
    u32 translate(u32 address, bool write, bool privileged);

    struct Entry {
        u32 tag = 0, data = 0;
        // Tags are undefined on power-on reset. Unwritten tags never match in
        // this deterministic reference model; flushing preserves written tags.
        bool initialized = false;
    };
    const Entry& entry(unsigned set, unsigned way) const;
    void write_entry(unsigned set, unsigned way, u32 tag, u32 data);

  private:
    static constexpr u32 control_mask = 0x133, tag_mask = 0xfffe0cff;
    static constexpr u32 data_mask = 0x1ffffd7e, valid_bit = 0x100;
    std::array<std::array<Entry, ways>, sets> entries_{};
    u32 pteh_ = 0, ptel_ = 0, ttb_ = 0, tea_ = 0, control_ = 0;
    unsigned index(u32 address) const noexcept;
    void select_way(unsigned way) noexcept;
    [[noreturn]] void fault(u32 address, u32 code, u32 vector);
};
} // namespace emu98
