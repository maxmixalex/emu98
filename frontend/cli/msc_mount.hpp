#pragma once
#include "emu98/session.hpp"
#include <filesystem>
#include <memory>
#include <optional>
#include <string_view>

namespace emu98 {
// Keep the lease for the lifetime of the calculator, including remounts.
std::shared_ptr<const unsigned> reserve_msc_mount_id();
// The callback runs on the frontend owner thread. On Windows it receives
// the actual drive root, otherwise the path to the detached staging VHD.
// A false result discards the guest changes and closes the temporary session.
// An empty path creates a unique VHD in the system temporary directory.
std::optional<std::vector<u8>>
edit_host_msc_disk(const std::filesystem::path& path, std::span<const u8> disk, bool manual,
                   const std::function<bool(const std::filesystem::path&)>& confirm,
                   std::u16string_view rom_name, unsigned instance);
void mount_msc_storage(Session& session, const std::filesystem::path& path, bool manual,
                       const std::filesystem::path& rom);
} // namespace emu98
