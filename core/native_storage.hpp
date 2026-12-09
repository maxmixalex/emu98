#pragma once
#include "emu98/machine.hpp"

namespace emu98::detail {
// Native file operations run on an isolated, known-firmware, timed-NOR clone.
struct NativeStorageTransaction {
    std::unique_ptr<Machine> copy;
    std::vector<u8> post_boot;
};
NativeStorageTransaction open_native_storage(std::span<const u8> image, NorProfile nor = {});
void close_native_storage(NativeStorageTransaction& transaction, bool read_only);
} // namespace emu98::detail
