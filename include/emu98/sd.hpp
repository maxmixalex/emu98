#pragma once
#include <array>
#include <cstdint>
#include <cstddef>
#include <span>
#include <deque>
#include <vector>
#include <optional>
#include <stdexcept>
#include "emu98/sd_media.hpp"
#include "emu98/sd_file.hpp"
namespace emu98 {
class SnapshotCodec;
// A new MBR-partitioned, empty FAT16 card of the supported SDSC geometry.
std::vector<std::uint8_t> make_sd_image(std::size_t size = 32u * 1024 * 1024);
// SDHI controller shared by polled access and SH3 DMA. File attachments persist complete sectors.
class SdController {
  public:
    static constexpr std::uint32_t base = 0xa4cf0000, sh3_base = 0xa4550000;
    static constexpr std::uint32_t image_size = 32u * 1024 * 1024;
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
    explicit SdController(SparseSdImage image, bool writable = false);
    explicit SdController(std::shared_ptr<FileSdImage> image);
    SdController(const SdController&) = delete;
    SdController& operator=(const SdController&) = delete;
    std::uint32_t read(std::uint32_t offset, unsigned width);
    void write(std::uint32_t offset, unsigned width, std::uint32_t value);
    std::span<const std::uint8_t> image() const {
        if (sparse_ || file_)
            throw std::logic_error("Card requires the media interface");
        return image_;
    }
    const SparseSdImage* sparse_image() const noexcept {
        return sparse_ ? &*sparse_ : nullptr;
    }
    bool file_backed() const noexcept {
        return bool(file_);
    }
    std::uint64_t capacity() const noexcept {
        return file_ ? file_->size() : sparse_ ? sparse_->size() : image_.size();
    }
    void flush_media() const;
    void export_file_image(const std::filesystem::path& path,
                           const FileSdImage::Progress& progress = {}) const;
    bool present() const noexcept {
        return inserted_ && capacity() != 0;
    }
    bool high_capacity() const noexcept {
        return capacity() > 2ull * 1024 * 1024 * 1024;
    }
    std::string media_digest() const;
    void read_media(std::uint64_t offset, std::span<std::uint8_t> out) const;
    // Host-side filesystem edits on an idle, writable controller.
    void apply_media_changes(const SdSectorChanges& changes);
    // Complete media sectors delivered through the FIFO (not SCR or requests).
    std::uint64_t sectors_read() const {
        return sectors_read_;
    }
    std::uint64_t sectors_written() const {
        return sectors_written_;
    }
    // Runtime-only change stamp, including host filesystem transactions.
    std::uint64_t media_change_count() const noexcept {
        return media_change_count_;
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
        flush_media();
        modified_ = false;
    }
    // Bounded recent command history, in chronological order.
    const std::deque<Command>& trace() const {
        return trace_;
    }

  private:
    friend class SnapshotCodec;
    friend class Machine;
    friend class Session;
    enum class TransferSource : std::uint8_t { none, scr, media, media_write, status, written };
    bool four_bit_ = false;
    std::uint32_t written_blocks_ = 0; // Complete blocks of the most recent CMD24/25.
    std::vector<std::uint8_t> image_;
    std::optional<SparseSdImage> sparse_;
    std::shared_ptr<FileSdImage> file_;
    // Disposable native storage transactions must never write external media.
    bool file_write_blocked_ = false;
    std::array<std::uint8_t, 512> read_sector_{};
    std::optional<std::uint64_t> cached_sector_;
    std::array<std::uint16_t, 128> regs_{};
    std::array<std::uint16_t, 8> response_{};
    std::array<std::uint8_t, 8> scr_{2, 5, 0, 0, 0, 0, 0, 0};
    TransferSource source_ = TransferSource::none;
    std::uint64_t fifo_offset_ = 0;
    std::uint32_t fifo_size_ = 0, pos_ = 0, block_size_ = 512;
    std::uint16_t info1_ = 0, info2_ = 0;
    bool app_ = false, ready_ = false, selected_ = false;
    std::uint64_t sectors_read_ = 0, sectors_written_ = 0;
    std::uint64_t media_change_count_ = 0;
    bool writable_ = false, modified_ = false;
    bool inserted_ = true; // transient card-detect state during an atomic host operation
    void set_inserted(bool inserted);
    std::array<std::uint8_t, 512> write_block_{};
    std::deque<Command> trace_;
    void command(std::uint16_t);
    void response_short(std::uint32_t);
    void response_long(const std::array<std::uint8_t, 16>&);
    void clear_transfer();
    void write_fifo(std::uint16_t value);
};
} // namespace emu98
