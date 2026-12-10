#pragma once
#include <cstdint>
#include <filesystem>
#include <memory>
#include <span>
#include <string>

namespace emu98 {
// A directly attached, exclusively opened disk image. Guest sectors never
// include the fixed-VHD footer. All access is serialized by the session owner.
class FileSdImage final {
  public:
    static std::shared_ptr<FileSdImage> open(const std::filesystem::path& path, bool writable);
    static void create(const std::filesystem::path& path, std::uint64_t capacity);
    ~FileSdImage();
    FileSdImage(const FileSdImage&) = delete;
    FileSdImage& operator=(const FileSdImage&) = delete;
    std::uint64_t size() const noexcept;
    bool writable() const noexcept;
    void read(std::uint64_t offset, std::span<std::uint8_t> out) const;
    void write(std::uint64_t offset, std::span<const std::uint8_t> bytes);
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
