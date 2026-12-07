#pragma once
#include <cstdint>
#include <span>
#include <string>
#include <vector>
namespace emu98 {
struct StorageFile {
    std::string name;
    std::vector<std::uint8_t> data;
};
// Hash only for identifying a known guest ABI; no cryptographic trust implied.
std::string sha256(std::span<const std::uint8_t> bytes);
} // namespace emu98
