#pragma once
#include <cstdint>
#include <cstddef>
#include <span>
#include <string>
#include <vector>
namespace emu98 {
// The pre-GIII internal volume occupies at most 1.5 MiB. The LINK host
// validates free space against the connected calculator before writing.
inline constexpr std::size_t native_storage_capacity = 1536 * 1024;
struct StorageFile {
    std::string name;
    std::vector<std::uint8_t> data;
};
// Hash only for identifying a known guest ABI; no cryptographic trust implied.
std::string sha256(std::span<const std::uint8_t> bytes);
} // namespace emu98
