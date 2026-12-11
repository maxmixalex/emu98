#include "emu98/usb_rom_capture.hpp"
#include "emu98/profile.hpp"
#include "../tools/rom-dumper/native_wire.h"

#include <algorithm>
#include <array>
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
            transfer_size > 1024 * 1024 || !field(bytes_, 12, "emu98") || !field(bytes_, 28, "rom"))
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
RomCapture receive_native_rom(std::span<const u8> initial, const NativeRomRead& read,
                              const NativeRomAck& ack, const NativeRomProgress& progress) {
    UsbRomStream stream;
    auto receive = [&](std::size_t length, std::span<const u8> prefix = {}) {
        if (prefix.size() > length)
            throw Fault("Unexpected native ROM frame length");
        std::vector<u8> data(prefix.begin(), prefix.end());
        while (data.size() < length) {
            const auto part = read(length - data.size());
            if (part.empty() || part.size() > length - data.size())
                throw Fault("Invalid native ROM frame length");
            data.insert(data.end(), part.begin(), part.end());
        }
        stream.append(data);
        return data;
    };
    const auto outer = receive(fxlink_header_bytes, initial);
    if (little(outer, 8) != E98_CHUNK_SIZE)
        throw Fault("Invalid native ROM frame size");
    ack();
    const auto inner = receive(16);
    constexpr std::array<u8, 16> expected{'E',  '9', '8', 'R', 'O', 'M',  '1', 0,
                                          0x80, 0,   0,   0,   0,   0x40, 0,   0};
    if (!std::ranges::equal(inner, expected))
        throw Fault("Invalid native ROM capture header");
    ack();
    for (std::size_t offset = 0; offset < E98_FLASH_SIZE; offset += E98_CHUNK_SIZE) {
        receive(E98_CHUNK_SIZE);
        if (progress)
            progress(stream.received());
        ack();
    }
    receive(4);
    auto result = stream.finish();
    if (progress)
        progress(stream.received());
    ack();
    return result;
}
} // namespace emu98
