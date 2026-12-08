#include "emu98/sh3_keyboard.hpp"

namespace emu98 {
namespace {
constexpr u32 canonical(u32 address) noexcept {
    return address < 0xc0000000 ? (address & 0x1fffffffu) | 0xa0000000u : address;
}
void require_width(unsigned actual, unsigned expected) {
    if (actual != expected)
        throw Fault("Incorrect SH3 keyboard PFC access width");
}
} // namespace

bool Sh3Keyboard::Port::drives_low(unsigned bit) const noexcept {
    return ((control >> (2 * bit)) & 3) == 1 && (latch & (1u << bit)) == 0;
}

u8 Sh3Keyboard::Port::pins(u8 external_low) const noexcept {
    u8 value = 0;
    for (unsigned bit = 0; bit < 8; ++bit) {
        const auto mask = u8(1u << bit);
        const unsigned mode = (control >> (2 * bit)) & 3;
        // Alternate function pins return the latch in this subset. Floating
        // inputs resolve high deterministically; no analog settling model.
        if ((mode < 2 && (latch & mask)) || (mode >= 2 && !(external_low & mask)))
            value |= mask;
    }
    return value;
}

u8 Sh3Keyboard::low_columns() const noexcept {
    u8 low = 0;
    for (unsigned row = 0; row < rows_.size(); ++row) {
        const bool selected = row < 8 ? b_.drives_low(row) : m_.drives_low(row - 8);
        if (selected)
            low |= rows_[row];
    }
    return low;
}

bool Sh3Keyboard::contains(u32 address) noexcept {
    switch (canonical(address)) {
    case pacr:
    case pacr + 1:
    case pbcr:
    case pbcr + 1:
    case pmcr:
    case pmcr + 1:
    case padr:
    case pbdr:
    case pmdr:
        return true;
    default:
        return false;
    }
}

u32 Sh3Keyboard::read(u32 address, unsigned width) const {
    switch (canonical(address)) {
    case pacr:
        require_width(width, 2);
        return a_.control;
    case pbcr:
        require_width(width, 2);
        return b_.control;
    case pmcr:
        require_width(width, 2);
        return m_.control;
    case padr:
        require_width(width, 1);
        return a_.pins(low_columns());
    case pbdr:
        require_width(width, 1);
        return b_.pins(0);
    case pmdr:
        require_width(width, 1);
        return m_.pins(0);
    default:
        throw Fault("Unsupported SH3 keyboard PFC register read");
    }
}

void Sh3Keyboard::write(u32 address, unsigned width, u32 value) {
    switch (canonical(address)) {
    case pacr:
        require_width(width, 2);
        a_.control = u16(value);
        break;
    case pbcr:
        require_width(width, 2);
        b_.control = u16(value);
        break;
    case pmcr:
        require_width(width, 2);
        m_.control = u16(value);
        break;
    case padr:
        require_width(width, 1);
        a_.latch = u8(value);
        break;
    case pbdr:
        require_width(width, 1);
        b_.latch = u8(value);
        break;
    case pmdr:
        require_width(width, 1);
        m_.latch = u8(value);
        break;
    default:
        throw Fault("Unsupported SH3 keyboard PFC register write");
    }
}

void Sh3Keyboard::set_key(unsigned row, unsigned column, bool pressed) {
    if (row >= rows_.size() || column >= 8)
        throw Fault("SH3 keyboard coordinate out of range");
    const auto mask = u8(1u << column);
    rows_[row] = pressed ? u8(rows_[row] | mask) : u8(rows_[row] & ~mask);
}
} // namespace emu98
