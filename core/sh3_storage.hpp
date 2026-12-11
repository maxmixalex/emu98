#pragma once
#include "emu98/session.hpp"

namespace emu98 {
// The stock OS owns allocation, directory metadata and flash programming.
// This object is only used on disposable machines; a failed syscall discards
// the entire transaction instead of attempting to repair a live guest heap.
class Sh3Storage {
  public:
    explicit Sh3Storage(Machine& machine);
    Sh3Storage(const Sh3Storage&) = delete;
    Sh3Storage& operator=(const Sh3Storage&) = delete;
    void close();
    std::vector<UsbEntry> list();
    u32 free_bytes();
    std::vector<u8> get(const std::string& path);
    void put(const std::string& path, std::span<const u8> data);
    void mkdir(const std::string& path);
    void remove_file(const std::string& path);
    void remove_empty_directory(const std::string& path);
    void optimize_storage();
    void set_cancel_check(std::function<bool()> check) {
        cancel_ = std::move(check);
    }

  private:
    Machine& machine_;
    std::function<bool()> cancel_;
    u32 scratch_ = 0;
    void allocate();
    u32 call(u32 id, std::initializer_list<u32> args);
    void check(u32 id, u32 expected, std::initializer_list<u32> args);
    void path(const std::string& guest);
    std::vector<UsbEntry> scan(const std::string& directory);
    void remove(const std::string& guest);
};
std::unique_ptr<Machine> open_sh3_storage_reader(const Machine& source,
                                                 const std::function<bool()>& cancelled = {});
} // namespace emu98
