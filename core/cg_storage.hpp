#pragma once
#include "emu98/session.hpp"

namespace emu98 {
// Native color-OS file services, only on disposable, idle Session forks.
// The original OS owns the filesystem, translation layer and NOR writes.
class CgStorage {
  public:
    explicit CgStorage(Machine& machine, const std::function<bool()>& cancelled = {});
    CgStorage(const CgStorage&) = delete;
    CgStorage& operator=(const CgStorage&) = delete;
    void close();
    std::vector<UsbEntry> list();
    u32 free_bytes();
    std::vector<u8> get(const std::string& name);
    void put(const std::string& name, std::span<const u8> bytes);
    void remove_file(const std::string& name);
    void refresh_addins();
    void set_cancel_check(std::function<bool()> check) {
        cancelled_ = std::move(check);
    }
    static constexpr std::size_t file_limit = 2u * 1024 * 1024;
    static constexpr std::size_t storage_begin = 0xc80000;
    static void validate_import(std::span<const StorageFile> files, std::string_view directory);

  private:
    Machine& m_;
    std::function<bool()> cancelled_;
    u32 scratch_ = 0;
    u32 call(u32 id, std::initializer_list<u32> args);
    void checked(u32 id, u32 expected, std::initializer_list<u32> args);
    void path(const std::string& name);
};
} // namespace emu98
