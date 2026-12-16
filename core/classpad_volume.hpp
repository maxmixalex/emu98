#pragma once
#include "emu98/classpad_session.hpp"
#include <functional>

namespace emu98::classpad_bw::detail {
// A single operation on the firmware's FAT12 or FAT16 partition. The caller owns rollback.
class FlashVolume {
  public:
    using Block = std::vector<u8>;
    using Read = std::function<Block(u32)>;
    using Write = std::function<void(u32, const Block&)>;
    FlashVolume(u32 sectors, Read read, Write write);
    FlashCatalog list(std::string_view directory);
    Block get(std::string_view path);
    FlashCatalog put(std::span<const StorageFile> files, std::string_view directory);

  private:
    struct Row {
        FlashEntry entry;
        u32 cluster;
    };
    struct Directory {
        std::vector<Row> rows;
        std::vector<std::pair<u32, unsigned>> slots;
    };
    Read read_;
    Write write_;
    u32 limit_, stride_, first_fat_, fat_size_, root_, data_, clusters_;
    u32 end_marker_ = 0xfff;
    Block fat_;
    Block read(u32 lba) const;
    void write(u32 lba, const Block& data) const;
    u32 next(u32 cluster) const;
    void link(u32 cluster, u32 value);
    std::vector<u32> chain(u32 cluster) const;
    Directory scan(u32 cluster) const;
    Row lookup(std::string_view path) const;
    u32 folder(std::string_view path) const;
    void validate_tree(u32 cluster, std::set<u32>& owned, unsigned depth) const;
};
} // namespace emu98::classpad_bw::detail
