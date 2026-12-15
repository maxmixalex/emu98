#pragma once
#include "emu98/session.hpp"
#include <filesystem>
#include <optional>

namespace emu98 {
// The callback runs on the frontend owner thread. On Windows it receives
// the actual drive root, otherwise the path to the detached staging VHD.
// A false result discards the guest changes and retains the staging image.
std::optional<std::vector<u8>>
edit_host_msc_disk(const std::filesystem::path& path, std::span<const u8> disk, bool manual,
                   const std::function<bool(const std::filesystem::path&)>& confirm);
void mount_msc_storage(Session& session, const std::filesystem::path& path, bool manual);
} // namespace emu98
