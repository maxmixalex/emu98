#pragma once
#include "emu98/rom_capture.hpp"

#include <cstddef>
#include <functional>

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
// Native companion uses the same ROM format as FF-Bulk, but acknowledges
// each logical frame. ACK the trailer only after verifying CRC and structure.
using NativeRomRead = std::function<std::vector<u8>(std::size_t)>;
using NativeRomAck = std::function<void()>;
using NativeRomProgress = std::function<void(std::size_t)>;
RomCapture receive_native_rom(std::span<const u8> initial, const NativeRomRead& read,
                              const NativeRomAck& ack, const NativeRomProgress& progress = {});
} // namespace emu98
