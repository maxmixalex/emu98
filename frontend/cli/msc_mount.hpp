#pragma once
#include "emu98/session.hpp"
#include <filesystem>

namespace emu98 {
void mount_msc_storage(Session& session, const std::filesystem::path& path, bool manual);
}
