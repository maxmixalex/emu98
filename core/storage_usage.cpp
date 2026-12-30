#include "storage_usage.hpp"
#include "emu98/storage_path.hpp"
#include <algorithm>
#include <array>
#include <set>

namespace emu98::detail {
std::optional<u32> obsolete_storage_bytes(std::span<const u8> flash,
                                          const StorageCatalog& catalog) {
    constexpr u32 base = 0x270000, sector = 65536, sectors = 25, record = 32;
    constexpr u32 capacity = (sectors - 1) * sector;
    if (flash.size() != base + sectors * sector || catalog.free_bytes > capacity)
        return std::nullopt;
    const auto table = flash.subspan(base, sector);
    const auto trailer = table.last(record);

    const auto word = [](std::span<const u8> bytes, std::size_t pos) {
        return u32(bytes[pos]) * 256u + bytes[pos + 1];
    };
    const auto dword = [&](std::span<const u8> bytes, std::size_t pos) {
        return (word(bytes, pos) << 16) | word(bytes, pos + 2);
    };
    if (dword(trailer, 0) != 0x01000001u ||
        !std::ranges::all_of(trailer.subspan(4), [](u8 b) { return b == 0xff; }))
        return std::nullopt;
    const auto records = table.first(sector - record);
    std::set<u32> blocks;
    for (u32 i = 0; i < sectors; ++i) {
        const auto header = table.subspan(i * record, record);
        if (word(header, 0) != 0x4200 || word(header, 2) != i + 1 ||
            dword(header, 4) != base + i * sector)
            return std::nullopt;
        const u32 block = dword(header, 8);
        if (!i) {
            if (block != 0x00ff0001)
                return std::nullopt;
        } else if (block != 0xffffffffu &&
                   (!block || block > sectors || !blocks.insert(block).second)) {
            return std::nullopt;
        }
    }
    struct Extent {
        u32 block, start, end;
    };
    std::vector<Extent> extents;
    std::vector<u32> sizes, native_sizes;
    std::set<u32> active_ids;
    u32 active_dirs = 0, native_dirs = 0, occupied = 0, obsolete = 0;
    for (const auto& entry : catalog.entries) {
        if (entry.name.empty())
            ++native_dirs;
        else
            native_sizes.push_back(entry.size);
    }
    bool file = false, dead = false, ended = false;
    u32 id = 0, extent_id = 0, count = 0, ordinal = 0, logical = 0;
    const auto finish = [&] {
        if (!file)
            return true;
        if (ordinal != count)
            return false;
        if (!dead)
            sizes.push_back(logical);
        return true;
    };
    for (u32 pos = sectors * record; pos + record <= records.size(); pos += record) {
        const auto item = table.subspan(pos, record);
        const auto type = word(item, 0);
        if (type == 0xffff) {
            if (!std::ranges::all_of(records.subspan(pos), [](u8 b) { return b == 0xff; }))
                return std::nullopt;
            ended = true;
            break;
        }
        if (type == 0x5130 || type == 0x0130) {
            const auto parent = word(item, 6), n = word(item, 10), index = word(item, 12);
            const auto block = word(item, 14), start = word(item, 16);
            const auto length = word(item, 18) + 1;
            const auto allocated = (length + 15) & ~15u;
            if (!file || (!dead && type != 0x5130) || word(item, 4) != 0x0120 || !parent ||
                (!dead && parent != id) || !n || n > sectors || index != ordinal + 1 || index > n ||
                (ordinal && (count != n || extent_id != parent)) || !blocks.contains(block) ||
                start % 16 || start + allocated > sector || occupied + allocated > capacity)
                return std::nullopt;
            count = n;
            extent_id = parent;
            ordinal = index;
            logical += length;
            occupied += allocated;
            if (dead)
                obsolete += allocated;
            extents.push_back({block, start, start + allocated});
            continue;
        }
        if (!finish())
            return std::nullopt;
        file = type == 0x5120 || type == 0x0120;
        dead = type == 0x0120;
        id = word(item, 2);
        count = ordinal = extent_id = logical = 0;
        if (type == 0x5110) {
            ++active_dirs;
        } else if (!file && type != 0x0110) {
            return std::nullopt;
        }
        if ((type == 0x5120 || type == 0x5110) &&
            (!id || !active_ids.insert(id | (type << 16)).second))
            return std::nullopt;
        if ((type == 0x0120 || type == 0x0110) && id)
            return std::nullopt;
    }
    if (!ended || !finish() || active_dirs != native_dirs ||
        occupied > capacity - catalog.free_bytes)
        return std::nullopt;
    std::ranges::sort(sizes);
    std::ranges::sort(native_sizes);
    if (sizes != native_sizes)
        return std::nullopt;
    std::ranges::sort(extents, [](const Extent& a, const Extent& b) {
        return a.block != b.block ? a.block < b.block : a.start < b.start;
    });
    for (std::size_t i = 1; i < extents.size(); ++i)
        if (extents[i - 1].block == extents[i].block && extents[i - 1].end > extents[i].start)
            return std::nullopt;
    return obsolete;
}

std::optional<StorageContents> storage_contents(std::span<const u8> flash,
                                                const StorageCatalog& catalog) {
    if (!obsolete_storage_bytes(flash, catalog))
        return std::nullopt;
    constexpr u32 base = 0x270000, sector = 65536, sectors = 25, record = 32;
    const auto table = flash.subspan(base, sector);
    const auto word = [](std::span<const u8> item, std::size_t offset) {
        return u32(item[offset]) * 256u + item[offset + 1];
    };
    // In the admitted format, sector headers map allocation block IDs to
    // physical flash offsets. Names are big-endian 16-bit byte values, padded
    // with 0xffff. Compare against the original protocol's escaped raw names.
    std::map<u32, u32> offsets;
    for (u32 i = 1; i < sectors; ++i) {
        const auto header = table.subspan(i * record, record);
        if (word(header, 8) == 0 && word(header, 10) != 0xffff)
            offsets.emplace(word(header, 10), base + i * sector);
    }
    const auto raw_name = [&](std::span<const u8> item, u32 limit) -> std::optional<std::string> {
        std::string name;
        bool ended = false;
        for (u32 pos = 8; pos < record; pos += 2) {
            const auto ch = word(item, pos);
            if (ch == 0xffff) {
                ended = true;
                continue;
            }
            if (ended || ch < 32 || ch > 255 || name.size() == limit)
                return std::nullopt;
            name.push_back(char(u8(ch)));
        }
        if (name.empty())
            return std::nullopt;
        return name;
    };
    using Path = std::pair<std::string, std::string>;
    struct CatalogFile {
        std::string escaped_path;
        u32 size;
    };
    std::map<Path, CatalogFile> expected;
    std::set<std::string> expected_dirs;
    for (const auto& entry : catalog.entries) {
        std::string dir;
        if (!entry.directory.empty()) {
            const auto decoded = decode_storage_component(entry.directory, 8);
            if (!decoded)
                return std::nullopt;
            dir = *decoded;
        }
        if (entry.name.empty()) {
            if (dir.empty() || !expected_dirs.insert(dir).second)
                return std::nullopt;
            continue;
        }
        const auto name = decode_storage_component(entry.name, 12);
        if (!name || !entry.size || entry.size > native_storage_capacity ||
            !expected
                 .emplace(Path{dir, *name},
                          CatalogFile{entry.directory.empty() ? entry.name
                                                              : entry.directory + "/" + entry.name,
                                      entry.size})
                 .second)
            return std::nullopt;
    }
    std::map<u32, std::string> dirs;
    for (u32 pos = sectors * record; pos < sector - record; pos += record) {
        const auto item = table.subspan(pos, record);
        if (word(item, 0) == 0xffff)
            break;
        if (word(item, 0) != 0x5110)
            continue;
        const auto name = raw_name(item, 8);
        if (!name || word(item, 4) != 0xffff || word(item, 6) != 0xffff ||
            expected_dirs.erase(*name) != 1 || !dirs.emplace(word(item, 2), *name).second)
            return std::nullopt;
    }
    if (!expected_dirs.empty())
        return std::nullopt;
    StorageContents result;
    const CatalogFile* current = nullptr;
    std::vector<u8> contents;
    const auto finish = [&] {
        if (!current)
            return true;
        if (contents.size() != current->size ||
            !result.emplace(current->escaped_path, std::move(contents)).second)
            return false;
        current = nullptr;
        contents.clear();
        return true;
    };
    for (u32 pos = sectors * record; pos < sector - record; pos += record) {
        const auto item = table.subspan(pos, record);
        const auto type = word(item, 0);
        if (type == 0x5130 || type == 0x0130) {
            if (!current)
                continue;
            const auto block = offsets.find(word(item, 14));
            const u32 start = word(item, 16), length = word(item, 18) + 1;
            if (type != 0x5130 || block == offsets.end() || start + length > sector ||
                contents.size() + length > current->size)
                return std::nullopt;
            const auto bytes = flash.subspan(block->second + start, length);
            contents.insert(contents.end(), bytes.begin(), bytes.end());
            continue;
        }
        if (!finish())
            return std::nullopt;
        if (type == 0xffff)
            break;
        if (type != 0x5120)
            continue;
        const auto name = raw_name(item, 12);
        if (!name)
            return std::nullopt;
        std::string dir;
        if (word(item, 4) == 0x0110) {
            const auto found = dirs.find(word(item, 6));
            if (found == dirs.end())
                return std::nullopt;
            dir = found->second;
        } else if (word(item, 4) != 0xffff || word(item, 6) != 0xffff) {
            return std::nullopt;
        }
        const auto found = expected.find({dir, *name});
        if (found == expected.end())
            return std::nullopt;
        current = &found->second;
        contents.reserve(current->size);
    }
    if (!finish() || result.size() != expected.size())
        return std::nullopt;
    return result;
}
// Logical allocation advances in 16-byte units. Gaps left in closed
// sectors (e.g. Add-in alignment) are not reusable. One sector remains
// reserved for relocation. Do not guess a cursor on sparse or reordered maps.
std::optional<StorageView> inspect_bfile(std::span<const u8> flash) {
    constexpr u32 base = 0x270000, sector = 65536, sectors = 25, record = 32;
    if (flash.size() != base + sectors * sector)
        return std::nullopt;
    const auto table = flash.subspan(base, sector);
    const auto word = [](std::span<const u8> r, u32 offset) {
        return u32(r[offset]) * 256 + r[offset + 1];
    };
    std::set<u32> blocks;
    for (u32 i = 1; i < sectors; ++i) {
        const auto header = table.subspan(i * record, record);
        if (!word(header, 8))
            blocks.insert(word(header, 10));
    }
    if (blocks.size() > sectors - 2 ||
        (!blocks.empty() && (*blocks.begin() != 1 || *blocks.rbegin() != blocks.size())))
        return std::nullopt;
    const auto name_of = [&](std::span<const u8> item) {
        constexpr std::string_view hex = "0123456789ABCDEF";
        std::string name;
        for (u32 pos = 8; pos < record; pos += 2) {
            const auto c = word(item, pos);
            if (c == 0xffff)
                break;
            if (c > 255)
                return std::string{};
            if (c >= 32 && c < 127 && c != '%')
                name += char(c);
            else {
                name += '%';
                name += hex[c >> 4];
                name += hex[c & 15];
            }
        }
        return name;
    };
    StorageCatalog catalog;
    std::map<u32, std::string> dirs;
    u32 cursor = 0, last_block = 0;
    for (u32 pos = sectors * record; pos < sector - record; pos += record) {
        const auto item = table.subspan(pos, record);
        const auto type = word(item, 0);
        if (type == 0xffff)
            break;
        if (type == 0x5110)
            dirs.emplace(word(item, 2), name_of(item));
        else if (type == 0x5130 || type == 0x0130) {
            const auto block = word(item, 14);
            if (!blocks.contains(block))
                return std::nullopt;
            const auto offset = (block - 1) * sector + word(item, 16);
            if (offset < cursor || block > last_block + 1)
                return std::nullopt;
            cursor = offset + ((word(item, 18) + 16) & ~15u);
            last_block = block;
        }
    }
    if (cursor > (sectors - 2) * sector || blocks.size() > last_block + 1)
        return std::nullopt;
    catalog.free_bytes = (sectors - 2) * sector - cursor;
    std::map<std::string, std::vector<UsbEntry>> groups;
    for (const auto& [id, name] : dirs)
        groups[name].push_back({name, {}, 0});
    UsbEntry* current = nullptr;
    for (u32 pos = sectors * record; pos < sector - record; pos += record) {
        const auto item = table.subspan(pos, record);
        const auto type = word(item, 0);
        if (type == 0xffff)
            break;
        if (type == 0x5130 || type == 0x0130) {
            if (current)
                current->size += word(item, 18) + 1;
            continue;
        }
        current = nullptr;
        if (type != 0x5120)
            continue;
        std::string dir;
        if (word(item, 4) == 0x0110) {
            const auto found = dirs.find(word(item, 6));
            if (found == dirs.end())
                return std::nullopt;
            dir = found->second;
        }
        auto& group = groups[dir];
        group.push_back({dir, name_of(item), 0});
        current = &group.back();
    }
    const auto append = [&](const auto& group) {
        catalog.entries.insert(catalog.entries.end(), group.begin(), group.end());
    };
    for (const auto& [dir, group] : groups)
        if (!dir.empty())
            append(group);
    auto& root = groups[""];
    std::ranges::sort(root, {}, &UsbEntry::name);
    append(root);
    // Validate the entire table (including dead records), parent links,
    // physical coverage and every decoded path before exposing a single file.
    catalog.obsolete_bytes = obsolete_storage_bytes(flash, catalog);
    if (!catalog.obsolete_bytes)
        return std::nullopt;
    auto contents = storage_contents(flash, catalog);
    if (!contents)
        return std::nullopt;
    return StorageView{std::move(catalog), std::move(*contents)};
}
} // namespace emu98::detail
