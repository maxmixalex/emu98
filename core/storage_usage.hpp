#pragma once
#include "emu98/session.hpp"

namespace emu98::detail {
// This bounded parser only recognizes the validated 25-sector Bfile allocation
// format. It never edits flash or substitutes for the native directory reader.
std::optional<u32> obsolete_storage_bytes(std::span<const u8> flash, const StorageCatalog& catalog);
} // namespace emu98::detail
