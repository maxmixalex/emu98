#pragma once
#include <array>
#include <cstdint>
#include <span>
#include <vector>
namespace emu98 {
// Polled, read-only, in-process 32 MiB SDSC model. No physical media I/O.
class SdController {
  public:
    static constexpr std::uint32_t base = 0xa4cf0000, image_size = 32u * 1024 * 1024;
    struct Command {
        std::uint16_t word;
        std::uint32_t arg;
        bool app;
    };
    explicit SdController(std::span<const std::uint8_t> image);
    SdController(const SdController&) = delete;
    SdController& operator=(const SdController&) = delete;
    std::uint32_t read(std::uint32_t offset, unsigned width);
    void write(std::uint32_t offset, unsigned width, std::uint32_t value);
    std::span<const std::uint8_t> image() const {
        return image_;
    }
    std::uint64_t sectors_read() const {
        return sectors_read_;
    }
    const std::vector<Command>& trace() const {
        return trace_;
    }

  private:
    std::vector<std::uint8_t> image_;
    std::array<std::uint16_t, 128> regs_{};
    std::array<std::uint16_t, 8> response_{};
    std::array<std::uint8_t, 8> scr_{2, 5, 0, 0, 0, 0, 0, 0};
    std::span<const std::uint8_t> fifo_;
    std::size_t pos_ = 0, block_size_ = 512;
    std::uint16_t info1_ = 0, info2_ = 0;
    bool app_ = false, ready_ = false, selected_ = false;
    std::uint64_t sectors_read_ = 0;
    std::vector<Command> trace_;
    void command(std::uint16_t);
    void response_short(std::uint32_t);
    void response_long(const std::array<std::uint8_t, 16>&);
    void clear_transfer();
};
} // namespace emu98
