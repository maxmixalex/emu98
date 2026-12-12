// Opt-in test using an owned SD-capable SH4A full ROM in compatibility NOR mode.
#include "emu98/session.hpp"
#include "emu98/sd_catalog.hpp"
#include <algorithm>
#include <array>
#include <cctype>
#include <fstream>
#include <iostream>
#include <iterator>
using namespace emu98;
namespace {
constexpr auto name = "E98HIGH.G1L";
void check(bool ok, const char* message) {
    if (!ok)
        throw Fault(message);
}
u32 le(std::span<const u8> bytes, unsigned pos, unsigned n) {
    u32 value = 0;
    for (unsigned i = 0; i < n; ++i)
        value |= u32(bytes[pos + i]) << (8 * i);
    return value;
}
void put(std::span<u8> bytes, unsigned pos, unsigned n, u32 value) {
    for (unsigned i = 0; i < n; ++i)
        bytes[pos + i] = u8(value >> (8 * i));
}
bool test_entry(const UsbEntry& entry) {
    auto upper = entry.name;
    for (auto& c : upper)
        c = char(std::toupper(static_cast<unsigned char>(c)));
    return entry.directory.empty() && upper == name;
}
std::vector<u8> read_rom(const char* path) {
    std::ifstream in(path, std::ios::binary);
    check(bool(in), "Cannot read owned ROM");
    std::vector<u8> rom((std::istreambuf_iterator<char>(in)), {});
    check(rom.size() == gii_sh4a.flash_bytes, "Expected full SH4A ROM");
    return rom;
}
void test(const std::vector<u8>& rom, unsigned gib) {
    const u64 image_size = u64(gib) * 1024 * 1024 * 1024;
    auto image = SparseSdImage::formatted(image_size);
    std::array<u8, 512> buf{};
    image.read(0, buf);
    const auto start = le(buf, 454, 4), sectors = le(buf, 458, 4);
    image.read(u64(start) * 512, buf);
    const u32 cluster = buf[13], reserved = le(buf, 14, 2), fat_size = le(buf, 36, 4);
    check(le(buf, 44, 4) == 2 && buf[16] == 2, "FAT32 geometry");
    const u32 data = start + reserved + 2 * fat_size;
    const u32 count = (sectors - reserved - 2 * fat_size) / cluster;
    std::vector<u8> payload(8193);
    for (std::size_t i = 0; i < payload.size(); ++i)
        payload[i] = u8((i * 53 + 17) % 256);
    const u32 clusters = u32((payload.size() + cluster * 512 - 1) / (cluster * 512));
    const u32 first = count + 2 - clusters;
    const u64 lba = u64(data) + u64(first - 2) * cluster;
    check(lba + u64(clusters) * cluster <= image.size() / 512 && lba * 512 > 0xffffffffu,
          "Fixture file must start above 4 GiB");
    for (unsigned i = 0; i < clusters; ++i) {
        std::array<u8, 4> entry{};
        put(entry, 0, 4, i + 1 == clusters ? 0x0fffffffu : first + i + 1);
        for (unsigned n = 0; n < 2; ++n)
            check(
                image.write(u64(start + reserved + n * fat_size) * 512 + u64(first + i) * 4, entry),
                "FAT entry write");
    }
    for (const auto sector : {start + 1, start + 7}) {
        image.read(u64(sector) * 512, buf);
        put(buf, 488, 4, count - 1 - clusters);
        check(image.write(u64(sector) * 512, buf), "FSInfo update");
    }
    std::array<u8, 32> entry{};
    std::copy_n("E98HIGH G1L", 11, entry.begin());
    entry[11] = 0x20;
    put(entry, 20, 2, first >> 16);
    put(entry, 26, 2, first & 0xffff);
    put(entry, 28, 4, u32(payload.size()));
    check(image.write(u64(data) * 512, entry), "Directory write");
    for (std::size_t i = 0; i < payload.size(); i += 512) {
        const auto n = std::min(std::size_t(512), payload.size() - i);
        check(image.write(lba * 512 + i, std::span(payload).subspan(i, n)), "Payload write");
    }
    SdController independent(image, false);
    const auto catalog = read_sd_catalog(independent);
    check(catalog.size() == 1 && catalog[0].name == u"E98HIGH.G1L" &&
              catalog[0].first_cluster == first,
          "Fixture catalog");
    std::vector<u8> checkbuf;
    const std::array<std::u16string, 1> path{u"E98HIGH.G1L"};
    stream_sd_file(independent, path, u32(payload.size()), [&](std::span<const u8> bytes) {
        checkbuf.insert(checkbuf.end(), bytes.begin(), bytes.end());
    });
    check(checkbuf == payload, "Fixture contents");
    const auto digest = image.digest();
    Session session(Machine::open_image(rom));
    session.run(30'000'000);
    check(!std::ranges::any_of(session.storage_catalog().entries, test_entry),
          "Test filename already exists on input ROM");
    // Attach before boot, so the native driver sees the initial media state.
    session = Session(Machine::open_image(rom));
    session.configure_sparse_sd(std::move(image), false);
    session.run(30'000'000);
    auto& m = session.machine();
    const auto tap = [&](const char* key, u64 wait = 8'000'000) {
        m.key(key);
        session.run(wait);
    };
    tap("MENU");
    tap("F", 12'000'000);
    tap("F3", 1'000'000'000);
    tap("F1");
    tap("F2");
    tap("2", 30'000'000);
    tap("EXE", 30'000'000);
    session.run(20'000'000);
    check(m.cpu.illegal == 0 && m.cpu.exceptions == 0, "Native execution fault");
    check(m.sd()->media_digest() == digest && !m.sd()->modified() && m.sd()->sectors_written() == 0,
          "Read-only source changed");
    const bool read_high =
        std::ranges::any_of(m.sd()->trace(), [&](const SdController::Command& c) {
            const auto command = c.word & 63;
            return !c.app && (command == 17 || command == 18) && c.arg >= lba &&
                   c.arg < lba + (payload.size() + 511) / 512;
        });
    check(read_high, "Recent trace did not record high-LBA reads");
    check(std::ranges::equal(m.flash_image().first(0x250000), std::span(rom).first(0x250000)),
          "Firmware changed");
    Session cold(Machine::open_image(m.flash_image()));
    cold.run(30'000'000);
    const auto entries = cold.storage_catalog().entries;
    const auto it = std::ranges::find_if(entries, test_entry);
    check(it != entries.end() && cold.export_storage(it->name) == payload,
          "Cold native high-LBA readback mismatch");
    std::cout << "PASS " << gib << " GiB; high file LBA=" << lba
              << ", SD sectors read=" << m.sd()->sectors_read()
              << "; cold readback byte-identical\n"
              << std::flush;

    // Only the final usable clusters are free. Reserve the rest as bad clusters
    // in both FATs rather than relying on the guest to honor an FSInfo hint.
    // This forces the native allocator to write above the 32-bit byte limit.
    auto destination = SparseSdImage::formatted(image_size);
    constexpr u32 free_clusters = 32;
    const u32 first_free = count + 2 - free_clusters;
    for (unsigned table = 0; table < 2; ++table) {
        const u64 fat_offset = u64(start + reserved + table * fat_size) * 512;
        for (u32 entry_index = 3; entry_index < first_free;) {
            const u64 offset = fat_offset + u64(entry_index) * 4;
            const auto entries_in_page =
                u32((SparseSdImage::page_size - offset % SparseSdImage::page_size) / 4);
            const u32 n = std::min(entries_in_page, first_free - entry_index);
            std::array<u8, SparseSdImage::page_size> bytes{};
            for (u32 j = 0; j < n; ++j)
                put(bytes, j * 4, 4, 0x0ffffff7u);
            check(destination.write(offset, std::span(bytes).first(n * 4)), "Reserve low clusters");
            entry_index += n;
        }
    }
    for (const auto sector : {start + 1, start + 7}) {
        destination.read(u64(sector) * 512, buf);
        put(buf, 488, 4, free_clusters);
        put(buf, 492, 4, first_free);
        check(destination.write(u64(sector) * 512, buf), "Destination FSInfo update");
    }
    // MEMORY lists directories first, then files by case-insensitive name.
    std::vector<std::pair<bool, std::string>> root;
    for (const auto& file : entries) {
        if ((!file.name.empty() && file.directory.empty()) ||
            (file.name.empty() && file.directory.find('/') == std::string::npos)) {
            auto label = file.name.empty() ? file.directory : file.name;
            for (auto& c : label)
                c = char(std::toupper(static_cast<unsigned char>(c)));
            root.emplace_back(!file.name.empty(), std::move(label));
        }
    }
    std::ranges::sort(root);
    const auto row = std::ranges::find(root, std::pair{true, std::string(name)});
    check(row != root.end(), "Native internal file row");
    Session writer(Machine::open_image(m.flash_image()));
    writer.configure_sparse_sd(std::move(destination), true);
    writer.run(30'000'000);
    auto& wm = writer.machine();
    const auto select = [&](const char* key, u64 wait = 8'000'000) {
        wm.key(key);
        writer.run(wait);
    };
    select("MENU");
    select("F", 12'000'000);
    select("F2");
    for (auto pos = root.begin(); pos != row; ++pos)
        select("DOWN");
    select("F1");
    select("F2");
    select("2", 1'000'000'000);
    select("EXE", 30'000'000);
    // The original allocator scans occupied FAT entries sequentially and can
    // take several billion model cycles on a nearly full large volume.
    for (unsigned batch = 0; batch < 20; ++batch) {
        if (!wm.sd()->busy()) {
            const auto pending = read_sd_catalog(*wm.sd());
            if (pending.size() == 1 && pending[0].name == u"E98HIGH.G1L" &&
                pending[0].size == payload.size())
                break;
        }
        writer.run(1'000'000'000);
    }
    check(wm.cpu.illegal == 0 && wm.cpu.exceptions == 0, "Native write execution fault");
    const auto& card = *wm.sd();
    check(card.modified() && card.sectors_written() > 0, "Native destination not written");
    const auto written = read_sd_catalog(card);
    check(written.size() == 1 && written[0].name == u"E98HIGH.G1L" &&
              written[0].first_cluster >= first_free && written[0].size == payload.size(),
          "Native high-LBA destination directory");
    const u64 written_lba = u64(data) + u64(written[0].first_cluster - 2) * cluster;
    check(written_lba * 512 > 0xffffffffu, "Destination did not allocate above 4 GiB");
    std::vector<u8> readback;
    stream_sd_file(card, path, u32(payload.size()), [&](std::span<const u8> bytes) {
        readback.insert(readback.end(), bytes.begin(), bytes.end());
    });
    check(readback == payload, "High-LBA destination readback mismatch");
    // Independently verify both FAT copies, including the chain and its EOC.
    u32 allocated = written[0].first_cluster;
    for (u32 i = 0; i < clusters; ++i) {
        check(allocated >= first_free && allocated < count + 2, "High-LBA chain escaped reserve");
        std::array<u8, 4> primary{}, secondary{};
        const u64 fat_entry_offset = u64(start + reserved) * 512 + u64(allocated) * 4;
        card.read_media(fat_entry_offset, primary);
        card.read_media(fat_entry_offset + u64(fat_size) * 512, secondary);
        check(primary == secondary, "Native destination FAT copies disagree");
        allocated = le(primary, 0, 4) & 0x0fffffffu;
        check((allocated >= 0x0ffffff8u) == (i + 1 == clusters), "Native chain length");
    }
    // All pre-reserved clusters must remain untouched. The allocation can
    // change metadata and free clusters, but never reuse a bad cluster.
    for (u32 c : {3u, first_free / 2, first_free - 1}) {
        for (unsigned table = 0; table < 2; ++table) {
            std::array<u8, 4> value{};
            card.read_media(u64(start + reserved + table * fat_size) * 512 + u64(c) * 4, value);
            check((le(value, 0, 4) & 0x0fffffffu) == 0x0ffffff7u, "Reserved cluster changed");
        }
    }

    const bool wrote_high = std::ranges::any_of(card.trace(), [&](const SdController::Command& c) {
        const auto command = c.word & 63;
        return !c.app && (command == 24 || command == 25) && c.arg >= written_lba &&
               c.arg < written_lba + (payload.size() + 511) / 512;
    });
    check(wrote_high, "Recent trace did not record high-LBA writes");
    check(std::ranges::equal(wm.flash_image().first(0x250000), std::span(rom).first(0x250000)),
          "Firmware changed during high-LBA write");
    std::cout << "PASS " << gib << " GiB; destination LBA=" << written_lba
              << ", SD sectors written=" << card.sectors_written()
              << "; independent readback byte-identical\n";
}
} // namespace
int main(int argc, char** argv) {
    try {
        check(argc == 3, "Pass owned SH4A ROM and capacity in GiB");
        const auto rom = read_rom(argv[1]);
        const auto gib = std::stoul(argv[2]);
        check(gib == 8 || gib == 16 || gib == 32, "Expected 8, 16 or 32 GiB");
        test(rom, unsigned(gib));
        check(read_rom(argv[1]) == rom, "Input ROM changed");
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
