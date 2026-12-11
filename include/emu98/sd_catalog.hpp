#pragma once
#include "emu98/sd.hpp"
#include <string>

namespace emu98 {
struct SdDirectoryEntry {
    std::u16string name;
    std::uint32_t size = 0;
    bool directory = false;
    std::vector<SdDirectoryEntry> children;
};
// Read-only filesystem inspection on the session owner thread. No guest
// register accesses, allocation updates or media writes.
std::vector<SdDirectoryEntry> read_sd_catalog(const SdController& card);
} // namespace emu98
