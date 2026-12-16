#include "classpad_volume.hpp"
#include "fat_name.hpp"
#include <algorithm>
#include <bit>
#include <chrono>

namespace emu98::classpad_bw {
namespace detail {
namespace {
u32 le16(std::span<const u8> s, unsigned pos) {
    return u32(s[pos]) | (u32(s[pos + 1]) << 8);
}
u32 le32(std::span<const u8> s, unsigned pos) {
    return le16(s, pos) | (le16(s, pos + 2) << 16);
}
void store16(std::span<u8> s, unsigned pos, u32 value) {
    s[pos] = u8(value);
    s[pos + 1] = u8(value >> 8);
}
bool signature(std::span<const u8> s) {
    return s[510] == 0x55 && s[511] == 0xaa;
}
std::string upper(std::string_view value) {
    std::string result(value);
    for (auto& c : result)
        if (c >= 'a' && c <= 'z')
            c = char(c - 'a' + 'A');
    return result;
}
std::string ascii_alias(std::u16string_view value) {
    if (std::ranges::any_of(value, [](auto c) { return c > 126; }))
        return {};
    std::string ascii;
    ascii.reserve(value.size());
    for (auto c : value)
        ascii.push_back(char(c));
    return upper(ascii);
}
std::string short_name(std::span<const u8> row) {
    const auto part = [](std::span<const u8> bytes) {
        std::string s;
        for (u8 c : bytes) {
            if (c == ' ')
                break;
            if (c < 33 || c > 126 || c == '/' || c == '\\' || c == ':' || c == '.')
                throw Fault("Unsupported USB Flash short name");
            s += char(c);
        }
        return s;
    };
    auto name = part(row.first(8));
    const auto ext = part(row.subspan(8, 3));
    if (name.empty())
        throw Fault("Missing USB Flash name");
    if (!ext.empty())
        name += "." + ext;
    return upper(name);
}
std::string encode(std::string_view name) {
    auto dot = name.find('.');
    auto stem = name.substr(0, dot);
    auto ext = dot == name.npos ? std::string_view{} : name.substr(dot + 1);
    if (stem.empty() || stem.size() > 8 || ext.size() > 3 || (dot != name.npos && ext.empty()) ||
        stem.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_") != name.npos ||
        ext.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_") != name.npos)
        throw Fault("Expected an ASCII 8.3 filename");
    std::string field(11, ' ');
    field.replace(0, stem.size(), stem);
    field.replace(8, ext.size(), ext);
    return field;
}
} // namespace
FlashVolume::Block FlashVolume::read(u32 lba) const {
    if (lba >= limit_)
        throw Fault("USB Flash sector out of range");
    auto b = read_(lba);
    if (b.size() != 512)
        throw Fault("Short USB Flash sector");
    return b;
}
void FlashVolume::write(u32 lba, const Block& data) const {
    if (lba < first_fat_ || lba >= limit_ || data.size() != 512)
        throw Fault("Invalid USB Flash write");
    write_(lba, data);
    if (read(lba) != data)
        throw Fault("USB Flash readback mismatch");
}
FlashVolume::FlashVolume(u32 sectors, Read read_block, Write write_block)
    : read_(std::move(read_block)), write_(std::move(write_block)), limit_(sectors) {
    const auto mbr = read(0);
    const auto start = le32(mbr, 454);
    if (limit_ > 65536 || !signature(mbr) || !start || start >= limit_ ||
        le32(mbr, 458) != limit_ - start)
        throw Fault("Invalid USB Flash partition");
    const auto b = read(start);
    stride_ = b[13];
    fat_size_ = le16(b, 22);
    first_fat_ = start + le16(b, 14);
    root_ = first_fat_ + 2 * fat_size_;
    data_ = root_ + le16(b, 17) / 16;
    if (!signature(b) || le16(b, 11) != 512 || !std::has_single_bit(stride_) || b[16] != 2 ||
        le16(b, 19) != limit_ - start || le16(b, 17) % 16 || fat_size_ > 32 ||
        !(start < first_fat_ && first_fat_ < root_ && root_ < data_ && data_ < limit_))
        throw Fault("Invalid USB Flash volume");
    clusters_ = (limit_ - data_) / stride_;
    // ClassPad II exports a FAT16 LBA partition through USB Flash.
    if (clusters_ >= 4085) {
        if (mbr[450] != 0x0e || (clusters_ + 2) * 2 > fat_size_ * 512)
            throw Fault("Invalid USB Flash FAT16 partition");
        end_marker_ = 0xffff;
    } else if (mbr[450] != 1 || !clusters_ || clusters_ + 1 >= 0xff0 ||
               (clusters_ + 2) * 3 > fat_size_ * 1024)
        throw Fault("Invalid USB Flash FAT12 partition");
    for (u32 i = 0; i < fat_size_; ++i) {
        const auto block = read(first_fat_ + i);
        if (block != read(first_fat_ + fat_size_ + i))
            throw Fault("USB Flash FAT copies disagree");
        fat_.insert(fat_.end(), block.begin(), block.end());
    }
    if (fat_[0] != b[21] || next(0) < end_marker_ - 15 || next(1) < end_marker_ - 7)
        throw Fault("Invalid USB Flash FAT header");
}
u32 FlashVolume::next(u32 c) const {
    if (end_marker_ == 0xffff)
        return le16(fat_, 2 * c);
    return (le16(fat_, 3 * c / 2) >> ((c & 1) * 4)) & 0xfff;
}
void FlashVolume::link(u32 c, u32 value) {
    if (end_marker_ == 0xffff) {
        store16(fat_, 2 * c, value);
        return;
    }
    const auto pos = 3 * c / 2, shift = (c & 1) * 4;
    store16(fat_, pos, (le16(fat_, pos) & ~(0xfffu << shift)) | (value << shift));
}
std::vector<u32> FlashVolume::chain(u32 c) const {
    std::vector<u32> result;
    std::set<u32> visited;
    do {
        if (c < 2 || c >= clusters_ + 2 || !visited.insert(c).second)
            throw Fault("Invalid USB Flash cluster chain");
        result.push_back(c);
        c = next(c);
    } while (c < end_marker_ - 7);
    return result;
}
FlashVolume::Directory FlashVolume::scan(u32 cluster) const {
    std::vector<u32> sectors;
    if (cluster) {
        for (const auto c : chain(cluster))
            for (u32 j = 0; j < stride_; ++j)
                sectors.push_back(data_ + (c - 2) * stride_ + j);
    } else {
        for (u32 s = root_; s < data_; ++s)
            sectors.push_back(s);
    }
    Directory result;
    bool end = false, pending = false;
    fat::LongName lfn;
    std::set<std::string> names;
    for (const auto s : sectors) {
        // Read only populated directory blocks. Slots after the end marker
        // are reusable. The writer preserves a terminator after the batch.
        const auto b = end ? Block(512) : read(s);
        for (unsigned i = 0; i < 512; i += 32) {
            auto row = std::span(b).subspan(i, 32);
            if (!row[0])
                end = true;
            if (end || row[0] == 0xe5) {
                if (pending)
                    throw Fault("Incomplete USB Flash long name");
                if (result.slots.size() < 17)
                    result.slots.emplace_back(s, i);
                if (end && result.slots.size() >= 17)
                    return result;
                continue;
            }
            if (row[11] == 15) {
                lfn.append(row);
                pending = true;
                continue;
            }
            auto display = lfn.name(row);
            lfn.clear();
            pending = false;
            if ((row[11] & 8) || row[0] == '.')
                continue;
            auto name = short_name(row);
            const auto c = le16(row, 26), size = le32(row, 28);
            const bool dir = (row[11] & 16) != 0;
            if (!names.insert(name).second || le16(row, 20) ||
                ((dir || size || c) && (c < 2 || c >= clusters_ + 2)))
                throw Fault("Invalid USB Flash directory entry");
            const auto alias = ascii_alias(display);
            if (!alias.empty() && alias != name && !names.insert(alias).second)
                throw Fault("Ambiguous USB Flash long name");
            result.rows.push_back({{std::move(name), size, dir, std::move(display)}, c});
        }
    }
    return result;
}
FlashVolume::Row FlashVolume::lookup(std::string_view path) const {
    Row current{{"", 0, true, {}}, 0};
    if (path.starts_with('/'))
        path.remove_prefix(1);
    unsigned depth = 0;
    while (!path.empty()) {
        const auto slash = path.find('/');
        auto name = upper(path.substr(0, slash));
        if (!current.entry.folder || name.empty() || ++depth > 32)
            throw Fault("Invalid USB Flash path");
        auto dir = scan(current.cluster);
        const auto it = std::ranges::find_if(dir.rows, [&](const Row& row) {
            return row.entry.name == name || ascii_alias(row.entry.display_name) == name;
        });
        if (it == dir.rows.end())
            throw Fault("USB Flash path not found");
        current = *it;
        if (slash == path.npos)
            break;
        path.remove_prefix(slash + 1);
        if (path.empty() && !current.entry.folder)
            throw Fault("Expected a USB Flash folder");
    }
    return current;
}
u32 FlashVolume::folder(std::string_view path) const {
    const auto row = lookup(path);
    if (!row.entry.folder)
        throw Fault("Expected a USB Flash folder");
    return row.cluster;
}
FlashCatalog FlashVolume::list(std::string_view path) {
    FlashCatalog result;
    for (auto& row : scan(folder(path)).rows)
        result.entries.push_back(std::move(row.entry));
    for (u32 i = 2; i < clusters_ + 2; ++i)
        if (!next(i))
            result.free_bytes += 512 * stride_;
    return result;
}
FlashVolume::Block FlashVolume::get(std::string_view path) {
    const auto row = lookup(path);
    if (row.entry.folder)
        throw Fault("Expected a USB Flash file");
    Block result;
    if (!row.entry.size)
        return result;
    for (auto c : chain(row.cluster)) {
        for (u32 j = 0; j < stride_; ++j) {
            auto data = read(data_ + (c - 2) * stride_ + j);
            auto take = std::min<std::size_t>(512, row.entry.size - result.size());
            result.insert(result.end(), data.begin(), data.begin() + take);
            if (result.size() == row.entry.size)
                return result;
        }
    }
    throw Fault("Incomplete USB Flash file");
}
void FlashVolume::validate_tree(u32 cluster, std::set<u32>& owned, unsigned depth) const {
    if (depth > 32)
        throw Fault("USB Flash directory nesting limit exceeded");
    for (const auto& row : scan(cluster).rows) {
        if (!row.cluster)
            continue;
        const auto blocks = chain(row.cluster);
        for (auto c : blocks)
            if (!owned.insert(c).second)
                throw Fault("Cross-linked USB Flash clusters");
        if (row.entry.size > blocks.size() * stride_ * 512)
            throw Fault("Incomplete USB Flash file");
        if (row.entry.folder)
            validate_tree(row.cluster, owned, depth + 1);
    }
}
FlashCatalog FlashVolume::put(std::span<const StorageFile> files, std::string_view path) {
    if (files.empty() || files.size() > 16)
        throw Fault("Expected 1..16 files");
    std::set<u32> owned;
    validate_tree(0, owned, 0);
    const auto dir = scan(folder(path));
    if (files.size() > dir.slots.size())
        throw Fault("USB Flash directory full");
    std::set<std::string> names;
    for (const auto& row : dir.rows) {
        names.insert(row.entry.name);
        names.insert(ascii_alias(row.entry.display_name));
    }
    auto original = fat_;
    const auto cluster_bytes = stride_ * 512;
    u32 cursor = 2;
    std::map<u32, Block> directory;
    std::vector<std::vector<u32>> plans;
    bool past_end = false;
    const auto slot = [&](std::size_t i) {
        auto [sector, offset] = dir.slots[i];
        if (!directory.contains(sector))
            directory.emplace(sector, read(sector));
        return std::span(directory.at(sector)).subspan(offset, 32);
    };
    using namespace std::chrono;
    const auto now = floor<seconds>(system_clock::now());
    const auto day = floor<days>(now);
    const year_month_day date(day);
    const hh_mm_ss time(now - day);
    const auto stamp = u32(std::clamp(int(date.year()), 1980, 2107) - 1980) << 9 |
                       unsigned(date.month()) << 5 | unsigned(date.day());
    const auto clock = u32(time.hours().count()) << 11 | u32(time.minutes().count()) << 5 |
                       u32(time.seconds().count() / 2);
    for (const auto& file : files) {
        auto name = upper(file.name);
        const auto encoded = encode(name);
        if (!names.insert(name).second)
            throw Fault("USB Flash file already exists");
        if (file.data.size() > clusters_ * cluster_bytes)
            throw Fault("USB Flash file too large");
        auto entry = slot(plans.size());
        past_end |= !entry[0];
        std::ranges::fill(entry, u8{});
        std::ranges::copy(encoded, entry.begin());
        entry[11] = 0x20;
        for (unsigned pos : {14, 22})
            store16(entry, pos, clock);
        for (unsigned pos : {16, 18, 24})
            store16(entry, pos, stamp);
        store16(entry, 28, u32(file.data.size()));
        store16(entry, 30, u32(file.data.size() >> 16));
        auto& plan = plans.emplace_back();
        for (std::size_t p = 0; p < file.data.size(); p += cluster_bytes) {
            while (cursor < clusters_ + 2 && next(cursor))
                ++cursor;
            if (cursor == clusters_ + 2)
                throw Fault("Insufficient USB Flash space");
            if (plan.empty())
                store16(entry, 26, cursor);
            else
                link(plan.back(), cursor);
            link(cursor, end_marker_);
            plan.push_back(cursor++);
        }
    }
    if (past_end && files.size() < dir.slots.size())
        slot(files.size())[0] = 0;
    // Preflight the entire batch. Publish directory entries only after the data
    // and both FAT copies have been acknowledged and verified by the device.
    for (std::size_t i = 0; i < files.size(); ++i) {
        const auto& data = files[i].data;
        std::size_t offset = 0;
        for (u32 c : plans[i]) {
            for (u32 j = 0; j < stride_; ++j) {
                Block block(512);
                auto n = std::min<std::size_t>(512, data.size() - offset);
                std::copy_n(data.begin() + offset, n, block.begin());
                write(data_ + (c - 2) * stride_ + j, block);
                offset += n;
            }
        }
    }
    for (u32 i = 0; i < fat_size_; ++i) {
        auto first = fat_.begin() + 512 * i;
        if (!std::equal(first, first + 512, original.begin() + 512 * i)) {
            const Block block(first, first + 512);
            write(first_fat_ + fat_size_ + i, block);
            write(first_fat_ + i, block);
        }
    }
    for (const auto& [s, block] : directory)
        write(s, block);
    for (const auto& file : files) {
        auto full = std::string(path);
        if (!full.empty() && !full.ends_with('/'))
            full += '/';
        if (get(full + file.name) != file.data)
            throw Fault("USB Flash file verification failed");
    }
    return list(path);
}
} // namespace detail
ClassPadSession ClassPadSession::fork() const {
    ClassPadSession copy;
    copy.breakpoints = breakpoints;
    copy.held_ = held_;
    copy.sectors_ = sectors_;
    copy.initial_ = initial_;
    copy.digest_ = digest_;
    copy.board_ = std::make_unique<Probe>(*board_);
    copy.events_ = events_;
    return copy;
}
template <typename F> auto ClassPadSession::transfer(const std::atomic_bool* stop, F operation) {
    if (!board_->usb_ready() || !breakpoints.empty())
        throw Fault("Select USB Flash and clear breakpoints before transferring files");
    // One checkpoint covers the device, USB controller and event log for the
    // whole transaction, including the readback and any on-demand enumeration.
    auto backup = std::make_unique<Probe>(*board_);
    auto before = events_.size();
    auto prior_sectors = sectors_;
    transferring_ = true;
    try {
        auto check = [&] {
            if (stop && stop->load())
                throw Fault("Storage operation cancelled");
        };
        check();
        if (!sectors_)
            usb_enumerate();
        detail::FlashVolume volume(
            sectors_,
            [this, &check](u32 sector) {
                check();
                return usb_read(sector);
            },
            [this, &check](u32 sector, const std::vector<u8>& block) {
                check();
                constexpr std::string_view digits = "0123456789abcdef";
                std::string hex;
                hex.reserve(1024);
                for (u8 c : block) {
                    hex.push_back(digits[c >> 4]);
                    hex.push_back(digits[c & 15]);
                }
                usb_write(sector, hex);
            });
        auto result = operation(volume);
        check();
        transferring_ = false;
        return result;
    } catch (...) {
        board_.swap(backup);
        sectors_ = prior_sectors;
        events_.resize(before);
        transferring_ = false;
        throw;
    }
}
FlashCatalog ClassPadSession::storage_list(std::string_view path, const std::atomic_bool* stop) {
    return transfer(stop, [&](auto& v) { return v.list(path); });
}
std::vector<u8> ClassPadSession::storage_export(std::string_view path,
                                                const std::atomic_bool* stop) {
    return transfer(stop, [&](auto& v) { return v.get(path); });
}
FlashCatalog ClassPadSession::storage_import(std::span<const StorageFile> files,
                                             std::string_view path, const std::atomic_bool* stop) {
    return transfer(stop, [&](auto& v) { return v.put(files, path); });
}
} // namespace emu98::classpad_bw
