#pragma once
#include "emu98/session.hpp"
#include <map>

namespace emu98::detail {
// This bounded parser only recognizes the validated 25-sector Bfile allocation
// format. It never edits flash. All writes still go through the firmware.
std::optional<u32> obsolete_storage_bytes(std::span<const u8> flash, const StorageCatalog& catalog);
// Read-only exact per-path contents from a recognized allocation table, admitted
// only when its directories, filenames and lengths match the native catalog.
// Unrecognized layouts fall back to native transfers, not inferred bytes.
using StorageContents = std::map<std::string, std::vector<u8>>;
std::optional<StorageContents> storage_contents(std::span<const u8> flash,
                                                const StorageCatalog& catalog);
struct StorageView {
    StorageCatalog catalog;
    StorageContents files;
};
std::optional<StorageView> inspect_bfile(std::span<const u8> flash);
std::optional<StorageView> cold_bfile(std::span<const u8> flash, const NorProfile& nor,
                                      const std::function<bool()>& cancelled);
} // namespace emu98::detail
