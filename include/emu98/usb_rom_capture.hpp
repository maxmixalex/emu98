#pragma once
#include "emu98/rom_capture.hpp"

#include <cstddef>

namespace emu98 {
// fxlink v1.0: three little-endian words and two fixed 16-byte names.
inline constexpr std::size_t fxlink_header_bytes = 44;
class UsbRomStream {
  public:
    void append(std::span<const u8> bytes);
    bool complete() const noexcept;
    std::size_t received() const noexcept;
    RomCapture finish() const;

  private:
    std::vector<u8> bytes_;
    bool valid_header_ = false;
};
} // namespace emu98
