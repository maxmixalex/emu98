#pragma once
#include "emu98/types.hpp"

#include <algorithm>
#include <cstddef>
#include <array>
#include <span>
#include <vector>

namespace emu98::desktop {
// Bounded GIF89a animation of the logical LCD, with a local two-color table per frame.
// A deliberately small LZW dictionary (clear after two literals) needs no external codec.
class LcdGif {
  public:
    static constexpr unsigned frame_limit = 3000;
    explicit LcdGif(unsigned scale = 1)
        : bytes_{'G', 'I', 'F', '8', '9', 'a', 128, 0,   64,  0,   0x70, 0, 0, 0x21, 0xff, 11,
                 'N', 'E', 'T', 'S', 'C', 'A', 'P', 'E', '2', '.', '0',  3, 1, 0,    0,    0},
          scale_(scale) {
        if (scale_ < 1 || scale_ > 4)
            throw Fault("Invalid GIF scale");
        bytes_[6] = u8(128u * scale_);
        bytes_[7] = u8(128u * scale_ >> 8);
        bytes_[8] = u8(64u * scale_);
        bytes_[9] = u8(64u * scale_ >> 8);
    }

    static constexpr unsigned byte_limit = 64u * 1024u * 1024u;
    unsigned frames() const {
        return frames_;
    }
    std::size_t size() const {
        return bytes_.size() + 1;
    } // Includes the trailer.
    unsigned remaining_frames() const {
        // 3 three-bit codes per two pixels, one end code, GIF sub-blocks,
        // control extension, descriptor, color table, code size and terminator.
        const auto codes = 4608u * scale_ * scale_ + 1;
        const auto cost = 26u + codes + (codes + 254u) / 255u;
        return std::min(frame_limit - frames_, unsigned((byte_limit - size()) / cost));
    }

    void append(std::span<const u8, 1024> lcd, u32 foreground, u32 background, u16 delay) {
        if (delay == 0)
            throw Fault("Invalid GIF frame count or delay");
        // Coalesce identical frames. The GCE delay is in centiseconds.
        if (frames_ && foreground == foreground_ && background == background_ &&
            std::equal(lcd.begin(), lcd.end(), previous_.begin())) {
            const unsigned duration =
                unsigned(bytes_[delay_offset_]) | (unsigned(bytes_[delay_offset_ + 1]) << 8);
            if (duration + delay <= 65535) {
                const auto sum = duration + delay;
                bytes_[delay_offset_] = u8(sum);
                bytes_[delay_offset_ + 1] = u8(sum >> 8);
                return;
            }
        }
        if (!remaining_frames())
            throw Fault("GIF recording limit reached");
        bytes_.insert(bytes_.end(), {0x21, 0xf9, 4, 4, u8(delay), u8(delay >> 8), 0, 0});
        delay_offset_ = bytes_.size() - 4;
        bytes_.insert(bytes_.end(),
                      {0x2c, 0, 0, 0, 0, bytes_[6], bytes_[7], bytes_[8], bytes_[9], 0x80});
        for (const auto color : {background, foreground})
            bytes_.insert(bytes_.end(), {u8(color >> 16), u8(color >> 8), u8(color)});
        bytes_.push_back(2);
        std::vector<u8> codes;
        codes.reserve(4610u * scale_ * scale_);
        unsigned accumulator = 0, used = 0;
        const auto emit_code = [&](unsigned code) {
            accumulator |= code << used;
            used += 3;
            if (used >= 8) {
                codes.push_back(u8(accumulator));
                accumulator >>= 8;
                used -= 8;
            }
        };
        for (unsigned y = 0; y < 64u * scale_; ++y) {
            const auto pixel = [&](unsigned x) {
                const auto source = x / scale_;
                return (lcd[(y / scale_) * 16 + source / 8] >> (7u - source % 8u)) & 1u;
            };
            for (unsigned x = 0; x < 128u * scale_; x += 2) {
                emit_code(4);
                emit_code(pixel(x));
                emit_code(pixel(x + 1));
            }
        }
        emit_code(5);
        if (used)
            codes.push_back(u8(accumulator));
        for (std::size_t i = 0; i < codes.size(); i += 255) {
            const auto count = std::min(std::size_t(255), codes.size() - i);
            bytes_.push_back(u8(count));
            bytes_.insert(bytes_.end(), codes.begin() + std::ptrdiff_t(i),
                          codes.begin() + std::ptrdiff_t(i + count));
        }
        bytes_.push_back(0);
        std::copy(lcd.begin(), lcd.end(), previous_.begin());
        foreground_ = foreground;
        background_ = background;
        ++frames_;
    }

    std::vector<u8> finish() const {
        if (!frames_)
            throw Fault("GIF has no frames");
        auto result = bytes_;
        result.push_back(0x3b);
        return result;
    }

  private:
    std::vector<u8> bytes_;
    std::array<u8, 1024> previous_{};
    std::size_t delay_offset_ = 0;
    u32 foreground_ = 0, background_ = 0;
    unsigned frames_ = 0, scale_ = 1;
};
} // namespace emu98::desktop
