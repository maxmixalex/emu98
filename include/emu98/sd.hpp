#pragma once
#include <array>
#include <cstdint>
#include <cstddef>
#include <span>
#include <vector>
namespace emu98 {
class SnapshotCodec;
// A new MBR-partitioned, empty FAT16 card of the supported SDSC geometry.
std::vector<std::uint8_t> make_sd_image(std::size_t size = 32u * 1024 * 1024);
// Polled, in-process 16/32/64/128 MiB SDSC model. Host files are never written implicitly.
class SdController {
  public:
    static constexpr std::uint32_t base = 0xa4cf0000, image_size = 32u * 1024 * 1024;
    static constexpr std::size_t max_image_size = 128u * 1024 * 1024;
    static constexpr bool supported_size(std::size_t size) noexcept {
        return size == 16u * 1024 * 1024 || size == image_size || size == 64u * 1024 * 1024 ||
               size == max_image_size;
    }
    struct Command {
        std::uint16_t word;
        std::uint32_t arg;
        bool app;
    };
    explicit SdController(std::span<const std::uint8_t> image, bool writable = false);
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
    std::uint64_t sectors_written() const {
        return sectors_written_;
    }
    bool writable() const {
        return writable_;
    }
    bool modified() const {
        return modified_;
    }
    bool busy() const {
        return source_ != TransferSource::none;
    }
    void mark_saved() {
        modified_ = false;
    }
    const std::vector<Command>& trace() const {
        return trace_;
    }

  private:
    friend class SnapshotCodec;
    friend class Machine;
    enum class TransferSource : std::uint8_t { none, scr, media, media_write };
    std::vector<std::uint8_t> image_;
    std::array<std::uint16_t, 128> regs_{};
    std::array<std::uint16_t, 8> response_{};
    std::array<std::uint8_t, 8> scr_{2, 5, 0, 0, 0, 0, 0, 0};
    TransferSource source_ = TransferSource::none;
    std::uint32_t fifo_offset_ = 0, fifo_size_ = 0, pos_ = 0, block_size_ = 512;
    std::span<const std::uint8_t> fifo() const;
    std::uint16_t info1_ = 0, info2_ = 0;
    bool app_ = false, ready_ = false, selected_ = false;
    std::uint64_t sectors_read_ = 0, sectors_written_ = 0;
    bool writable_ = false, modified_ = false;
    std::array<std::uint8_t, 512> write_block_{};
    std::vector<Command> trace_;
    void command(std::uint16_t);
    void response_short(std::uint32_t);
    void response_long(const std::array<std::uint8_t, 16>&);
    void clear_transfer();
    void write_fifo(std::uint16_t value);
};
} // namespace emu98
