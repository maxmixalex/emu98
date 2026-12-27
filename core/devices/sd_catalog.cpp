#include "emu98/sd_catalog.hpp"
#include "emu98/cpu.hpp"
#include <algorithm>
#include <bit>
#include <set>
#include <limits>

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
        : card_(&card), cancelled_(std::move(cancelled)) {
        if (!card.present() || card.busy())
            throw Fault("SD inspection requires an inserted, idle card");
        initialize(false);
    }
    explicit Browser(const FatReader& source) : reader_(&source) {
        if (!source.read || !source.size || source.size % 512 || source.size > 32 * 1024 * 1024)
            throw Fault("Invalid captured FAT image size");
        initialize(true);
    }
    explicit Browser(std::span<const u8> image) : image_(image) {
        if (image.empty() || image.size() % 512 || image.size() > 32 * 1024 * 1024)
            throw Fault("Invalid captured FAT image size");
        initialize(true);
    }

  private:
    void initialize(bool allow_fat12) {
        auto boot = read(0);
        u64 partition_sectors = capacity() / 512;
        // Accept superfloppy BPBs and the first primary FAT partition in an MBR.
        if (!bpb(boot)) {
            if (!signature(boot))
                throw Fault("Unrecognized SD boot sector");
            bool found = false;
            for (unsigned p = 446; p < 510; p += 16) {
                const auto type = boot[p + 4];
                if (type != 4 && type != 6 && type != 0x0e && type != 0x0b && type != 0x0c &&
                    !(allow_fat12 && type == 1))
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
                throw Fault("No supported primary FAT volume found");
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
        fat12_ = clusters_ < 4085;
        fat32_ = clusters_ >= 65525;
        const auto fat_entries = fat_size_ * (fat32_ ? 128 : 256);
        if (!clusters_ || (fat12_ && !allow_fat12) || clusters_ >= 0x0ffffff5 ||
            (fat32_ ? fat16 || roots : !fat16 || !roots) ||
            (fat12_ ? fat_size_ * 1024 / 3 : fat_entries) < clusters_ + 2)
            throw Fault("Unsupported or invalid FAT geometry");
        first_fat_ = start_ + reserved;
        fat_count_ = fats;
        boot_ = boot;
        fat_start_ = first_fat_;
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

  public:
    std::vector<SdDirectoryEntry> run() {
        return directory(root_cluster_, 0);
    }
    SdVolumeUsage usage() const {
        // Read contiguous FAT chunks rather than making one media request per
        // cluster. FSInfo is only a hint and can be stale after guest edits.
        if (fat12_) {
            u64 free_clusters = 0;
            for (u32 cluster = 2; cluster < clusters_ + 2; ++cluster)
                if (!fat12_value(cluster))
                    ++free_clusters;
            return {clusters_ * spc_ * 512, free_clusters * spc_ * 512};
        }
        const u64 entry_size = fat32_ ? 4 : 2;
        std::vector<u8> buffer(64 * 1024);
        u64 free_clusters = 0;
        for (u64 first = 2; first < clusters_ + 2;) {
            const auto count = std::min<u64>(buffer.size() / entry_size, clusters_ + 2 - first);
            const auto bytes = std::span(buffer).first(std::size_t(count * entry_size));
            read_media(fat_start_ * 512 + first * entry_size, bytes);
            for (std::size_t offset = 0; offset < bytes.size(); offset += std::size_t(entry_size)) {
                const auto value = fat32_ ? le32(bytes, offset) & 0x0fffffff : le16(bytes, offset);
                if (!value)
                    ++free_clusters;
            }
            first += count;
        }
        const u64 cluster_bytes = spc_ * 512;
        return {clusters_ * cluster_bytes, free_clusters * cluster_bytes};
    }
    void stream(std::span<const std::u16string> path, std::optional<u32> expected_size,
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
        if (!file || (expected_size && file->size != *expected_size) || file->size > capacity())
            throw Fault("FAT file size mismatch or out of bounds");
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
            read_media(offset, bytes);
            sink(bytes);
            remaining -= length;
            cluster = following;
        }
        check_cancelled();
    }

  protected:
    const FatReader* reader_ = nullptr;
    const SdController* card_ = nullptr;
    std::span<const u8> image_;
    std::function<bool()> cancelled_;
    u64 capacity() const {
        return card_ ? card_->capacity() : reader_ ? reader_->size : image_.size();
    }
    void read_media(u64 offset, std::span<u8> output) const {
        if (offset > capacity() || output.size() > capacity() - offset)
            throw Fault("FAT media read out of bounds");
        if (card_)
            card_->read_media(offset, output);
        else if (reader_)
            reader_->read(std::size_t(offset), output);
        else
            std::ranges::copy(image_.subspan(std::size_t(offset), output.size()), output.begin());
    }
    u32 fat12_value(u32 cluster) const {
        const auto offset = u64(cluster) + cluster / 2;
        if (offset + 2 > fat_size_ * 512)
            throw Fault("FAT12 entry outside allocation table");
        std::array<u8, 2> bytes{};
        read_media(fat_start_ * 512 + offset, bytes);
        const auto word = le16(bytes, 0);
        return cluster & 1u ? word >> 4 : word & 0xfffu;
    }
    void check_cancelled() const {
        if (cancelled_ && cancelled_())
            throw Fault("SD export cancelled");
    }
    Sector boot_{};
    u64 first_fat_ = 0, fat_count_ = 0;
    u64 start_ = 0, spc_ = 0, fat_start_ = 0, fat_size_ = 0, clusters_ = 0;
    u64 root_start_ = 0, root_size_ = 0, root_entries_ = 0, data_start_ = 0;
    u32 root_cluster_ = 0;
    bool fat12_ = false, fat32_ = false;
    std::set<u32> visited_;
    u64 scanned_sectors_ = 0, entries_ = 0;
    Sector read(u64 lba) const {
        if (lba >= capacity() / 512)
            throw Fault("FAT sector out of bounds");
        Sector data{};
        read_media(lba * 512, data);
        return data;
    }
    static bool bpb(const Sector& b) {
        return signature(b) && (b[0] == 0xeb || b[0] == 0xe9) && le16(b, 11) == 512 && b[13] &&
               std::has_single_bit(b[13]) && b[13] <= 128;
    }
    void check_cluster(u32 c) const {
        const auto reserved = fat32_ ? 0x0ffffff0u : fat12_ ? 0xff0u : 0xfff0u;
        if (c < 2 || c >= clusters_ + 2 || c >= reserved)
            throw Fault("Invalid FAT cluster");
    }
    u32 next(u32 cluster) const {
        if (fat12_) {
            const auto value = fat12_value(cluster);
            if (value >= 0xff8u)
                return 0;
            check_cluster(value);
            return value;
        }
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
// Edit an overlay of complete sectors; no guest-visible partial FAT changes.
class Editor : public Browser {
    using Slot = u64;
    using Entry = std::array<u8, 32>;
    struct Record {
        std::u16string name;
        Entry raw;
        std::vector<Slot> slots;
        u32 cluster;
        bool folder;
    };
    SdSectorChanges changes_;
    mutable std::optional<std::pair<u64, Sector>> cache_;
    std::set<u32> owned_;
    u32 hint_ = 2;
    u64 inspected_ = 0;
    static void put16(std::span<u8> b, std::size_t p, u32 v) {
        b[p] = u8(v);
        b[p + 1] = u8(v >> 8);
    }
    static void put32(std::span<u8> b, std::size_t p, u32 v) {
        put16(b, p, v);
        put16(b, p + 2, v >> 16);
    }
    Sector sector(u64 lba) const {
        if (const auto it = changes_.find(lba); it != changes_.end())
            return it->second;
        if (!cache_ || cache_->first != lba)
            cache_ = std::pair(lba, read(lba));
        return cache_->second;
    }
    Sector& modify(u64 lba) {
        if (auto it = changes_.find(lba); it != changes_.end())
            return it->second;
        return changes_.emplace(lba, read(lba)).first->second;
    }
    void cancellation() const {
        if (cancelled_ && cancelled_())
            throw Fault("SD edit cancelled");
    }
    u32 fat(u32 cluster, u64 table) const {
        if (fat12_) {
            const auto off = u64(cluster) + cluster / 2;
            if (off + 2 > fat_size_ * 512)
                throw Fault("FAT12 entry outside allocation table");
            const auto first = sector(table + off / 512);
            const auto pos = std::size_t(off % 512);
            const u32 word =
                u32(first[pos]) |
                (u32(pos == 511 ? sector(table + off / 512 + 1)[0] : first[pos + 1]) << 8);
            return cluster & 1u ? word >> 4 : word & 0xfffu;
        }
        const u64 off = u64(cluster) * (fat32_ ? 4 : 2);
        const auto b = sector(table + off / 512);
        const auto pos = std::size_t(off % 512);
        return fat32_ ? le32(b, pos) & 0x0fffffff : le16(b, pos);
    }
    u32 end() const {
        return fat32_ ? 0x0fffffffu : fat12_ ? 0xfffu : 0xffffu;
    }
    u32 following(u32 c) const {
        const auto v = fat(c, fat_start_);
        if (v >= (fat32_ ? 0x0ffffff8u : fat12_ ? 0xff8u : 0xfff8u))
            return 0;
        check_cluster(v);
        return v;
    }
    void set_fat(u32 c, u32 value) {
        check_cluster(c);
        const bool mirrored = !(fat32_ && (le16(boot_, 40) & 0x80));
        const u32 original = fat(c, fat_start_);
        if (mirrored)
            for (u64 i = 0; i < fat_count_; ++i)
                if (fat(c, first_fat_ + i * fat_size_) != original)
                    throw Fault("FAT copies disagree at an edited cluster");
        if (fat12_) {
            const auto off = u64(c) + c / 2;
            const auto pos = std::size_t(off % 512);
            for (u64 i = 0; i < fat_count_; ++i) {
                const auto table = first_fat_ + i * fat_size_;
                auto& first = modify(table + off / 512);
                auto& low = first[pos];
                auto& high = pos == 511 ? modify(table + off / 512 + 1)[0] : first[pos + 1];
                const auto word = u32(low) | u32(high) << 8;
                const auto packed = c & 1u ? (word & 15u) | (value << 4) : (word & 0xf000u) | value;
                low = u8(packed);
                high = u8(packed >> 8);
            }
            return;
        }
        const u64 off = u64(c) * (fat32_ ? 4 : 2);
        const auto pos = std::size_t(off % 512);
        for (u64 i = 0; i < (mirrored ? fat_count_ : 1); ++i) {
            const auto table = mirrored ? first_fat_ + i * fat_size_ : fat_start_;
            auto& b = modify(table + off / 512);
            if (fat32_)
                put32(b, pos, (le32(b, pos) & 0xf0000000u) | value);
            else
                put16(b, pos, value);
        }
    }
    u64 cluster_sector(u32 c) const {
        check_cluster(c);
        return data_start_ + u64(c - 2) * spc_;
    }
    u32 allocate() {
        const auto reserved = fat32_ ? 0x0ffffff0u : fat12_ ? 0xff0u : 0xfff0u;
        const auto limit = u32(std::min<u64>(clusters_ + 2, reserved));
        if (hint_ >= limit)
            hint_ = 2;
        const auto initial = hint_;
        do {
            cancellation();
            const auto c = hint_++;
            if (hint_ >= limit)
                hint_ = 2;
            if (!owned_.contains(c) && fat(c, fat_start_) == 0) {
                set_fat(c, end());
                owned_.insert(c);
                return c;
            }
        } while (hint_ != initial);
        throw Fault("SD card has no free clusters");
    }
    std::vector<u32> chain(u32 first) const {
        std::vector<u32> result;
        std::set<u32> seen;
        for (auto c = first; c; c = following(c)) {
            cancellation();
            check_cluster(c);
            if (!seen.insert(c).second)
                throw Fault("Cyclic FAT chain");
            result.push_back(c);
        }
        return result;
    }
    std::vector<Slot> slots(u32 directory) const {
        std::vector<Slot> result;
        const auto append = [&](u64 first, u64 count) {
            if (count > 131072u * 16u - result.size())
                throw Fault("SD directory exceeds browser read budget");
            for (u64 i = 0; i < count; ++i)
                result.push_back(first * 512 + i * 32);
        };
        if (!fat32_ && directory == 0)
            append(root_start_, root_entries_);
        else
            for (auto c : chain(directory))
                append(cluster_sector(c), spc_ * 16);
        return result;
    }
    Entry entry(Slot offset) const {
        const auto b = sector(offset / 512);
        Entry result{};
        std::copy_n(b.begin() + std::ptrdiff_t(offset % 512), 32, result.begin());
        return result;
    }
    void put_entry(Slot offset, const Entry& raw) {
        auto& b = modify(offset / 512);
        std::copy(raw.begin(), raw.end(), b.begin() + std::ptrdiff_t(offset % 512));
    }
    static u8 checksum(const Entry& raw) {
        u8 sum = 0;
        for (unsigned i = 0; i < 11; ++i)
            sum = u8((sum >> 1) + ((sum & 1) << 7) + raw[i]);
        return sum;
    }
    std::vector<Record> records(u32 directory) const {
        std::vector<Record> result;
        LongName lfn;
        std::vector<Slot> long_slots;
        for (auto offset : slots(directory)) {
            cancellation();
            const auto raw = entry(offset);
            if (!raw[0])
                break;
            if (raw[0] == 0xe5) {
                lfn.clear();
                long_slots.clear();
                continue;
            }
            if (raw[11] == 0x0f) {
                if (raw[0] & 0x40)
                    long_slots.clear();
                lfn.append(raw);
                if (lfn.valid)
                    long_slots.push_back(offset);
                else
                    long_slots.clear();
                continue;
            }
            const auto name = lfn.name(raw);
            if (!lfn.valid || lfn.remaining || lfn.checksum != checksum(raw))
                long_slots.clear();
            long_slots.push_back(offset);
            if (!(raw[11] & 8) && !name.empty() && name != u"." && name != u"..") {
                const auto c = le16(raw, 26) | (fat32_ ? (le16(raw, 20) & 0xfff) << 16 : 0);
                result.push_back({name, raw, long_slots, c, bool(raw[11] & 16)});
            }
            lfn.clear();
            long_slots.clear();
        }
        return result;
    }
    void claim(u32 first, bool folder, u32 size, unsigned depth) {
        if (depth > 64)
            throw Fault("Invalid SD directory nesting");
        auto allocation = chain(first);
        if ((!folder && allocation.size() != (u64(size) + spc_ * 512 - 1) / (spc_ * 512)) ||
            (folder && !first && fat32_))
            throw Fault("Invalid FAT allocation length");
        for (auto c : allocation)
            if (!owned_.insert(c).second)
                throw Fault("Cross-linked FAT allocation");
        if (!folder)
            return;
        for (const auto& r : records(first)) {
            if (++inspected_ > 65536)
                throw Fault("SD filesystem exceeds directory inspection budget");
            if (r.folder && !r.cluster)
                throw Fault("Invalid FAT directory cluster");
            claim(r.cluster, r.folder, le32(r.raw, 28), depth + 1);
        }
    }
    // Unicode simple single-code-unit uppercase mappings (Unicode 15.1.0).
    // This avoids locale-dependent comparisons and detects non-ASCII VFAT collisions.
    static char16_t folded(char16_t c) {
        struct Range {
            u16 first, last;
            unsigned step;
            int delta;
        };
        static constexpr Range ranges[]{
            {0x0061, 0x007a, 1, -32},    {0x00b5, 0x00b5, 1, 743},   {0x00e0, 0x00f6, 1, -32},
            {0x00f8, 0x00fe, 1, -32},    {0x00ff, 0x00ff, 1, 121},   {0x0101, 0x012f, 2, -1},
            {0x0131, 0x0131, 1, -232},   {0x0133, 0x0137, 2, -1},    {0x013a, 0x0148, 2, -1},
            {0x014b, 0x0177, 2, -1},     {0x017a, 0x017e, 2, -1},    {0x017f, 0x017f, 1, -300},
            {0x0180, 0x0180, 1, 195},    {0x0183, 0x0185, 2, -1},    {0x0188, 0x0188, 1, -1},
            {0x018c, 0x018c, 1, -1},     {0x0192, 0x0192, 1, -1},    {0x0195, 0x0195, 1, 97},
            {0x0199, 0x0199, 1, -1},     {0x019a, 0x019a, 1, 163},   {0x019e, 0x019e, 1, 130},
            {0x01a1, 0x01a5, 2, -1},     {0x01a8, 0x01a8, 1, -1},    {0x01ad, 0x01ad, 1, -1},
            {0x01b0, 0x01b0, 1, -1},     {0x01b4, 0x01b6, 2, -1},    {0x01b9, 0x01b9, 1, -1},
            {0x01bd, 0x01bd, 1, -1},     {0x01bf, 0x01bf, 1, 56},    {0x01c5, 0x01c5, 1, -1},
            {0x01c6, 0x01c6, 1, -2},     {0x01c8, 0x01c8, 1, -1},    {0x01c9, 0x01c9, 1, -2},
            {0x01cb, 0x01cb, 1, -1},     {0x01cc, 0x01cc, 1, -2},    {0x01ce, 0x01dc, 2, -1},
            {0x01dd, 0x01dd, 1, -79},    {0x01df, 0x01ef, 2, -1},    {0x01f2, 0x01f2, 1, -1},
            {0x01f3, 0x01f3, 1, -2},     {0x01f5, 0x01f5, 1, -1},    {0x01f9, 0x021f, 2, -1},
            {0x0223, 0x0233, 2, -1},     {0x023c, 0x023c, 1, -1},    {0x023f, 0x0240, 1, 10815},
            {0x0242, 0x0242, 1, -1},     {0x0247, 0x024f, 2, -1},    {0x0250, 0x0250, 1, 10783},
            {0x0251, 0x0251, 1, 10780},  {0x0252, 0x0252, 1, 10782}, {0x0253, 0x0253, 1, -210},
            {0x0254, 0x0254, 1, -206},   {0x0256, 0x0257, 1, -205},  {0x0259, 0x0259, 1, -202},
            {0x025b, 0x025b, 1, -203},   {0x025c, 0x025c, 1, 42319}, {0x0260, 0x0260, 1, -205},
            {0x0261, 0x0261, 1, 42315},  {0x0263, 0x0263, 1, -207},  {0x0265, 0x0265, 1, 42280},
            {0x0266, 0x0266, 1, 42308},  {0x0268, 0x0268, 1, -209},  {0x0269, 0x0269, 1, -211},
            {0x026a, 0x026a, 1, 42308},  {0x026b, 0x026b, 1, 10743}, {0x026c, 0x026c, 1, 42305},
            {0x026f, 0x026f, 1, -211},   {0x0271, 0x0271, 1, 10749}, {0x0272, 0x0272, 1, -213},
            {0x0275, 0x0275, 1, -214},   {0x027d, 0x027d, 1, 10727}, {0x0280, 0x0280, 1, -218},
            {0x0282, 0x0282, 1, 42307},  {0x0283, 0x0283, 1, -218},  {0x0287, 0x0287, 1, 42282},
            {0x0288, 0x0288, 1, -218},   {0x0289, 0x0289, 1, -69},   {0x028a, 0x028b, 1, -217},
            {0x028c, 0x028c, 1, -71},    {0x0292, 0x0292, 1, -219},  {0x029d, 0x029d, 1, 42261},
            {0x029e, 0x029e, 1, 42258},  {0x0345, 0x0345, 1, 84},    {0x0371, 0x0373, 2, -1},
            {0x0377, 0x0377, 1, -1},     {0x037b, 0x037d, 1, 130},   {0x03ac, 0x03ac, 1, -38},
            {0x03ad, 0x03af, 1, -37},    {0x03b1, 0x03c1, 1, -32},   {0x03c2, 0x03c2, 1, -31},
            {0x03c3, 0x03cb, 1, -32},    {0x03cc, 0x03cc, 1, -64},   {0x03cd, 0x03ce, 1, -63},
            {0x03d0, 0x03d0, 1, -62},    {0x03d1, 0x03d1, 1, -57},   {0x03d5, 0x03d5, 1, -47},
            {0x03d6, 0x03d6, 1, -54},    {0x03d7, 0x03d7, 1, -8},    {0x03d9, 0x03ef, 2, -1},
            {0x03f0, 0x03f0, 1, -86},    {0x03f1, 0x03f1, 1, -80},   {0x03f2, 0x03f2, 1, 7},
            {0x03f3, 0x03f3, 1, -116},   {0x03f5, 0x03f5, 1, -96},   {0x03f8, 0x03f8, 1, -1},
            {0x03fb, 0x03fb, 1, -1},     {0x0430, 0x044f, 1, -32},   {0x0450, 0x045f, 1, -80},
            {0x0461, 0x0481, 2, -1},     {0x048b, 0x04bf, 2, -1},    {0x04c2, 0x04ce, 2, -1},
            {0x04cf, 0x04cf, 1, -15},    {0x04d1, 0x052f, 2, -1},    {0x0561, 0x0586, 1, -48},
            {0x10d0, 0x10fa, 1, 3008},   {0x10fd, 0x10ff, 1, 3008},  {0x13f8, 0x13fd, 1, -8},
            {0x1c80, 0x1c80, 1, -6254},  {0x1c81, 0x1c81, 1, -6253}, {0x1c82, 0x1c82, 1, -6244},
            {0x1c83, 0x1c84, 1, -6242},  {0x1c85, 0x1c85, 1, -6243}, {0x1c86, 0x1c86, 1, -6236},
            {0x1c87, 0x1c87, 1, -6181},  {0x1c88, 0x1c88, 1, 35266}, {0x1d79, 0x1d79, 1, 35332},
            {0x1d7d, 0x1d7d, 1, 3814},   {0x1d8e, 0x1d8e, 1, 35384}, {0x1e01, 0x1e95, 2, -1},
            {0x1e9b, 0x1e9b, 1, -59},    {0x1ea1, 0x1eff, 2, -1},    {0x1f00, 0x1f07, 1, 8},
            {0x1f10, 0x1f15, 1, 8},      {0x1f20, 0x1f27, 1, 8},     {0x1f30, 0x1f37, 1, 8},
            {0x1f40, 0x1f45, 1, 8},      {0x1f51, 0x1f57, 2, 8},     {0x1f60, 0x1f67, 1, 8},
            {0x1f70, 0x1f71, 1, 74},     {0x1f72, 0x1f75, 1, 86},    {0x1f76, 0x1f77, 1, 100},
            {0x1f78, 0x1f79, 1, 128},    {0x1f7a, 0x1f7b, 1, 112},   {0x1f7c, 0x1f7d, 1, 126},
            {0x1fb0, 0x1fb1, 1, 8},      {0x1fbe, 0x1fbe, 1, -7205}, {0x1fd0, 0x1fd1, 1, 8},
            {0x1fe0, 0x1fe1, 1, 8},      {0x1fe5, 0x1fe5, 1, 7},     {0x214e, 0x214e, 1, -28},
            {0x2170, 0x217f, 1, -16},    {0x2184, 0x2184, 1, -1},    {0x24d0, 0x24e9, 1, -26},
            {0x2c30, 0x2c5f, 1, -48},    {0x2c61, 0x2c61, 1, -1},    {0x2c65, 0x2c65, 1, -10795},
            {0x2c66, 0x2c66, 1, -10792}, {0x2c68, 0x2c6c, 2, -1},    {0x2c73, 0x2c73, 1, -1},
            {0x2c76, 0x2c76, 1, -1},     {0x2c81, 0x2ce3, 2, -1},    {0x2cec, 0x2cee, 2, -1},
            {0x2cf3, 0x2cf3, 1, -1},     {0x2d00, 0x2d25, 1, -7264}, {0x2d27, 0x2d27, 1, -7264},
            {0x2d2d, 0x2d2d, 1, -7264},  {0xa641, 0xa66d, 2, -1},    {0xa681, 0xa69b, 2, -1},
            {0xa723, 0xa72f, 2, -1},     {0xa733, 0xa76f, 2, -1},    {0xa77a, 0xa77c, 2, -1},
            {0xa77f, 0xa787, 2, -1},     {0xa78c, 0xa78c, 1, -1},    {0xa791, 0xa793, 2, -1},
            {0xa794, 0xa794, 1, 48},     {0xa797, 0xa7a9, 2, -1},    {0xa7b5, 0xa7c3, 2, -1},
            {0xa7c8, 0xa7ca, 2, -1},     {0xa7d1, 0xa7d1, 1, -1},    {0xa7d7, 0xa7d9, 2, -1},
            {0xa7f6, 0xa7f6, 1, -1},     {0xab53, 0xab53, 1, -928},  {0xab70, 0xabbf, 1, -38864},
            {0xff41, 0xff5a, 1, -32},
        };
        for (const auto& range : ranges) {
            if (c < range.first)
                break;
            if (c <= range.last && (c - range.first) % range.step == 0)
                return char16_t(int(c) + range.delta);
        }
        return c;
    }
    static bool equal_name(std::u16string_view a, std::u16string_view b) {
        return a.size() == b.size() && std::ranges::equal(a, b, {}, folded, folded);
    }
    static void validate_name(std::u16string_view name) {
        if (name.empty() || name.size() > 255 || name == u"." || name == u".." ||
            name.back() == u' ' || name.back() == u'.')
            throw Fault("Invalid FAT filename");
        for (std::size_t i = 0; i < name.size(); ++i) {
            const auto c = name[i];
            if (c < 32 || c == 0xffff ||
                std::u16string_view(u"\"*/:<>?\\|").find(c) != std::u16string_view::npos)
                throw Fault("Invalid FAT filename");
            if (c >= 0xd800 && c <= 0xdbff) {
                if (++i >= name.size() || name[i] < 0xdc00 || name[i] > 0xdfff)
                    throw Fault("Invalid FAT UTF-16 filename");
            } else if (c >= 0xdc00 && c <= 0xdfff)
                throw Fault("Invalid FAT UTF-16 filename");
        }
    }
    Record find(u32 directory, std::u16string_view name) const {
        std::optional<Record> result;
        for (auto& r : records(directory))
            if (r.name == name) {
                if (result)
                    throw Fault("Ambiguous SD directory entry");
                result = std::move(r);
            }
        if (!result)
            throw Fault("SD entry changed; refresh storage");
        return std::move(*result);
    }
    u32 parent(std::span<const std::u16string> path) const {
        u32 directory = root_cluster_;
        for (const auto& name : path) {
            const auto r = find(directory, name);
            if (!r.folder)
                throw Fault("SD path is not a directory");
            directory = r.cluster;
        }
        return directory;
    }
    static bool short_char(char16_t c) {
        return (c >= u'A' && c <= u'Z') || (c >= u'0' && c <= u'9') ||
               std::u16string_view(u"$%'-_@~`!(){}^#&").find(c) != std::u16string_view::npos;
    }
    Entry named_entry(u32 directory, std::u16string_view name, Entry raw) const {
        validate_name(name);
        const auto existing = records(directory);
        for (const auto& r : existing)
            if (equal_name(r.name, name) || equal_name(LongName{}.name(r.raw), name))
                throw Fault("SD filename already exists");
        const auto dot = name.rfind(u'.');
        const auto base = name.substr(0, dot);
        const auto ext =
            dot == std::u16string_view::npos ? std::u16string_view{} : name.substr(dot + 1);
        const auto unused = [&](std::u16string_view b, std::u16string_view e) {
            std::fill_n(raw.begin(), 11, u8(' '));
            std::transform(b.begin(), b.end(), raw.begin(), [](char16_t c) { return u8(c); });
            std::transform(e.begin(), e.end(), raw.begin() + 8, [](char16_t c) { return u8(c); });
            raw[12] = 0;
            const auto alias = LongName{}.name(raw);
            return std::ranges::none_of(existing, [&](const Record& r) {
                return std::equal(raw.begin(), raw.begin() + 11, r.raw.begin()) ||
                       equal_name(r.name, alias);
            });
        };
        if (!base.empty() && base.size() <= 8 && ext.size() <= 3 &&
            std::ranges::all_of(base, short_char) && std::ranges::all_of(ext, short_char) &&
            unused(base, ext))
            return raw;
        std::u16string stem, suffix;
        for (auto c : base) {
            c = folded(c);
            if (short_char(c))
                stem += c;
        }
        if (stem.empty())
            stem = u"FILE";
        for (auto c : ext) {
            c = folded(c);
            if (short_char(c) && suffix.size() < 3)
                suffix += c;
        }
        for (unsigned n = 1; n < 10000000; ++n) {
            cancellation();
            const auto digits = std::to_string(n);
            auto alias = stem.substr(0, 7 - digits.size());
            alias += u'~';
            for (char c : digits)
                alias += char16_t(c);
            if (unused(alias, suffix))
                return raw;
        }
        throw Fault("FAT short filename namespace exhausted");
    }
    static std::vector<Entry> encoded(std::u16string_view name, const Entry& raw) {
        std::vector<Entry> result;
        if (LongName{}.name(raw) != name) {
            const auto count = (name.size() + 12) / 13;
            constexpr std::array<unsigned, 13> offsets{1,  3,  5,  7,  9,  14, 16,
                                                       18, 20, 22, 24, 28, 30};
            for (auto part = count; part; --part) {
                Entry lfn{};
                lfn[0] = u8(part | (part == count ? 0x40 : 0));
                lfn[11] = 0x0f;
                lfn[13] = checksum(raw);
                for (std::size_t i = 0; i < offsets.size(); ++i) {
                    const auto pos = (part - 1) * 13 + i;
                    put16(lfn, offsets[i],
                          pos < name.size()    ? name[pos]
                          : pos == name.size() ? 0
                                               : 0xffff);
                }
                result.push_back(lfn);
            }
        }
        result.push_back(raw);
        return result;
    }
    void insert(u32 directory, std::span<const Entry> values) {
        for (;;) {
            auto offsets = slots(directory);
            std::size_t run = 0;
            bool ended = false;
            for (std::size_t i = 0; i < offsets.size(); ++i) {
                const auto raw = entry(offsets[i]);
                ended = ended || raw[0] == 0;
                run = ended || raw[0] == 0xe5 ? run + 1 : 0;
                if (run == values.size()) {
                    const auto begin = i + 1 - run;
                    for (std::size_t j = 0; j < run; ++j)
                        put_entry(offsets[begin + j], values[j]);
                    if (ended && i + 1 < offsets.size())
                        put_entry(offsets[i + 1], Entry{});
                    return;
                }
            }
            if (!fat32_ && !directory)
                throw Fault("FAT16 root directory is full");
            const auto tail = chain(directory).back();
            const auto added = allocate();
            set_fat(tail, added);
            for (u64 i = 0; i < spc_; ++i)
                modify(cluster_sector(added) + i).fill(0);
        }
    }
    void erase_slots(const Record& r) {
        for (auto offset : r.slots)
            modify(offset / 512)[std::size_t(offset % 512)] = 0xe5;
    }
    void set_first(Entry& raw, u32 c) const {
        put16(raw, 26, c);
        put16(raw, 20, fat32_ ? c >> 16 : 0);
    }
    void invalidate_fsinfo() {
        if (!fat32_)
            return;
        const u64 info = le16(boot_, 48), backup = le16(boot_, 50), reserved = le16(boot_, 14);
        if (!info || info >= reserved)
            return;
        for (u64 offset : {info, backup ? backup + info : info}) {
            if (offset >= reserved)
                continue;
            const auto b = sector(start_ + offset);
            if (le32(b, 0) == 0x41615252 && le32(b, 484) == 0x61417272 &&
                le32(b, 508) == 0xaa550000) {
                auto& target = modify(start_ + offset);
                put32(target, 488, 0xffffffffu);
                put32(target, 492, 0xffffffffu);
            }
        }
    }
    void edit(const SdEditRequest& request) {
        cancellation();
        if (request.path.empty())
            throw Fault("Cannot edit the SD volume root");
        const auto dir = parent(std::span(request.path).first(request.path.size() - 1));
        const auto& name = request.path.back();
        if (request.edit == SdEdit::remove || request.edit == SdEdit::rename) {
            const auto r = find(dir, name);
            if ((request.expected_directory && r.folder != *request.expected_directory) ||
                (request.expected_size && (r.folder || le32(r.raw, 28) != *request.expected_size)))
                throw Fault("FAT entry changed; refresh storage");
            if (r.raw[11] & 1)
                throw Fault("SD entry is read-only");
            if (request.edit == SdEdit::remove) {
                if (r.folder && !records(r.cluster).empty())
                    throw Fault("Delete directory contents first");
                erase_slots(r);
                for (auto c : chain(r.cluster)) {
                    set_fat(c, 0);
                    owned_.erase(c);
                    hint_ = std::min(hint_, c);
                }
            } else {
                if (name == request.new_name)
                    return;
                erase_slots(r);
                const auto raw = named_entry(dir, request.new_name, r.raw);
                insert(dir, encoded(request.new_name, raw));
            }
            return;
        }
        if (request.edit == SdEdit::replace_file) {
            if (!request.expected_size)
                throw Fault("FAT entry changed; refresh storage");
            edit({SdEdit::remove, request.path, {}, {}, request.expected_size, false});
        }
        const bool folder = request.edit == SdEdit::create_directory;
        if (!folder && request.edit != SdEdit::import_file && request.edit != SdEdit::replace_file)
            throw Fault("Unsupported SD edit");
        if (request.bytes.size() > std::numeric_limits<u32>::max() ||
            (folder && !request.bytes.empty()))
            throw Fault("Invalid FAT file size");
        Entry raw{};
        raw[11] = folder ? 16 : 32;
        for (auto date : {16u, 18u, 24u})
            put16(raw, date, 0x21);
        raw = named_entry(dir, name, raw);
        u32 first = 0, last = 0;
        std::size_t offset = 0;
        while (offset < request.bytes.size() || (folder && !first)) {
            const auto c = allocate();
            if (last)
                set_fat(last, c);
            else
                first = c;
            last = c;
            for (u64 i = 0; i < spc_; ++i) {
                cancellation();
                auto& b = modify(cluster_sector(c) + i);
                b.fill(0);
                const auto n = std::min<std::size_t>(512, request.bytes.size() - offset);
                if (n) {
                    std::copy_n(request.bytes.begin() + std::ptrdiff_t(offset), n, b.begin());
                    offset += n;
                }
            }
        }
        set_first(raw, first);
        put32(raw, 28, u32(request.bytes.size()));
        if (folder) {
            Entry dot{}, dotdot{};
            std::fill_n(dot.begin(), 11, u8(' '));
            dot[0] = '.';
            dot[11] = 16;
            set_first(dot, first);
            dotdot = dot;
            dotdot[1] = '.';
            set_first(dotdot, dir == root_cluster_ ? 0 : dir);
            const auto at = cluster_sector(first) * 512;
            put_entry(at, dot);
            put_entry(at + 32, dotdot);
        }
        insert(dir, encoded(name, raw));
    }

  public:
    static bool matches(std::u16string_view a, std::u16string_view b) {
        return equal_name(a, b);
    }
    Editor(const SdController& card, const std::function<bool()>& cancelled)
        : Browser(card, cancelled) {}
    Editor(const FatReader& source, const std::function<bool()>& cancelled) : Browser(source) {
        cancelled_ = cancelled;
    }
    SdSectorChanges edits(std::span<const SdEditRequest> requests) {
        stage(requests);
        return std::move(changes_);
    }
    Editor(std::span<const u8> image, const std::function<bool()>& cancelled) : Browser(image) {
        cancelled_ = cancelled;
    }
    std::vector<u8> sectors() const {
        std::vector<u8> result(image_.size() / 512);
        std::fill_n(result.begin(), std::size_t(data_start_), u8(1));
        for (u32 c = 2; c < clusters_ + 2; ++c)
            if (fat(c, fat_start_))
                std::fill_n(result.begin() + std::ptrdiff_t(cluster_sector(c)), std::size_t(spc_),
                            u8(1));
        return result;
    }
    void label_volume(std::span<u8> image, std::span<const u8, 11> label) {
        // Windows reads the volume ID directory entry, not just the BPB.
        // Never overwrite a live file or LFN slot, even on a full root.
        const auto offsets = slots(root_cluster_);
        std::optional<std::size_t> slot;
        for (std::size_t i = 0; i < offsets.size(); ++i) {
            const auto raw = entry(offsets[i]);
            if (raw[0] && raw[0] != 0xe5 && (raw[11] & 0x3f) == 8) {
                slot = i;
                break;
            }
            if (!slot && (raw[0] == 0xe5 || !raw[0]))
                slot = i;
            if (!raw[0])
                break;
        }
        if (slot) {
            auto target = image.subspan(std::size_t(offsets[*slot]), 32);
            // Preserve end-of-directory semantics when appending a label.
            if (!target.front() && *slot + 1 < offsets.size())
                image[std::size_t(offsets[*slot + 1])] = 0;
            std::ranges::fill(target, u8{});
            std::ranges::copy(label, target.begin());
            // 0xe5 may be an OEM lead byte. In a directory it is also the
            // deletion marker, so FAT escapes it as 0x05 in the first slot.
            if (target.front() == 0xe5)
                target.front() = 0x05;
            target[11] = 8;
        }
        auto boot = image.subspan(std::size_t(start_) * 512, 512);
        const auto signature_pos = fat32_ ? 66u : 38u;
        if (boot[signature_pos] == 0x29)
            std::ranges::copy(label, boot.begin() + signature_pos + 5);
    }
    void stage(std::span<const SdEditRequest> requests,
               const std::function<void(std::size_t)>& staged = {}) {
        claim(root_cluster_, true, 0, 0);
        std::size_t completed = 0;
        for (const auto& request : requests) {
            edit(request);
            if (staged)
                staged(++completed);
            cancellation();
        }
        owned_.clear();
        inspected_ = 0;
        claim(root_cluster_, true, 0, 0);
        invalidate_fsinfo();
        cancellation();
    }
    void apply(SdController& card, std::span<const SdEditRequest> requests,
               const std::function<void(std::size_t)>& staged) {
        if (!card.writable())
            throw Fault("SD card is read-only");
        stage(requests, staged);
        card.apply_media_changes(changes_);
    }
    std::vector<u8> edited_image(std::span<const u8> image,
                                 std::span<const SdEditRequest> requests) {
        stage(requests);
        std::vector<u8> result(image.begin(), image.end());
        for (const auto& [lba, bytes] : changes_) {
            if (lba >= result.size() / 512)
                throw Fault("FAT edit outside captured volume");
            std::ranges::copy(bytes, result.begin() + std::ptrdiff_t(lba * 512));
        }
        return result;
    }
};
} // namespace
std::vector<u8> fat_image_sectors(std::span<const u8> image) {
    return Editor(image, {}).sectors();
}
void label_fat_image(std::span<u8> image, std::span<const u8, 11> label) {
    Editor(image, {}).label_volume(image, label);
}
bool same_fat_name(std::u16string_view a, std::u16string_view b) {
    return Editor::matches(a, b);
}
FatImageCatalog inspect_fat_image(std::span<const u8> image) {
    Browser browser(image);
    return {browser.run(), browser.usage()};
}
FatImageCatalog inspect_fat_media(const FatReader& source) {
    Browser browser(source);
    return {browser.run(), browser.usage()};
}
namespace {
std::vector<u8> read_file(Browser browser, std::size_t capacity,
                          std::span<const std::u16string> path) {
    std::vector<u8> data;
    browser.stream(path, std::nullopt, [&](std::span<const u8> bytes) {
        if (bytes.size() > capacity - data.size())
            throw Fault("FAT file exceeds captured volume");
        data.insert(data.end(), bytes.begin(), bytes.end());
    });
    return data;
}
} // namespace
std::vector<u8> read_fat_image_file(std::span<const u8> image,
                                    std::span<const std::u16string> path) {
    return read_file(Browser(image), image.size(), path);
}
std::vector<u8> read_fat_media_file(const FatReader& source, std::span<const std::u16string> path) {
    return read_file(Browser(source), source.size, path);
}
std::vector<SdDirectoryEntry> read_sd_catalog(const SdController& card) {
    return Browser(card).run();
}
SdVolumeUsage read_sd_volume_usage(const SdController& card) {
    return Browser(card).usage();
}
void stream_sd_file(const SdController& card, std::span<const std::u16string> path,
                    u32 expected_size, const std::function<void(std::span<const u8>)>& sink,
                    const std::function<bool()>& cancelled) {
    Browser(card, cancelled).stream(path, expected_size, sink);
}
SdSectorChanges stage_fat_media(const FatReader& source, std::span<const SdEditRequest> requests,
                                const std::function<bool()>& cancelled) {
    return Editor(source, cancelled).edits(requests);
}
std::vector<u8> edit_fat_image(std::span<const u8> image, std::span<const SdEditRequest> requests,
                               const std::function<bool()>& cancelled) {
    return Editor(image, cancelled).edited_image(image, requests);
}
void edit_sd_files(SdController& card, std::span<const SdEditRequest> requests,
                   const std::function<bool()>& cancelled,
                   const std::function<void(std::size_t)>& staged) {
    if (!requests.empty())
        Editor(card, cancelled).apply(card, requests, staged);
}
} // namespace emu98
