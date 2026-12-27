#pragma once
#include "emu98/machine.hpp"

#include <algorithm>
#include <functional>
#include <utility>

namespace emu98::detail {
inline bool valid_storage_component(std::string_view name, std::size_t maximum) {
    return !name.empty() && name.size() <= maximum && std::ranges::all_of(name, [](char c) {
        return (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
    });
}
inline std::pair<std::string, std::string> split_storage_path(const std::string& path) {
    const auto slash = path.find('/');
    std::string dir = slash == std::string::npos ? "" : path.substr(0, slash),
                name = slash == std::string::npos ? path : path.substr(slash + 1);
    const auto dot = name.find('.');
    if ((slash != std::string::npos && !valid_storage_component(dir, 8)) ||
        dot == std::string::npos ||
        !valid_storage_component(std::string_view(name).substr(0, dot), 8) ||
        !valid_storage_component(std::string_view(name).substr(dot + 1), 3))
        throw Fault("expected uppercase guest 8.3 path (one optional directory)");
    return {dir, name};
}
inline std::string uppercase_storage_name(std::string name) {
    for (auto& c : name)
        if (c >= 'a' && c <= 'z')
            c = char(c - 'a' + 'A');
    return name;
}
// Native file operations run on an isolated clone with native protocol validation.
inline void storage_run(Machine& machine, u64 cycles, const std::function<bool()>& cancelled) {
    while (cycles) {
        if (cancelled && cancelled())
            throw Fault("Storage operation cancelled");
        const auto budget = std::min<u64>(cycles, 1'000'000);
        machine.run(budget);
        cycles -= budget;
    }
}
inline void boot_storage_idle(Machine& machine, const std::function<bool()>& cancelled = {}) {
    storage_run(machine, 25'000'000, cancelled);
    for (unsigned i = 0; i < 35 && !machine.storage_transfer_idle(); ++i)
        storage_run(machine, 1'000'000, cancelled);
    if (!machine.storage_transfer_idle())
        throw Fault("Native storage cold boot did not reach an idle state");
}
struct NativeStorageTransaction {
    std::unique_ptr<Machine> copy;
    std::vector<u8> post_boot;
    bool live = false;
    std::string sd_digest;
    bool sd_writable = false, sd_modified = false;
    u64 sd_writes = 0;
};
NativeStorageTransaction open_native_storage(std::span<const u8> image, NorProfile nor = {},
                                             const std::function<bool()>& cancelled = {});
NativeStorageTransaction open_live_storage(std::unique_ptr<Machine> copy,
                                           const std::function<bool()>& cancelled = {},
                                           bool main_only = false);
void close_native_storage(NativeStorageTransaction& transaction, bool read_only,
                          const std::function<bool()>& cancelled = {});
void validate_storage_import(std::span<const StorageFile> files, std::string_view directory,
                             std::size_t max_g1a_size);
void import_native_storage(NativeStorageTransaction& transaction,
                           std::span<const StorageFile> files, std::string_view directory,
                           const NorProfile& nor = {},
                           const std::function<void(std::size_t)>& progress = {},
                           const std::function<bool()>& cancelled = {},
                           std::span<const std::string> replace_existing = {});
void exit_serial_exam(Machine& guest);
} // namespace emu98::detail
