#pragma once
#include "emu98/types.hpp"
#include <filesystem>
#include <functional>
#include <span>
#include <vector>

namespace emu98 {
// The calculator is temporarily unable to enter native USB storage, e.g.
// while a confirmation prompt is waiting for a key. Transport failures
// and invalid media remain ordinary errors even on automatic refresh.
struct UsbStorageNotReady : Fault {
    using Fault::Fault;
};

// Host staging disk only, never a direct alias of virtual flash. These
// fixed VHD helpers reuse the SD image container and exclusive-file I/O
// without relaxing the SD controller's separate capacity requirements.
class SdController;
void stage_sd_mount(const SdController& card, const std::filesystem::path& path);
void write_msc_mount_image(const std::filesystem::path& path, std::span<const u8> disk);
std::vector<u8> read_msc_mount_image(const std::filesystem::path& path, std::size_t bytes);

// Rebuild ordinary file/directory changes onto the original logical disk.
// Never forward host partition, FAT, boot-sector or timestamp modifications
// as raw guest sectors. Protected Main Memory is compared byte-for-byte.
std::vector<u8> merge_msc_mount_image(std::span<const u8> original, std::span<const u8> edited,
                                      const std::function<bool()>& cancelled = {});
} // namespace emu98
