#include "emu98/sd_catalog.hpp"
#include "emu98/cpu.hpp"
#include <algorithm>
#include <bit>
#include <set>

namespace emu98 {
namespace {
using Sector = std::array<u8, 512>;
u32 le16(std::span<const u8> b, std::size_t p) {
    return u32(b[p]) | (u32(b[p + 1]) << 8);
}
u32 le32(std::span<const u8> b, std::size_t p) {
    return le16(b, p) | (le16(b, p + 2) << 16);
}
bool signature(const Sector& b) {
    return b[510] == 0x55 && b[511] == 0xaa;
}
struct LongName {
    std::u16string units;
    unsigned remaining = 0;
    u8 checksum = 0;
    bool valid = false;
    void clear() {
        *this = {};
    }
    void append(std::span<const u8> e) {
        const unsigned part = e[0] & 0x1f;
        if (e[0] & 0x40) {
            clear();
            if (part && part <= 20) {
                remaining = part;
                units.resize(part * 13);
                checksum = e[13];
                valid = true;
            }
        }
        if (!valid || !remaining || part != remaining || checksum != e[13] || e[12] ||
            le16(e, 26) || (e[0] & 0xa0)) {
            clear();
            return;
        }
        constexpr std::array<unsigned, 13> offsets{1, 3, 5, 7, 9, 14, 16, 18, 20, 22, 24, 28, 30};
        for (unsigned i = 0; i < offsets.size(); ++i)
            units[(part - 1) * 13 + i] = char16_t(le16(e, offsets[i]));
        --remaining;
    }
    std::u16string name(std::span<const u8> e) const {
        u8 sum = 0;
        for (unsigned i = 0; i < 11; ++i)
            sum = u8((sum >> 1) + ((sum & 1) << 7) + e[i]);
        if (valid && !remaining && sum == checksum) {
            const auto end = units.find(u'\0');
            const auto n = units.substr(0, end);
            if (!n.empty() && n.size() <= 255 && std::ranges::none_of(n, [](char16_t c) {
                    return c < 32 || c == 0xffff || c == u'/' || c == u'\\';
                }))
                return n;
        }
        std::u16string result;
        for (unsigned i = 0; i < 8 && e[i] != ' '; ++i) {
            u8 c = i == 0 && e[i] == 5 ? 0xe5 : e[i];
            if ((e[12] & 8) && c >= 'A' && c <= 'Z')
                c = u8(c + 32);
            result += char16_t(c);
        }
        if (e[8] != ' ') {
            result += u'.';
            for (unsigned i = 8; i < 11 && e[i] != ' '; ++i) {
                auto c = e[i];
                if ((e[12] & 16) && c >= 'A' && c <= 'Z')
                    c = u8(c + 32);
                result += char16_t(c);
            }
        }
        return result;
    }
};
class Browser {
  public:
    explicit Browser(const SdController& card, std::function<bool()> cancelled = {})
        : card_(card), cancelled_(std::move(cancelled)) {
        if (!card_.present() || card_.busy())
            throw Fault("SD inspection requires an inserted, idle card");
        auto boot = read(0);
        u64 partition_sectors = card_.capacity() / 512;
        // Accept superfloppy BPBs and the first primary FAT partition in an MBR.
        if (!bpb(boot)) {
            if (!signature(boot))
                throw Fault("Unrecognized SD boot sector");
            bool found = false;
            for (unsigned p = 446; p < 510; p += 16) {
                const auto type = boot[p + 4];
                if (type != 4 && type != 6 && type != 0x0e && type != 0x0b && type != 0x0c)
                    continue;
                start_ = le32(boot, p + 8);
                const auto length = le32(boot, p + 12);
                if (!start_ || !length || start_ + length > partition_sectors)
                    throw Fault("Invalid FAT partition bounds");
                partition_sectors = length;
                found = true;
                break;
            }
            if (!found)
                throw Fault("No primary FAT16/FAT32 volume found");
            boot = read(start_);
        }
        if (!bpb(boot))
            throw Fault("Invalid FAT boot sector");
        spc_ = boot[13];
        const u64 reserved = le16(boot, 14), fats = boot[16], roots = le16(boot, 17);
        const u64 sectors16 = le16(boot, 19), fat16 = le16(boot, 22);
        const u64 sectors = sectors16 ? sectors16 : le32(boot, 32);
        fat_size_ = fat16 ? fat16 : le32(boot, 36);
        root_size_ = (roots * 32 + 511) / 512;
        const u64 overhead = reserved + fats * fat_size_ + root_size_;
        if (!reserved || !fats || !fat_size_ || sectors > partition_sectors || sectors <= overhead)
            throw Fault("Invalid FAT filesystem geometry");
        clusters_ = (sectors - overhead) / spc_;
        fat32_ = clusters_ >= 65525;
        if (clusters_ < 4085 || clusters_ >= 0x0ffffff5 ||
            (fat32_ ? fat16 || roots : !fat16 || !roots) ||
            fat_size_ * (fat32_ ? 128 : 256) < clusters_ + 2)
            throw Fault("Unsupported or invalid FAT geometry");
        fat_start_ = start_ + reserved;
        if (fat32_ && (le16(boot, 40) & 0x80)) {
            const auto active = le16(boot, 40) & 0xf;
            if (u64(active) >= fats)
                throw Fault("Invalid active FAT index");
            fat_start_ += active * fat_size_;
        }
        root_start_ = start_ + reserved + fats * fat_size_;
        data_start_ = root_start_ + root_size_;
        root_cluster_ = fat32_ ? le32(boot, 44) & 0x0fffffff : 0;
        root_entries_ = roots;
    }
    std::vector<SdDirectoryEntry> run() {
        return directory(root_cluster_, 0);
    }
    void stream(std::span<const std::u16string> path, u32 expected_size,
                const std::function<void(std::span<const u8>)>& sink) {
        if (path.empty() || !sink)
            throw Fault("Select an SD file");
        const auto catalog = run();
        const auto* entries = &catalog;
        const SdDirectoryEntry* file = nullptr;
        for (std::size_t i = 0; i < path.size(); ++i) {
            file = nullptr;
            for (const auto& entry : *entries) {
                if (entry.name != path[i])
                    continue;
                if (file)
                    throw Fault("Ambiguous SD directory entry");
                file = &entry;
            }
            if (!file || file->directory != (i + 1 < path.size()))
                throw Fault("SD file changed; refresh storage");
            entries = &file->children;
        }
        if (!file || file->size != expected_size)
            throw Fault("SD file changed; refresh storage");
        check_cancelled();
        u64 remaining = file->size;
        if (!remaining)
            return;
        auto cluster = file->first_cluster;
        std::vector<u8> buffer(std::size_t(spc_ * 512));
        // A deterministic chain cannot revisit a cluster and still reach EOC.
        // File length bounds traversal without a file-sized visited set.
        while (remaining) {
            check_cancelled();
            check_cluster(cluster);
            if (visited_.contains(cluster))
                throw Fault("SD file overlaps a directory cluster");
            const auto length = std::size_t(std::min<u64>(remaining, buffer.size()));
            const auto following = next(cluster);
            if ((remaining > length) != (following != 0))
                throw Fault("Invalid SD file allocation chain length");
            const auto offset = (data_start_ + u64(cluster - 2) * spc_) * 512;
            const auto bytes = std::span(buffer).first(length);
            card_.read_media(offset, bytes);
            sink(bytes);
            remaining -= length;
            cluster = following;
        }
        check_cancelled();
    }

  private:
    const SdController& card_;
    std::function<bool()> cancelled_;
    void check_cancelled() const {
        if (cancelled_ && cancelled_())
            throw Fault("SD export cancelled");
    }
    u64 start_ = 0, spc_ = 0, fat_start_ = 0, fat_size_ = 0, clusters_ = 0;
    u64 root_start_ = 0, root_size_ = 0, root_entries_ = 0, data_start_ = 0;
    u32 root_cluster_ = 0;
    bool fat32_ = false;
    std::set<u32> visited_;
    u64 scanned_sectors_ = 0, entries_ = 0;
    Sector read(u64 lba) const {
        if (lba >= card_.capacity() / 512)
            throw Fault("FAT sector out of bounds");
        Sector data{};
        card_.read_media(lba * 512, data);
        return data;
    }
    static bool bpb(const Sector& b) {
        return signature(b) && (b[0] == 0xeb || b[0] == 0xe9) && le16(b, 11) == 512 && b[13] &&
               std::has_single_bit(b[13]) && b[13] <= 128;
    }
    void check_cluster(u32 c) const {
        if (c < 2 || c >= clusters_ + 2 || c >= (fat32_ ? 0x0ffffff0u : 0xfff0u))
            throw Fault("Invalid FAT cluster");
    }
    u32 next(u32 cluster) const {
        const u64 offset = u64(cluster) * (fat32_ ? 4 : 2);
        const auto bytes = read(fat_start_ + offset / 512);
        const auto pos = std::size_t(offset % 512);
        const u32 value = fat32_ ? le32(bytes, pos) & 0x0fffffff : le16(bytes, pos);
        if (value >= (fat32_ ? 0x0ffffff8u : 0xfff8u))
            return 0;
        check_cluster(value);
        return value;
    }
    std::vector<SdDirectoryEntry> directory(u32 cluster, unsigned depth) {
        if (depth > 64)
            throw Fault("SD catalog directory nesting exceeds browser budget");
        std::vector<SdDirectoryEntry> result;
        LongName lfn;
        const auto scan = [&](u64 sector, std::size_t count) {
            check_cancelled();
            if (++scanned_sectors_ > 131072)
                throw Fault("SD catalog exceeds browser read budget");
            const auto bytes = read(sector);
            for (std::size_t i = 0; i < count; ++i) {
                const auto e = std::span(bytes).subspan(i * 32, 32);
                if (!e[0])
                    return true;
                if (e[0] == 0xe5) {
                    lfn.clear();
                    continue;
                }
                if (e[11] == 0x0f) {
                    lfn.append(e);
                    continue;
                }
                auto name = lfn.name(e);
                lfn.clear();
                if ((e[11] & 8) || name.empty() || name == u"." || name == u"..")
                    continue;
                if (++entries_ > 65536)
                    throw Fault("SD catalog exceeds browser entry budget");
                const bool folder = (e[11] & 16) != 0;
                const auto first = le16(e, 26) | (fat32_ ? (le16(e, 20) & 0xfff) << 16 : 0);
                SdDirectoryEntry entry{std::move(name), le32(e, 28), folder, {}, first};
                if (folder) {
                    check_cluster(first);
                    entry.children = directory(first, depth + 1);
                }
                result.push_back(std::move(entry));
            }
            return false;
        };
        if (!fat32_ && depth == 0) {
            for (u64 sector = 0; sector < root_size_; ++sector)
                if (scan(root_start_ + sector,
                         std::size_t(std::min<u64>(16, root_entries_ - sector * 16))))
                    break;
        } else {
            for (;;) {
                check_cluster(cluster);
                if (!visited_.insert(cluster).second)
                    throw Fault("Cyclic or shared FAT directory cluster");
                const u64 first = data_start_ + u64(cluster - 2) * spc_;
                for (u64 sector = 0; sector < spc_; ++sector)
                    if (scan(first + sector, 16))
                        return result;
                cluster = next(cluster);
                if (!cluster)
                    break;
            }
        }
        return result;
    }
};
} // namespace
std::vector<SdDirectoryEntry> read_sd_catalog(const SdController& card) {
    return Browser(card).run();
}
void stream_sd_file(const SdController& card, std::span<const std::u16string> path,
                    u32 expected_size, const std::function<void(std::span<const u8>)>& sink,
                    const std::function<bool()>& cancelled) {
    Browser(card, cancelled).stream(path, expected_size, sink);
}
} // namespace emu98
