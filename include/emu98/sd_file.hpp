#pragma once
#include <cstdint>
#include <array>
#include <map>
#include <filesystem>
#include <memory>
#include <span>
#include <string>

namespace emu98 {
using SdSector = std::array<std::uint8_t, 512>;
// Keys are guest logical sector numbers, never container offsets.
using SdSectorChanges = std::map<std::uint64_t, SdSector>;
enum class SdImageFormat : std::uint8_t { Raw, FixedVhd };

// A directly attached, exclusively opened disk image. Guest sectors never
// include the fixed-VHD footer. All access is serialized by the session owner.
class FileSdImage final {
  public:
    static std::shared_ptr<FileSdImage> open(const std::filesystem::path& path, bool writable);
    static void create(const std::filesystem::path& path, std::uint64_t capacity);
    // Offline conversion leaves the source read-only and verifies the new logical media.
    static void convert(const std::filesystem::path& source,
                        const std::filesystem::path& destination);
    ~FileSdImage();
    FileSdImage(const FileSdImage&) = delete;
    FileSdImage& operator=(const FileSdImage&) = delete;
    std::uint64_t size() const noexcept;
    bool writable() const noexcept;
    SdImageFormat format() const noexcept;
    void read(std::uint64_t offset, std::span<std::uint8_t> out) const;
    void write(std::uint64_t offset, std::span<const std::uint8_t> bytes);
    // All staged sectors are verified, and restored on a recoverable I/O failure.
    void apply_sector_changes(const SdSectorChanges& changes);
    void flush() const;
    // Complete logical media identity, excluding any container footer.
    std::string digest() const;
    void export_image(const std::filesystem::path& path) const;

  private:
    struct Impl;
    explicit FileSdImage(std::unique_ptr<Impl> impl);
    std::unique_ptr<Impl> impl_;
};
} // namespace emu98
