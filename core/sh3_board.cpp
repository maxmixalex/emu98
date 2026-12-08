#include "emu98/sh3_board.hpp"
#include "emu98/memory_bus.hpp"

#include <algorithm>
#include <iomanip>
#include <limits>
#include <sstream>
#include <utility>

namespace emu98 {
namespace {
std::string bus_error(const char* reason, u32 address, unsigned width) {
    std::ostringstream out;
    out << reason << " at 0x" << std::hex << std::setw(8) << std::setfill('0') << address
        << " width=" << std::dec << width;
    return out.str();
}
bool inside(u32 offset, u32 base, u32 size, unsigned width) noexcept {
    return offset >= base && u64(offset - base) + width <= size;
}
std::vector<u8> copy_flash(std::span<const u8> image) {
    if (image.size() != Sh3BoardMemory::flash_bytes)
        throw Fault("SH3 board requires a full 4 MiB flash image");
    return {image.begin(), image.end()};
}
u32 read_be(std::span<const u8> bytes) noexcept {
    u32 value = 0;
    for (const auto byte : bytes)
        value = (value << 8) | byte;
    return value;
}
} // namespace

u8 Sh3Lcd::status() const noexcept {
    return u8((row_ < height ? 4u : 0u) | counter_);
}
void Sh3Lcd::select_register(u8 value) noexcept {
    reg_ = value & 15u;
}
void Sh3Lcd::advance_address() noexcept {
    if (counter_ < 2)
        col_ = (col_ + (counter_ == 1 ? 1u : pages - 1u)) % pages;
    else if (row_ < height)
        row_ = (row_ + (counter_ == 3 ? 1u : height - 1u)) % height;
}
u8 Sh3Lcd::read_data() {
    if (reg_ != 7)
        throw Fault("Unsupported SH3 T6K11 register read");
    const auto value = gram_[row_ * pages + col_];
    advance_address();
    return value;
}
void Sh3Lcd::write_data(u8 value) {
    switch (reg_) {
    case 0:
    case 2:
    case 3:
    case 6:
    case 12:
        // Digital configuration only; no analog voltage or duty-cycle effects.
        control_[reg_] = value;
        break;
    case 1:
        counter_ = value & 3u;
        break;
    case 4:
        if (value & 0x80)
            row_ = (value & 0x40) ? value & 63u : height;
        else {
            const unsigned next = value & 31u;
            if (next >= pages)
                throw Fault("SH3 T6K11 page address outside GRAM");
            col_ = next;
        }
        break;
    case 5:
        scroll_ = value & 63u;
        break;
    case 7:
        gram_[row_ * pages + col_] = value;
        ++writes_;
        advance_address();
        break;
    default:
        throw Fault("Unsupported SH3 T6K11 register write");
    }
}
Sh3Lcd::Frame Sh3Lcd::frame() const noexcept {
    Frame result{};
    if ((control_[0] & 3u) != 3u)
        return result;
    constexpr unsigned visible = width / 8;
    for (unsigned row = 0; row < height; ++row) {
        const unsigned source = (row + scroll_) % height;
        std::copy_n(gram_.begin() + source * pages, visible, result.begin() + row * visible);
    }
    return result;
}

Sh3BoardMemory::Sh3BoardMemory(std::span<const u8> image, std::optional<NorProfile> nor)
    : flash_(copy_flash(image)), ram_(ram_bytes) {
    if (nor) {
        if (!nor->identification)
            throw Fault("SH3 writable flash requires explicit NOR identification and geometry");
        nor_.emplace(std::move(*nor));
    }
}
u32 Sh3BoardMemory::read(u32 address, unsigned width) {
    MemoryBus::check_width(width);
    if (address >= 0xe0000000)
        throw Fault(bus_error("Unsupported SH3 P4 read", address, width));
    const auto offset = MemoryBus::physical(address);
    if (inside(offset, 0, flash_bytes, width)) {
        if (nor_)
            return nor_->read(flash_, offset, width, clocks_);
        return read_be(std::span<const u8>(flash_).subspan(offset, width));
    }
    if (inside(offset, ram_base, ram_bytes, width))
        return read_be(std::span<const u8>(ram_).subspan(offset - ram_base, width));
    if (offset == MemoryBus::physical(Sh3Lcd::select) && width == 1)
        return lcd_.status();
    if (offset == MemoryBus::physical(Sh3Lcd::data) && width == 1)
        return lcd_.read_data();
    throw Fault(bus_error("Unsupported SH3 board read", address, width));
}
void Sh3BoardMemory::write(u32 address, unsigned width, u32 value) {
    MemoryBus::check_width(width);
    if (address >= 0xe0000000)
        throw Fault(bus_error("Unsupported SH3 P4 write", address, width));
    const auto offset = MemoryBus::physical(address);
    if (inside(offset, 0, flash_bytes, width)) {
        if (!nor_)
            throw Fault(bus_error("SH3 flash is read-only", address, width));
        nor_->write(flash_, offset, width, value, clocks_);
        return;
    }
    if (inside(offset, ram_base, ram_bytes, width)) {
        auto bytes = std::span<u8>(ram_).subspan(offset - ram_base, width);
        for (unsigned i = 0; i < width; ++i)
            bytes[i] = u8(value >> (8 * (width - i - 1)));
        return;
    }
    if (offset == MemoryBus::physical(Sh3Lcd::select) && width == 1) {
        lcd_.select_register(u8(value));
        return;
    }
    if (offset == MemoryBus::physical(Sh3Lcd::data) && width == 1) {
        lcd_.write_data(u8(value));
        return;
    }
    throw Fault(bus_error("Unsupported SH3 board write", address, width));
}
void Sh3BoardMemory::advance(u64 clocks) {
    if (clocks > std::numeric_limits<u64>::max() - clocks_)
        throw Fault("SH3 board clock overflow");
    clocks_ += clocks;
    if (nor_)
        nor_->advance(flash_, clocks_);
}
Sh3Board::Sh3Board(std::span<const u8> image, std::optional<NorProfile> nor, u32 peripheral_hz)
    : memory_(image, std::move(nor)), system_(memory_, peripheral_hz) {}
void Sh3Board::step(u64 clocks) {
    if (clocks > std::numeric_limits<u64>::max() - memory_.clocks())
        throw Fault("SH3 board clock overflow");
    system_.step(clocks);
    memory_.advance(clocks);
}
} // namespace emu98
