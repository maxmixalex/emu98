#include "emu98/usb_rom_capture.hpp"
#include "emu98/profile.hpp"

#include <algorithm>
#include <string_view>

namespace emu98 {
namespace {
constexpr auto payload_bytes = gii_sh4a.flash_bytes + capture_overhead;
constexpr auto total_bytes = payload_bytes + fxlink_header_bytes;
u32 little(std::span<const u8> data, std::size_t offset) {
    u32 value = 0;
    for (unsigned i = 0; i < 4; ++i)
        value |= u32(data[offset + i]) << (8 * i);
    return value;
}
bool field(std::span<const u8> data, std::size_t offset, std::string_view expected) {
    const auto name = data.subspan(offset, 16);
    return std::ranges::equal(name.first(expected.size()), expected) &&
           std::ranges::all_of(name.subspan(expected.size()), [](u8 byte) { return byte == 0; });
}
} // namespace
void UsbRomStream::append(std::span<const u8> bytes) {
    if (bytes.size() > total_bytes - bytes_.size())
        throw Fault("USB ROM message exceeds the expected length");
    bytes_.insert(bytes_.end(), bytes.begin(), bytes.end());
    if (!valid_header_ && bytes_.size() >= fxlink_header_bytes) {
        const auto transfer_size = little(bytes_, 8);
        if (little(bytes_, 0) != 0x100 || little(bytes_, 4) != payload_bytes || !transfer_size ||
            transfer_size > 1024 * 1024 || !field(bytes_, 12, "emu98") ||
            !field(bytes_, 28, "rom"))
            throw Fault("Expected an Emu98 ROM message from the dump add-in");
        valid_header_ = true;
    }
}
bool UsbRomStream::complete() const noexcept {
    return valid_header_ && bytes_.size() == total_bytes;
}
std::size_t UsbRomStream::received() const noexcept {
    return valid_header_ ? bytes_.size() - fxlink_header_bytes : 0;
}
RomCapture UsbRomStream::finish() const {
    if (!complete())
        throw Fault("Incomplete USB ROM message");
    auto capture = decode_rom_capture(std::span(bytes_).subspan(fxlink_header_bytes));
    if (!capture.checksummed)
        throw Fault("USB ROM capture must contain a transport checksum");
    return capture;
}
} // namespace emu98
