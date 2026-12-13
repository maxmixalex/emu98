#include "storage_usage.hpp"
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
} // namespace emu98::detail
