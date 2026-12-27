#pragma once
#include "emu98/sd.hpp"
#include <string>
#include <functional>
#include <optional>

namespace emu98 {
struct SdDirectoryEntry {
    std::u16string name;
    std::uint32_t size = 0;
    bool directory = false;
    std::vector<SdDirectoryEntry> children;
    std::uint32_t first_cluster = 0;
};
// Read-only filesystem inspection on the session owner thread. No guest
// register accesses, allocation updates or media writes.
std::vector<SdDirectoryEntry> read_sd_catalog(const SdController& card);
struct SdVolumeUsage {
    std::uint64_t capacity_bytes = 0, free_bytes = 0;
};
// Allocatable bytes and unallocated clusters in the selected FAT volume (not
// raw image size or logical file sizes). Read-only, using the active FAT.
SdVolumeUsage read_sd_volume_usage(const SdController& card);
// Resolve an exact directory path and stream its payload. The caller discards
// partial output on error or cancellation; neither the guest nor SD media changes.
void stream_sd_file(const SdController& card, std::span<const std::u16string> path,
                    std::uint32_t expected_size,
                    const std::function<void(std::span<const std::uint8_t>)>& sink,
                    const std::function<bool()>& cancelled = {});
// A read-only FAT volume on a captured USB logical disk, not an SD controller.
struct FatImageCatalog {
    std::vector<SdDirectoryEntry> entries;
    SdVolumeUsage usage;
};
// Only for an offline MSC staging copy. Uses the validated BPB and FAT root,
// never an SD controller or the original guest disk.
void label_fat_image(std::span<std::uint8_t> image, std::span<const std::uint8_t, 11> label);
bool same_fat_name(std::u16string_view a, std::u16string_view b);
// One byte per LBA. Read metadata first, then recompute after loading the
// FAT to include all allocated clusters (including directory data).
std::vector<std::uint8_t> fat_image_sectors(std::span<const std::uint8_t> image);
FatImageCatalog inspect_fat_image(std::span<const std::uint8_t> image);
// Read-only source for a bounded USB disk. Reads must fill the requested
// span or throw. It is never used by the raw disk exporter or the FAT editor.
struct FatReader {
    std::size_t size;
    std::function<void(std::size_t, std::span<std::uint8_t>)> read;
};
FatImageCatalog inspect_fat_media(const FatReader& source);
std::vector<std::uint8_t> read_fat_media_file(const FatReader& source,
                                              std::span<const std::u16string> path);
std::vector<std::uint8_t> read_fat_image_file(std::span<const std::uint8_t> image,
                                              std::span<const std::u16string> path);
// Replacement requires an existing file of the approved size. A directory
// or a changed target is always rejected, without publishing partial edits.
enum class SdEdit : std::uint8_t { import_file, remove, rename, create_directory, replace_file };
struct SdEditRequest {
    SdEdit edit;
    std::vector<std::u16string> path;
    std::u16string new_name;
    std::vector<std::uint8_t> bytes;
    std::optional<std::uint32_t> expected_size;
    std::optional<bool> expected_directory = std::nullopt;
};
// Stage edits to a captured logical disk without changing the input. FAT12 uses
// the same checked directory and allocation editor as FAT16/FAT32.
SdSectorChanges stage_fat_media(const FatReader& source, std::span<const SdEditRequest> requests,
                                const std::function<bool()>& cancelled = {});
std::vector<std::uint8_t> edit_fat_image(std::span<const std::uint8_t> image,
                                         std::span<const SdEditRequest> requests,
                                         const std::function<bool()>& cancelled = {});
// Stage filesystem edits on a quiescent card; Session simulates card removal and reinsertion.
// Progress counts staged requests, not committed files. The last callback
// precedes verification and publication; cancellation remains transactional.
void edit_sd_files(SdController& card, std::span<const SdEditRequest> requests,
                   const std::function<bool()>& cancelled = {},
                   const std::function<void(std::size_t)>& staged = {});
} // namespace emu98
