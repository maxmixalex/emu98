#pragma once
#include "emu98/session.hpp"

namespace emu98 {
// One native record, in file order. Program names are UTF-8. Other data
// keeps the calculator's fixed identity (e.g. 2LIST3 or MAT_A).
struct G1mRecord {
    std::string name;
    u8 type;
    u32 size;
    std::string group;
    std::string folder;
};
std::vector<G1mRecord> inspect_g1m_records(std::span<const u8> data);
// Only call on single-record files from Machine::main_memory_files().
// External archives must be validated with inspect_g1m_records().
inline bool editable_g1m_file(const StorageFile& file) {
    if ((!file.name.ends_with(".g1m") && !file.name.ends_with(".g2m")) || file.data.size() < 76)
        return false;
    return file.data[52] != '$';
}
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
// Enforce password and program-mode checks even when the bundle has data records.
std::vector<G1mRecord> editor_records(std::span<const u8> data);
std::string native_program_name(std::string_view text);
} // namespace detail
} // namespace emu98
