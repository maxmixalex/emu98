#pragma once
#include "emu98/session.hpp"

namespace emu98 {
// One choice in the native conflict picker. Source and record indexes are
// zero-based. The UTF-8 name may differ when retaining both versions.
struct ProgramSelection {
    std::size_t source, record;
    std::string name;
};
StorageFile select_program_archive(std::span<const StorageFile> files,
                                   std::span<const ProgramSelection> selection);
// Native type FE application files, excluding the fixed $GLOBAL objects.
bool editable_main_record(const StorageFile& file);
inline bool fixed_msc_record(std::string_view path, std::size_t bytes) {
    return (path == "@MainMem/SETUP.g2m" && bytes == 176) ||
           (path == "@MainMem/ALPHAMEM.g1m" && bytes == 772);
}
namespace detail {
std::string native_program_name(std::string_view text);
}
} // namespace emu98
