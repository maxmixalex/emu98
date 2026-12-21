// SPDX-License-Identifier: GPL-3.0-only
#include "emu98/classpad_color.hpp"

namespace emu98::classpad_bw {
u16 ColorPanel::read() {
    if (command_ != 0xda && command_ != 0xb9 && command_ != 0xc1 && command_ != 0xc3)
        throw Fault("Unsupported ClassPad II LCD register read");
    if (part_ == 0) {
        ++part_;
        return 0;
    }
    if (part_ > registers_[command_].size())
        throw Fault("Too many ClassPad II LCD parameters");
    return registers_[command_][part_++ - 1];
}
void ColorPanel::write(bool data, u16 value) {
    if (!data) {
        if ((command_ == 0x2a || command_ == 0x2b) && part_ != 4)
            throw Fault("Incomplete ClassPad LCD window");
        command_ = value;
        part_ = 0;
        if (memory_write())
            pos_ = start_;
        return;
    }
    if (command_ == 0x2a || command_ == 0x2b) {
        const unsigned axis = command_ - 0x2a;
        if (part_ >= 4 || value > 255)
            throw Fault("Invalid ClassPad LCD parameter");
        auto& field = part_ < 2 ? start_[axis] : end_[axis];
        field = (part_ & 1) ? field + value : unsigned(value) << 8;
        ++part_;
        if (part_ == 4 && (end_[axis] < start_[axis] || end_[axis] >= (axis ? 640u : 400u)))
            throw Fault("Invalid ClassPad LCD bounds");
        return;
    }
    if (!memory_write()) {
        if (command_ < registers_.size() && part_ < registers_[command_].size())
            registers_[command_][part_++] = u8(value);
        return;
    }
    const auto x = pos_[0], y = pos_[1];
    if (x >= left && x < left + width && y < height)
        pixels_[y * width + x - left] = value;
    ++writes_;
    if (++pos_[0] > end_[0]) {
        pos_[0] = start_[0];
        if (++pos_[1] > end_[1])
            pos_[1] = start_[1];
    }
}
std::vector<u8> ColorPanel::rgb() const {
    std::vector<u8> out;
    out.reserve(pixels_.size() * 3);
    for (const auto p : pixels_) {
        const unsigned r = p >> 11, g = (p >> 5) & 63, b = p & 31;
        out.push_back(u8((r << 3) | (r >> 2)));
        out.push_back(u8((g << 2) | (g >> 4)));
        out.push_back(u8((b << 3) | (b >> 2)));
    }
    return out;
}

void ColorIic::contact(u16 x, u16 y) {
    // 0x84 autoscan. Invert the factory calibration in 02.01.5/6.
    // X/Y and pressure are 12-bit, left justified. Zero differential
    // channels describe one stationary contact during the conversion.
    const auto axis = [](u16 input, unsigned pixels, unsigned offset, unsigned scale) {
        const unsigned pixel = (input * (pixels - 1) + 32767) / 65535;
        return u16((offset + (pixel * scale + 128) / 256) << 4);
    };
    const u16 words[] = {axis(x, ColorPanel::width, 523, 2486),
                         axis(y, ColorPanel::touch_height, 244, 1647),
                         0x5000,
                         0x7000,
                         0,
                         0,
                         0,
                         0};
    unsigned reg = 0x84;
    for (auto word : words) {
        device_[reg++] = u8(word >> 8);
        device_[reg++] = u8(word);
    }
}
void ColorIic::advance(u64 now) {
    if (now < deadline_)
        return;
    deadline_ = ~u64{0};
    regs_[2] = completion_;
}
u8 ColorIic::read(unsigned index, u64 now) {
    advance(now);
    if (index == 2 && !(regs_[2] & 0x10))
        return u8(regs_[2] | 0xc0); // SCL and SDA released
    if (index == 0 && phase_ == Phase::receive && (regs_[2] & 1)) {
        regs_[0] = device_[cursor_++];
        regs_[2] &= 0xfe;
        if (regs_[1] == 0x81) {
            deadline_ = now + 120;
            completion_ = 3;
        }
    }
    return regs_.at(index);
}
void ColorIic::write(unsigned index, u8 value, u64 now) {
    advance(now);
    auto& status = regs_[2];
    if (index == 2) {
        status &= u8(value | 0x10); // write-zero-to-clear, except BUSY
        return;
    }
    regs_.at(index) = value;
    const auto schedule = [&](u8 flags) {
        // Separate the current WAIT acknowledgement from the next byte.
        // This interval is a functional approximation, not a measured clock.
        deadline_ = now + 120;
        completion_ = flags;
    };
    if (index == 1) {
        deadline_ = ~u64{0};
        if (!(value & 0x80)) {
            phase_ = Phase::idle;
            status = 0;
        } else if ((value & 0x14) == 0x14) {
            phase_ = Phase::address;
            status = 0x11; // START or repeated START, ready to transmit
        } else if (phase_ == Phase::receive) {
            if (value & 1)
                schedule(3);
            else
                status = 1; // last byte, NACK and STOP
        } else if (phase_ != Phase::idle && (value & 0x10)) {
            phase_ = Phase::idle;
            status = 0x10;
            schedule(3);
        } else {
            phase_ = Phase::idle;
            status = 1;
        }
        return;
    }
    if (index != 0 || !(regs_[1] & 0x80))
        return;
    switch (phase_) {
    case Phase::address:
        if ((value >> 1) != 0x40) {
            status = 0x15;
            phase_ = Phase::idle;
            return;
        }
        phase_ = (value & 1) ? Phase::receive : Phase::index;
        break;
    case Phase::index:
        cursor_ = value;
        if (value == 0x02)
            device_[0x68] = 0;
        if (value == 0xa8)
            device_[0x68] |= 2;
        phase_ = Phase::transmit;
        break;
    case Phase::transmit:
        device_[cursor_++] = value;
        break;
    default:
        return;
    }
    status &= 0xfe;
    schedule(0x13);
}
} // namespace emu98::classpad_bw
