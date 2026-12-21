#pragma once
#include "emu98/types.hpp"
#include <array>
#include <span>

namespace emu98 {
// Observational ML9801A model. The original GIII initialization visits 24 byte
// columns and rows 0..64; independent drivers start visible writes at column 4.
// Electrical control, status bits and read increment still need qualification.
class Ml9801a {
  public:
    static constexpr unsigned columns = 24, rows = 65;
    static constexpr unsigned visible_columns = 16, visible_rows = 64, first_visible = 4;
    struct Effect {
        bool data = false;
        bool visible_changed = false;
        bool modeled = false;
    };

    void select(u8 reg) noexcept {
        selected_ = reg;
    }

    bool preview_enabled() const noexcept {
        // R0 stays at 0x2c during native SHIFT + AC. The OS switches R1
        // from 0x35 to 0x33 for standby and back on wake. Retain the
        // R0-only preview for software that never programs R1.
        return controls_[0] == 0x2c && controls_[1] != 0x33;
    }

    int contrast_offset() const noexcept {
        return int(controls_[2] & 31u) - 14;
    }

    u8 status() const noexcept {
        // Retain the historical status approximation; not a measured status byte.
        return u8(controls_[1] & 3u);
    }

    u8 read_data() const noexcept {
        if (selected_ == 10)
            return valid_address() ? ram_[unsigned(row_) * columns + column_] : 0;
        return selected_ < controls_.size() ? controls_[selected_] : 0;
    }

    Effect write(u8 value, std::span<u8, visible_columns * visible_rows> visible) noexcept {
        if (selected_ == 8) {
            if (value & 0x80u)
                row_ = u8(value & 0x7fu);
            else
                column_ = value;
            return {false, false, valid_address()};
        }
        if (selected_ == 10) {
            if (!valid_address())
                return {false, false, false};
            ram_[unsigned(row_) * columns + column_] = value;
            bool changed = false;
            if (row_ < visible_rows && column_ >= first_visible &&
                column_ < first_visible + visible_columns) {
                auto& pixel = visible[unsigned(row_) * visible_columns + column_ - first_visible];
                changed = pixel != value;
                pixel = value;
            }
            // Row transfers in native traces are bounded; wrap is provisional.
            column_ = u8((unsigned(column_) + 1) % columns);
            return {true, changed, true};
        }
        if (selected_ == 2) {
            const auto previous = contrast_offset();
            controls_[2] = value;
            return {false, previous != contrast_offset(), true};
        }
        if (selected_ < controls_.size())
            controls_[selected_] = value;
        return {}; // Other registers are retained latches, not electrical models.
    }

  private:
    friend class SnapshotCodec;
    std::array<u8, columns * rows> ram_{};
    std::array<u8, 16> controls_{0, 0, 14};
    u8 selected_ = 0, row_ = 0, column_ = 0;
    bool valid_address() const noexcept {
        return row_ < rows && column_ < columns;
    }
};
} // namespace emu98
