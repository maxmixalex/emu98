#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <span>
#include <string>

namespace emu98 {
// A bounded, zero-filled, copy-on-write image for large virtual cards. Its
// logical capacity is independent of the number of resident nonzero pages.
class SparseSdImage {
  public:
    static constexpr std::size_t page_size = 4096;
    static constexpr std::size_t max_pages = 128 * 1024 * 1024 / page_size;
    static constexpr std::uint64_t max_capacity = 32ull * 1024 * 1024 * 1024;
    using Page = std::array<std::uint8_t, page_size>;
    using Pages = std::map<std::uint32_t, std::shared_ptr<const Page>>;
    static bool supported_size(std::uint64_t bytes) noexcept;
    explicit SparseSdImage(std::uint64_t size);
    std::uint64_t size() const noexcept {
        return size_;
    }
    const Pages& pages() const noexcept {
        return pages_;
    }
    // Pages are immutable once shared. A write replaces only the affected page.
    void read(std::uint64_t offset, std::span<std::uint8_t> out) const;
    // A sector or page write never partially commits when the resident limit is reached.
    bool write(std::uint64_t offset, std::span<const std::uint8_t> bytes);
    std::string digest() const;
    static SparseSdImage formatted(std::uint64_t size);
    // Raw images remain independent of the emulator. Export uses a new file,
    // with holes for zero pages where supported by the host filesystem.
    static SparseSdImage load_raw(const std::filesystem::path& path);
    void save_raw(const std::filesystem::path& path) const;

  private:
    std::uint64_t size_;
    Pages pages_;
};
} // namespace emu98
