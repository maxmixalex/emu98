// SPDX-License-Identifier: GPL-3.0-only
#include "emu98/classpad_color.hpp"

namespace emu98::classpad_bw {
u16 ColorPanel::read() {
    if (command_ != 0xb9 && command_ != 0xc1 && command_ != 0xc3)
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
} // namespace emu98::classpad_bw
