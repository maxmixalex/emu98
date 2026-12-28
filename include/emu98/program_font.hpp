#pragma once
#include <cstdint>
#include <span>
#include <vector>

namespace emu98 {
// Copy only the standard-size font pages from an opened calculator image.
// The caller may release or replace the machine immediately after construction.
class ProgramFont {
  public:
    ProgramFont() = default;
    explicit ProgramFont(std::span<const std::uint8_t> image);
    bool available() const noexcept {
        return !rows_.empty();
    }
    // Token or FONTCHARACTER code. Six columns per cell, top bit is bit zero. Missing
    // glyphs and instructions requiring token expansion return no columns.
    std::vector<std::uint8_t> columns(std::uint16_t code) const;

  private:
    std::vector<std::uint8_t> rows_;
};
} // namespace emu98
