#pragma once
#include "emu98/types.hpp"
#include <array>
#include <functional>
#include "emu98/storage.hpp"
#include <span>

namespace emu98 {
struct StorageCatalog;
class Machine;
} // namespace emu98
namespace emu98::detail {
StorageFile program_archive(const std::string& name, std::span<const u8> payload);
bool valid_data_record(u8 type, const std::string& name, std::span<const u8> payload);
StorageFile data_archive(u8 type, const std::string& name, std::span<const u8> payload);
void write_msc_programs(const Machine& source, Machine& guest,
                        std::span<const StorageFile> removals, std::span<const StorageFile> writes,
                        const std::function<bool()>& cancelled);
std::vector<u8> msc_flash_volume(std::span<const u8> flash, std::size_t bytes);
StorageCatalog msc_storage_catalog(std::span<const u8> disk);
struct MscInterface {
    u8 configuration, interface_number, out_endpoint, in_endpoint;
};
MscInterface parse_msc_configuration(std::span<const u8> data);
std::array<u8, 31> make_msc_cbw(u32 tag, u32 bytes, std::span<const u8> cdb, bool data_out = false);
void validate_msc_csw(std::span<const u8> csw, u32 tag, u32 requested, u32 received);
} // namespace emu98::detail
