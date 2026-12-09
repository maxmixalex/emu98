#pragma once
#include "emu98/types.hpp"
#include <span>
#include <utility>
#include <vector>

namespace emu98 {
struct BfileAbi {
    u32 dispatcher, table;
    bool verified_firmware;
    std::vector<std::pair<u32, u32>> targets;
};
// Structural inspection is read-only; it does not establish ABI compatibility.
BfileAbi inspect_bfile_abi(std::span<const u8> image);
} // namespace emu98
