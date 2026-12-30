#include "emu98/session.hpp"
#include "emu98/msc_mount.hpp"
#include "emu98/sd_catalog.hpp"
#include <algorithm>
#include <chrono>
#include <fstream>
#include <iostream>
#include <random>

using namespace emu98;
namespace {
constexpr u64 mib = 1024 * 1024;
void check(bool condition, const char* message) {
    if (!condition)
        throw Fault(message);
}
template <class F> void rejects(F function) {
    try {
        function();
    } catch (const Fault&) {
        return;
    }
    throw Fault("Expected refusal");
}
std::vector<u8> extract(const SdController& card, std::vector<std::u16string> path, u32 size) {
    std::vector<u8> result;
    stream_sd_file(card, path, size, [&](std::span<const u8> part) {
        result.insert(result.end(), part.begin(), part.end());
    });
    return result;
}
struct TempDir {
    std::filesystem::path path;
    TempDir() {
        const auto root = std::filesystem::temp_directory_path();
        std::random_device random;
        for (int i = 0; i < 10; ++i) {
            path = root / ("emu98-sd-file-" + std::to_string(random()));
            if (std::filesystem::create_directory(path))
                return;
        }
        throw Fault("Could not create test directory");
    }
    ~TempDir() {
        std::error_code ignored;
        std::filesystem::remove_all(path, ignored);
    }
};
std::vector<u8> fixture() {
    std::vector<u8> rom(gii_sh4a.flash_bytes, 0xff);
    std::copy_n("CASIOWIN", 8, rom.begin() + 0x10000);
    return rom;
}
std::array<u8, 512> host_read(const std::filesystem::path& path, u64 offset) {
    std::array<u8, 512> data{};
    std::ifstream input(path, std::ios::binary);
    input.seekg(std::streamoff(offset));
    check(bool(input.read(reinterpret_cast<char*>(data.data()), 512)), "Host sector read");
    return data;
}
void host_write(const std::filesystem::path& path, u64 offset, std::span<const u8> bytes) {
    std::fstream output(path, std::ios::binary | std::ios::in | std::ios::out);
    output.seekp(std::streamoff(offset));
    check(bool(output.write(reinterpret_cast<const char*>(bytes.data()),
                            std::streamsize(bytes.size()))),
          "Host write");
    output.flush();
    check(bool(output), "Host flush");
}
void command(Machine& m, u16 cmd, u32 arg) {
    m.write(SdController::base + 4, 2, u16(arg));
    m.write(SdController::base + 6, 2, u16(arg >> 16));
    m.write(SdController::base, 2, cmd);
}
void initialize(Machine& m) {
    command(m, 55, 0);
    command(m, 41, 0x40000000);
    command(m, 7, 0x10000);
    m.write(SdController::base + 0x26, 2, 512);
}
void fifo_write(Machine& m, u16 word, unsigned count) {
    for (unsigned i = 0; i < count; ++i)
        m.write(SdController::base + 0x30, 2, word);
}
std::array<u8, 512> guest_read(Machine& m, u64 byte_offset) {
    command(m, 17, m.sd()->high_capacity() ? u32(byte_offset / 512) : u32(byte_offset));
    std::array<u8, 512> bytes{};
    for (unsigned i = 0; i < 256; ++i) {
        const auto word = m.read(SdController::base + 0x30, 2);
        bytes[i * 2] = u8(word >> 8);
        bytes[i * 2 + 1] = u8(word);
    }
    return bytes;
}
u32 le16(std::span<const u8> bytes, unsigned offset) {
    return u32(bytes[offset]) | u32(bytes[offset + 1]) << 8;
}
u32 le32(std::span<const u8> bytes, unsigned offset) {
    return le16(bytes, offset) | le16(bytes, offset + 2) << 16;
}
// Independently insert a short FAT16 file on the PC side (no emulator mounted).
// Return the physical directory/data sectors for a guest SDHI round trip.
std::pair<u64, u64> insert_host_file(const std::filesystem::path& path) {
    const auto mbr = host_read(path, 0);
    const auto start = le32(mbr, 454);
    const auto boot = host_read(path, u64(start) * 512);
    const auto reserved = le16(boot, 14), fat_length = le16(boot, 22);
    const auto root_entries = le16(boot, 17);
    check(mbr[510] == 0x55 && boot[510] == 0x55 && fat_length && root_entries,
          "FAT16 MBR and boot sector");
    const u64 root = u64(start + reserved + 2 * fat_length) * 512;
    const u64 data = root + u64(root_entries) * 32;
    const std::array<u8, 2> eof{0xff, 0xff};
    for (unsigned i = 0; i < 2; ++i)
        host_write(path, u64(start + reserved + i * fat_length) * 512 + 4, eof);
    std::array<u8, 32> entry{};
    std::copy_n("HELLO   TXT", 11, entry.begin());
    entry[11] = 0x20;
    entry[26] = 2;
    entry[28] = 5;
    host_write(path, root, entry);
    constexpr std::array<u8, 5> hello{'H', 'e', 'l', 'l', 'o'};
    host_write(path, data, hello);
    return {root, data};
}
// FAT32 uses a cluster-based root directory and 32-bit FAT entries. The
// host-side test deliberately uses independent BPB parsing, not the formatter.
std::pair<u64, u64> insert_host_fat32_file(const std::filesystem::path& path) {
    const auto mbr = host_read(path, 0);
    const u32 start = le32(mbr, 454);
    const auto boot = host_read(path, u64(start) * 512);
    const u32 reserved = le16(boot, 14), fat_length = le32(boot, 36);
    const u32 root_cluster = le32(boot, 44), cluster_sectors = boot[13];
    check(mbr[450] == 0x0c && boot[510] == 0x55 && boot[511] == 0xaa && le16(boot, 17) == 0 &&
              le16(boot, 22) == 0 && fat_length && root_cluster == 2 && cluster_sectors &&
              boot[16] == 2,
          "FAT32 BPB");
    const u64 root = u64(start + reserved + 2 * fat_length) * 512;
    const u64 data = root + u64(cluster_sectors) * 512;
    constexpr std::array<u8, 4> eof{0xff, 0xff, 0xff, 0x0f};
    for (unsigned i = 0; i < 2; ++i) {
        const u64 fat_offset = u64(start + reserved + i * fat_length) * 512;
        const auto fat = host_read(path, fat_offset);
        check(le32(fat, 8) == 0x0fffffff && le32(fat, 12) == 0, "FAT32 free cluster");
        host_write(path, fat_offset + 12, eof);
    }
    const auto free_info = host_read(path, u64(start + 1) * 512);
    const auto free_clusters = le32(free_info, 488);
    check(free_clusters && le32(free_info, 0) == 0x41615252, "FAT32 FSInfo");
    const u32 free = free_clusters - 1;
    const std::array<u8, 8> next{u8(free), u8(free >> 8), u8(free >> 16), u8(free >> 24), 4, 0, 0,
                                 0};
    for (u32 sector : {1u, 7u})
        host_write(path, u64(start + sector) * 512 + 488, next);
    std::array<u8, 32> entry{};
    std::copy_n("HOST    TXT", 11, entry.begin());
    entry[11] = 0x20;
    entry[26] = 3;
    entry[28] = 5;
    host_write(path, root, entry);
    constexpr std::array<u8, 5> hello{'F', 'A', 'T', '3', '2'};
    host_write(path, data, hello);
    return {root, data};
}
void catalog_edges(const std::filesystem::path& path) {
    FileSdImage::create(path, 16 * mib);
    const auto mbr = host_read(path, 0);
    const auto start = le32(mbr, 454);
    const auto boot = host_read(path, u64(start) * 512);
    const auto reserved = le16(boot, 14), fat = le16(boot, 22);
    const u64 root = u64(start + reserved + 2 * fat) * 512;
    const u64 first = root + u64(le16(boot, 17)) * 32;
    const std::array<u8, 2> eof{0xff, 0xff};
    for (unsigned i = 0; i < 2; ++i)
        host_write(path, u64(start + reserved + i * fat) * 512 + 4, eof);
    std::array<u8, 64> entries{};
    std::copy_n("DATA       ", 11, entries.begin());
    entries[11] = 0x10;
    entries[26] = 2;
    host_write(path, root, entries);
    std::array<u8, 96> children{};
    std::copy_n("LONGNA~1TXT", 11, children.begin() + 32);
    children[43] = 0x20;
    u8 checksum = 0;
    for (unsigned i = 32; i < 43; ++i)
        checksum = u8((checksum >> 1) + ((checksum & 1) << 7) + children[i]);
    children[0] = 0x41;
    children[11] = 0x0f;
    children[13] = checksum;
    constexpr std::array<unsigned, 13> offsets{1, 3, 5, 7, 9, 14, 16, 18, 20, 22, 24, 28, 30};
    constexpr std::u16string_view name = u"Long name.txt";
    static_assert(name.size() == 13);
    for (unsigned i = 0; i < offsets.size(); ++i) {
        children[offsets[i]] = u8(name[i]);
        children[offsets[i] + 1] = u8(name[i] >> 8);
    }
    host_write(path, first, children);
    {
        SdController card(FileSdImage::open(path, false));
        const auto catalog = read_sd_catalog(card);
        check(catalog.size() == 1 && catalog[0].directory && catalog[0].name == u"DATA" &&
                  catalog[0].children.size() == 1 && catalog[0].children[0].name == name &&
                  !catalog[0].children[0].directory && catalog[0].children[0].size == 0,
              "Nested folder, validated long name and empty file");
        check(extract(card, {u"DATA", u"Long name.txt"}, 0).empty(), "Empty long-name export");
        rejects([&] { (void)extract(card, {u"DATA", u"Long name.txt"}, 1); });
    }
    // A directory that references itself is not allowed to hang the browser.
    std::copy_n("LOOP       ", 11, children.begin());
    children[11] = 0x10;
    children[26] = 2;
    host_write(path, first, children);
    SdController malformed(FileSdImage::open(path, false));
    rejects([&] { (void)read_sd_catalog(malformed); });
    std::cout
        << "PASS nested FAT directory, long filename, zero-length file, cyclic directory refusal\n";
}
void fragmented_export(const std::filesystem::path& path) {
    FileSdImage::create(path, 32 * mib);
    const auto mbr = host_read(path, 0);
    const auto start = le32(mbr, 454);
    const auto boot = host_read(path, u64(start) * 512);
    const u32 reserved = le16(boot, 14), fat = le16(boot, 22);
    const u32 cluster_bytes = u32(boot[13]) * 512;
    const u64 root = u64(start + reserved + 2 * fat) * 512;
    const u64 data_start = root + u64(le16(boot, 17)) * 32;
    const std::array<u8, 2> eof{0xff, 0xff}, to_seven{7, 0};
    for (unsigned i = 0; i < 2; ++i) {
        const u64 offset = u64(start + reserved + i * fat) * 512;
        host_write(path, offset + 4, to_seven);
        host_write(path, offset + 14, eof);
    }
    std::array<u8, 32> entry{};
    std::copy_n("FRAGMENTBIN", 11, entry.begin());
    entry[11] = 0x20;
    entry[26] = 2;
    const u32 size = cluster_bytes + 137;
    for (unsigned i = 0; i < 4; ++i)
        entry[28 + i] = u8(size >> (i * 8));
    host_write(path, root, entry);
    std::vector<u8> expected(size);
    for (std::size_t i = 0; i < expected.size(); ++i)
        expected[i] = u8((i * 17 + i / 13) & 0xff);
    host_write(path, data_start, std::span(expected).first(cluster_bytes));
    host_write(path, data_start + 5 * cluster_bytes, std::span(expected).subspan(cluster_bytes));
    const std::vector<std::u16string> name{u"FRAGMENT.BIN"};
    {
        SdController card(FileSdImage::open(path, false));
        const auto digest = card.media_digest();
        check(extract(card, name, size) == expected, "Fragmented file exact payload");
        unsigned chunks = 0;
        rejects([&] {
            stream_sd_file(
                card, name, size, [&](std::span<const u8>) { ++chunks; },
                [&] { return chunks != 0; });
        });
        check(chunks == 1 && card.media_digest() == digest && card.sectors_written() == 0,
              "Cancellation preserves SD bytes");
        rejects([&] { (void)extract(card, name, size - 1); });
        rejects([&] { (void)extract(card, {u"MISSING.BIN"}, size); });
    }
    // Turn the second cluster into a cycle. The file cannot be exported as valid.
    const std::array<u8, 2> to_two{2, 0};
    for (unsigned i = 0; i < 2; ++i)
        host_write(path, u64(start + reserved + i * fat) * 512 + 14, to_two);
    SdController malformed(FileSdImage::open(path, false));
    rejects([&] { (void)extract(malformed, name, size); });
    std::cout << "PASS fragmented FAT16 export, stale selection, cancellation, cyclic file chain\n";
}
void round_trip(const std::filesystem::path& path) {
    constexpr u64 size = 16 * mib;
    FileSdImage::create(path, size);
    const bool vhd = path.extension() == ".vhd";
    check(std::filesystem::file_size(path) == size + (vhd ? 512 : 0), "Container size");
    const auto footer = vhd ? host_read(path, size) : std::array<u8, 512>{};
    if (vhd)
        check(std::equal(footer.begin(), footer.begin() + 8, "conectix"), "Fixed VHD cookie");
    rejects([&] { FileSdImage::create(path, size); });
    const auto rom = fixture();
    Session s(std::make_unique<Machine>(rom));
    s.configure_file_sd(FileSdImage::open(path, true));
    rejects([&] { (void)FileSdImage::open(path, true); });
    rejects([&] { (void)FileSdImage::open(path, false); });
    rejects([&] { (void)s.fork(); });
    const auto before = s.save_snapshot();
    check(le32(before, 8) == 9 && before.size() < 10 * mib, "External SD V9 state size");
    initialize(s.machine());
    command(s.machine(), 24, u32(size - 512));
    fifo_write(s.machine(), 0x1234, 50);
    rejects([&] { s.configure_sd({}, false); });
    const auto partial = s.save_snapshot();
    s.validate_snapshot(partial);
    check(s.machine().sd()->busy(), "Preflight preserves partial SD transfers");
    s.load_snapshot(partial);
    check(s.machine().sd()->busy(), "Partial sector restoration");
    fifo_write(s.machine(), 0xabcd, 206);
    check(s.machine().sd()->sectors_written() == 1, "Complete guest write");
    const auto bytes = guest_read(s.machine(), size - 512);
    check(bytes[0] == 0x12 && bytes[99] == 0x34 && bytes[100] == 0xab && bytes[511] == 0xcd,
          "Direct sector read after restored write");
    rejects([&] { s.validate_snapshot(before); });
    rejects([&] { s.load_snapshot(before); });
    check(s.machine().sd()->file_backed() && !s.machine().sd()->busy(),
          "Rejected restore atomicity");
    const auto current = s.save_snapshot();
    s.restart();
    check(s.machine().sd()->file_backed(), "Direct media survives reset");
    s.load_snapshot(current);
    s.configure_sd({}, false);
    check(!s.machine().sd()->present(), "Eject leaves no card");
    rejects([&] { s.validate_snapshot(current); });
    check(host_read(path, size - 512) == bytes, "Guest sectors persisted after eject");
    if (vhd)
        check(host_read(path, size) == footer, "VHD footer never exposed to guest");
    const auto [root, data] = insert_host_file(path);
    // Inspect the BPB before attachment: Windows denies a second file handle.
    const auto fat16_boot = host_read(path, u64(le32(host_read(path, 0), 454)) * 512);
    const u64 cluster_bytes = u64(fat16_boot[13]) * 512;
    s.configure_file_sd(FileSdImage::open(path, true));
    rejects([&] { s.validate_snapshot(current); });
    rejects([&] { s.load_snapshot(current); });
    const auto before_catalog = s.machine().sd()->media_digest();
    const auto catalog = read_sd_catalog(*s.machine().sd());
    check(catalog.size() == 1 && catalog[0].name == u"HELLO.TXT" && catalog[0].size == 5 &&
              !catalog[0].directory && s.machine().sd()->media_digest() == before_catalog,
          "Read-only FAT16 catalog for RAW/fixed VHD");
    const auto usage = read_sd_volume_usage(*s.machine().sd());
    check(usage.capacity_bytes > 0 && usage.capacity_bytes < size &&
              usage.capacity_bytes - usage.free_bytes == cluster_bytes &&
              s.machine().sd()->media_digest() == before_catalog,
          "FAT16 allocation usage counts whole clusters without changing media");
    check(extract(*s.machine().sd(), {u"HELLO.TXT"}, 5) ==
                  std::vector<u8>({'H', 'e', 'l', 'l', 'o'}) &&
              s.machine().sd()->media_digest() == before_catalog,
          "Exact FAT16 file export without changing media");
    initialize(s.machine());
    const auto entry = guest_read(s.machine(), root);
    check(std::equal(entry.begin(), entry.begin() + 11, "HELLO   TXT"),
          "Host directory entry visible");
    const auto file = guest_read(s.machine(), data);
    check(std::equal(file.begin(), file.begin() + 5, "Hello"), "Host file data visible");
    command(s.machine(), 24, u32(data));
    fifo_write(s.machine(), 0x4142, 256);
    s.configure_sd({}, false);
    check(host_read(path, data)[0] == 'A', "Guest update visible to host");
    s.configure_file_sd(FileSdImage::open(path, false));
    initialize(s.machine());
    command(s.machine(), 24, u32(data));
    check(!s.machine().sd()->busy() && s.machine().read(SdController::base + 0x1e, 2) & 8,
          "Read-only write rejected");
    s.configure_sd({}, false);
    std::cout << "PASS " << (vhd ? "fixed VHD" : "RAW")
              << ": lock/eject, guest write, PC FAT16 edit, reinsertion, V9 identity, read-only\n";
}
void convert_media(const std::filesystem::path& dir) {
    constexpr u64 size = 16 * mib;
    const auto raw = dir / "original.img", vhd = dir / "host.vhd", restored = dir / "restored.img";
    FileSdImage::create(raw, size);
    const auto [root, data] = insert_host_file(raw);
    const std::array<u8, 4> tail{1, 2, 3, 4};
    host_write(raw, size - tail.size(), tail);
    {
        const auto inserted = FileSdImage::open(raw, false);
        rejects([&] { FileSdImage::check_export_target(raw); });
        check(inserted->size() == size, "Checking an output path leaves the attachment usable");
    }
    FileSdImage::check_export_target(raw);
    const auto identity = FileSdImage::open(raw, false)->digest();
    for (const u64 stop : {size / 2, size + size / 2, 2 * size + size / 2}) {
        bool cancelled = false;
        rejects([&] {
            FileSdImage::convert(raw, vhd, [&](u64 done, u64 total) {
                check(total == 3 * size, "Conversion progress total");
                if (done >= stop) {
                    cancelled = true;
                    throw Fault("Cancelled");
                }
            });
        });
        check(cancelled && !std::filesystem::exists(vhd),
              "Cancelled conversion cleans partial output");
    }
    u64 progress = 0;
    FileSdImage::convert(raw, vhd, [&](u64 done, u64 total) {
        check(done >= progress && total == 3 * size && done <= total, "Conversion progress");
        progress = done;
    });
    check(progress == 3 * size, "Conversion verifies output before completion");
    FileSdImage::convert(vhd, restored);
    auto a = FileSdImage::open(raw, false);
    auto b = FileSdImage::open(vhd, false);
    auto c = FileSdImage::open(restored, false);
    check(a->format() == SdImageFormat::Raw && b->format() == SdImageFormat::FixedVhd &&
              c->format() == SdImageFormat::Raw && a->size() == size && b->size() == size &&
              c->size() == size,
          "Container format and logical sizes");
    check(a->digest() == identity && b->digest() == identity && c->digest() == identity,
          "Verified RAW/VHD content identity");
    // Check the actual sector bytes, not only the internal content identity.
    std::array<u8, 512> expected{}, actual{};
    for (u64 offset : std::array<u64, 4>{0, root, data, size - 512}) {
        a->read(offset, expected);
        c->read(offset, actual);
        check(expected == actual, "Converted sectors match source");
    }
    check(std::filesystem::file_size(restored) == size, "RAW contains no VHD footer");
    rejects([&] { FileSdImage::convert(raw, dir / "locked.img"); });
    check(!std::filesystem::exists(dir / "locked.img"), "Locked conversion creates no output");
    // A V9 external-card snapshot binds the logical media, not the wrapper.
    Session session(std::make_unique<Machine>(fixture()));
    session.configure_file_sd(std::move(a));
    initialize(session.machine());
    const auto snapshot = session.save_snapshot();
    session.configure_sd({}, false);
    session.configure_file_sd(std::move(b));
    session.load_snapshot(snapshot);
    check(guest_read(session.machine(), data)[0] == 'H', "V9 snapshot across RAW/VHD conversion");
    session.configure_sd({}, false);
    std::cout << "PASS offline RAW -> fixed VHD -> RAW identity and V9 snapshot compatibility\n";
}
void reject_containers(const std::filesystem::path& dir) {
    constexpr u64 size = 16 * mib;
    const auto bad = dir / "unsupported.qcow2";
    rejects([&] { FileSdImage::create(bad, size); });
    check(!std::filesystem::exists(bad), "Unsupported creation leaves no output");
    const auto raw = dir / "conversion-input.img";
    FileSdImage::create(raw, size);
    const auto original = FileSdImage::open(raw, false)->digest();
    rejects([&] { FileSdImage::convert(raw, bad); });
    rejects([&] { FileSdImage::convert(raw, raw); });
    const auto existing = dir / "existing.img";
    FileSdImage::create(existing, size);
    const std::array<u8, 4> marker{1, 2, 3, 4};
    host_write(existing, 512, marker);
    const auto unchanged = FileSdImage::open(existing, false)->digest();
    rejects([&] { FileSdImage::convert(raw, existing); });
    check(FileSdImage::open(raw, false)->digest() == original &&
              FileSdImage::open(existing, false)->digest() == unchanged,
          "Rejected conversion preserves both files");
    // A power-of-two sized foreign container is not silently mounted as RAW.
    constexpr std::array<u8, 4> qcow{'Q', 'F', 'I', 0xfb};
    host_write(raw, 0, qcow);
    rejects([&] { (void)FileSdImage::open(raw, true); });
    check(!std::filesystem::exists(bad), "Unsupported conversion leaves no output");
    std::cout << "PASS unsupported containers, existing destination and source alias refused\n";
}
void large_media(const std::filesystem::path& path) {
    constexpr u64 size = 8ull * 1024 * mib;
    FileSdImage::create(path, size);
    const auto mbr = host_read(path, 0);
    check(mbr[450] == 0x0c, "Large RAW FAT32 partition");
    const auto [root, file_data] = insert_host_fat32_file(path);
    // Inspect the BPB before attachment: Windows denies a second file handle.
    const auto fat32_boot = host_read(path, u64(le32(host_read(path, 0), 454)) * 512);
    const u64 cluster_bytes = u64(fat32_boot[13]) * 512;
    // The old sparse RAM backend could not admit more than 128 MiB of data.
    // Fill 129 MiB through a separate host file handle before insertion.
    const std::vector<u8> data(mib, 0x5a);
    for (unsigned i = 0; i < 129; ++i)
        host_write(path, (size / 2) + u64(i) * mib, data);
    const auto rom = fixture();
    Session s(std::make_unique<Machine>(rom));
    s.configure_file_sd(FileSdImage::open(path, true));
    check(s.machine().sd()->capacity() == size && s.machine().sd()->high_capacity(),
          "Large SDHC capacity");
    const auto catalog = read_sd_catalog(*s.machine().sd());
    check(catalog.size() == 1 && catalog[0].name == u"HOST.TXT" && catalog[0].size == 5 &&
              !catalog[0].directory && !s.machine().sd()->modified(),
          "Read-only FAT32 catalog");
    const auto usage = read_sd_volume_usage(*s.machine().sd());
    check(usage.capacity_bytes > 0 && usage.capacity_bytes < size &&
              usage.capacity_bytes - usage.free_bytes == 2 * cluster_bytes &&
              !s.machine().sd()->modified(),
          "FAT32 allocation usage includes root and file clusters, not raw image size");
    check(extract(*s.machine().sd(), {u"HOST.TXT"}, 5) ==
              std::vector<u8>({'F', 'A', 'T', '3', '2'}),
          "Exact FAT32 file export");
    initialize(s.machine());
    const auto entry = guest_read(s.machine(), root);
    check(std::equal(entry.begin(), entry.begin() + 11, "HOST    TXT"),
          "Host FAT32 directory visible");
    const auto file = guest_read(s.machine(), file_data);
    check(std::equal(file.begin(), file.begin() + 5, "FAT32"), "Host FAT32 file visible");
    command(s.machine(), 24, u32(file_data / 512));
    fifo_write(s.machine(), 0x4142, 256);
    check(guest_read(s.machine(), size / 2 + 128 * mib)[0] == 0x5a,
          "Host data beyond prior resident limit");
    command(s.machine(), 24, u32(size / 512 - 1));
    fifo_write(s.machine(), 0xdead, 256);
    check(guest_read(s.machine(), size - 512)[511] == 0xad, "High LBA direct sector roundtrip");
    command(s.machine(), 24, u32(size / 512));
    check(!s.machine().sd()->busy(), "End-of-media write rejected");
    s.configure_sd({}, false);
    check(host_read(path, size - 512)[0] == 0xde, "High LBA persisted on disk");
    check(host_read(path, file_data)[0] == 'A', "Guest FAT32 data visible to host after eject");
    std::cout << "PASS 8 GiB RAW, FAT32 exchange, 129 MiB populated and high LBA\n";
}
void edit_files(SdController& card) {
    const auto original = card.media_digest();
    std::vector<u8> bytes(8193);
    for (std::size_t i = 0; i < bytes.size(); ++i)
        bytes[i] = u8(i * 17 + i / 13);
    const std::vector<SdEditRequest> create{
        {SdEdit::create_directory, {u"Study notes"}, {}, {}, {}},
        {SdEdit::import_file, {u"Study notes", u"数学 数据.bin"}, {}, bytes, {}},
        {SdEdit::import_file, {u"EMPTY.TXT"}, {}, {}, {}},
        {SdEdit::import_file, {u"UNCHANGED.BIN"}, {}, {42, 17}, {}},
    };
    rejects([&] { edit_sd_files(card, create, [] { return true; }); });
    check(card.media_digest() == original, "Cancelled SD edit unchanged");
    unsigned checks = 0;
    rejects([&] { edit_sd_files(card, create, [&] { return ++checks >= 10; }); });
    check(checks == 10 && card.media_digest() == original,
          "Mid-stage SD cancellation preserves original media");
    std::vector<std::size_t> stages;
    rejects([&] {
        edit_sd_files(
            card, create, [&] { return stages.size() == create.size(); },
            [&](std::size_t n) { stages.push_back(n); });
    });
    check(stages == std::vector<std::size_t>({1, 2, 3, 4}) && card.media_digest() == original,
          "Cancelling after all staging preserves SD media");
    stages.clear();
    edit_sd_files(card, create, {}, [&](std::size_t n) { stages.push_back(n); });
    check(stages == std::vector<std::size_t>({1, 2, 3, 4}), "SD edit progress is monotonic");
    check(extract(card, {u"Study notes", u"数学 数据.bin"}, u32(bytes.size())) == bytes,
          "SD long-name nested import");
    check(extract(card, {u"EMPTY.TXT"}, 0).empty(), "SD empty import");
    const auto populated = card.media_digest();
    const std::vector<SdEditRequest> failed{
        {SdEdit::remove, {u"EMPTY.TXT"}, {}, {}, 0},
        {SdEdit::import_file, {u"unchanged.bin"}, {}, {1}, {}},
    };
    rejects([&] { edit_sd_files(card, failed); });
    check(card.media_digest() == populated, "Failed batch has no partial delete");
    const std::array<SdEditRequest, 1> nonempty{{{SdEdit::remove, {u"Study notes"}, {}, {}, {}}}};
    rejects([&] { edit_sd_files(card, nonempty); });
    check(card.media_digest() == populated, "Nonempty directory protected");
    const std::vector<SdEditRequest> rename{
        {SdEdit::rename,
         {u"Study notes", u"数学 数据.bin"},
         u"Renamed long filename.bin",
         {},
         u32(bytes.size())},
        {SdEdit::rename, {u"Study notes"}, u"Renamed folder", {}, {}},
        {SdEdit::remove, {u"EMPTY.TXT"}, {}, {}, 0},
    };
    edit_sd_files(card, rename);
    check(extract(card, {u"Renamed folder", u"Renamed long filename.bin"}, u32(bytes.size())) ==
              bytes,
          "Rename preserved file and directory payload");
    const std::vector<SdEditRequest> remove{
        {SdEdit::remove,
         {u"Renamed folder", u"Renamed long filename.bin"},
         {},
         {},
         u32(bytes.size())},
        {SdEdit::remove, {u"Renamed folder"}, {}, {}, {}},
    };
    edit_sd_files(card, remove);
    const auto catalog = read_sd_catalog(card);
    check(catalog.size() == 1 && catalog.front().name == u"UNCHANGED.BIN" &&
              extract(card, {u"UNCHANGED.BIN"}, 2) == std::vector<u8>({42, 17}),
          "Delete preserves unrelated file");
    check(card.modified(), "Host editing marks card dirty");
    std::cout
        << "PASS FAT import/rename/delete/mkdir, Unicode LFN, atomic batch and cancellation\n";
}
void file_edits(const std::filesystem::path& path, u64 size) {
    FileSdImage::create(path, size);
    {
        SdController card(FileSdImage::open(path, true));
        edit_files(card);
    }
    SdController card(FileSdImage::open(path, false));
    check(extract(card, {u"UNCHANGED.BIN"}, 2) == std::vector<u8>({42, 17}),
          "SD cold reopen persistence");
    const std::array<SdEditRequest, 1> request{{{SdEdit::remove, {u"UNCHANGED.BIN"}, {}, {}, 2}}};
    rejects([&] { edit_sd_files(card, request); });
    check(extract(card, {u"UNCHANGED.BIN"}, 2) == std::vector<u8>({42, 17}),
          "Read-only SD edit refused");
}
void session_sd_edit() {
    auto rom = fixture();
    // BRA -2; NOP: an ordinary running guest that does not modify RAM.
    std::copy_n(std::array<u8, 4>{0xaf, 0xfe, 0, 9}.begin(), 4, rom.begin());
    Session session(std::make_unique<Machine>(rom));
    session.configure_sd(make_sd_image(), true);
    auto& m = session.machine();
    session.run(100);
    m.write(0x88001000, 4, 0x12345678);
    const auto cycles = m.cpu.cycles;
    const auto flash = sha256(session.machine().flash_image());
    const auto before = session.save_snapshot();
    const std::array<SdEditRequest, 1> request{
        {{SdEdit::import_file, {u"HELLO.TXT"}, {}, {1, 2, 3}, {}}}};
    rejects([&] { session.edit_sd(request, [] { return true; }); });
    check(session.save_snapshot() == before, "Cancelled session SD edit preserves full snapshot");
    session.edit_sd(request);
    check(&session.machine() == &m && m.cpu.cycles >= cycles &&
              m.read(0x88001000, 4) == 0x12345678 && sha256(m.flash_image()) == flash &&
              extract(*m.sd(), {u"HELLO.TXT"}, 3) == std::vector<u8>({1, 2, 3}),
          "SD editing preserves running machine, RAM and internal flash");
    const std::array<StorageCopyRequest, 1> copied{
        {{std::vector<std::u16string>{u"HELLO.TXT"}, std::vector<std::u16string>{u"COPY.TXT"}, 3}}};
    const auto before_copy = session.save_snapshot();
    rejects([&] { session.copy_storage_files(copied, [] { return true; }); });
    check(session.save_snapshot() == before_copy, "Cancelled copy preserves state");
    session.copy_storage_files(copied);
    check(extract(*m.sd(), {u"HELLO.TXT"}, 3) == std::vector<u8>({1, 2, 3}) &&
              extract(*m.sd(), {u"COPY.TXT"}, 3) == std::vector<u8>({1, 2, 3}) &&
              m.read(0x88001000, 4) == 0x12345678,
          "SD copy retains source and running machine");
    const auto after_copy = session.save_snapshot();
    rejects([&] { session.copy_storage_files(copied); });
    check(session.save_snapshot() == after_copy, "Duplicate copy leaves media unchanged");
    using Path = std::vector<std::u16string>;
    const std::array<SdEditRequest, 2> prepare{{
        {SdEdit::create_directory, {u"SOURCE"}, {}, {}, {}},
        {SdEdit::import_file, {u"SOURCE", u"INNER.TXT"}, {}, {8, 9}, {}},
    }};
    session.edit_sd(prepare);
    std::array<StorageCopyRequest, 3> tree{{
        {Path{u"SOURCE"}, Path{u"TARGET"}, 0, true},
        {Path{u"SOURCE", u"INNER.TXT"}, Path{u"TARGET", u"INNER.TXT"}, 2},
        {Path{u"COPY.TXT"}, Path{u"HELLO.TXT"}, 3, false, 4},
    }};
    const auto before_tree = session.save_snapshot();
    rejects([&] { session.copy_storage_files(tree); });
    check(session.save_snapshot() == before_tree, "Stale replacement rolls back the whole tree");
    tree.back().replace_size = 3;
    session.copy_storage_files(tree);
    check(extract(*m.sd(), {u"SOURCE", u"INNER.TXT"}, 2) == std::vector<u8>({8, 9}) &&
              extract(*m.sd(), {u"TARGET", u"INNER.TXT"}, 2) == std::vector<u8>({8, 9}),
          "A folder and all its children are copied together");
    const std::array<StorageCopyRequest, 1> overwrite{{
        {Path{u"HELLO.TXT"}, Path{u"TARGET", u"INNER.TXT"}, 3, false, 2},
    }};
    session.copy_storage_files(overwrite);
    check(extract(*m.sd(), {u"TARGET", u"INNER.TXT"}, 3) == std::vector<u8>({1, 2, 3}) &&
              extract(*m.sd(), {u"SOURCE", u"INNER.TXT"}, 2) == std::vector<u8>({8, 9}),
          "Only the approved file is replaced when merging into a folder");
    check((m.read(SdController::base + 0x1c, 2) & 0x38u) == 0x38u,
          "Both card-detect events are latched and card is present");
    m.write(SdController::base + 0x1c, 2, 0);
    session.configure_sd({}, false);
    check((m.read(SdController::base + 0x1c, 2) & 0x38u) == 8u,
          "Eject latches removal and clears card detect");
    m.write(SdController::base + 0x1c, 2, 0);
    session.configure_sd(make_sd_image(), true);
    check((m.read(SdController::base + 0x1c, 2) & 0x38u) == 0x30u &&
              m.read(0x88001000, 4) == 0x12345678,
          "Insertion latches detection without resetting RAM");
}
#ifndef _WIN32
// POSIX advisory locks cannot prevent an unrelated program from truncating a
// mounted image. A detected I/O failure must not strand the controller busy.
void external_media_fault(const std::filesystem::path& path, bool writing) {
    constexpr u64 size = 16 * mib;
    FileSdImage::create(path, size);
    const auto rom = fixture();
    Session session(std::make_unique<Machine>(rom));
    session.configure_file_sd(FileSdImage::open(path, true));
    auto& m = session.machine();
    initialize(m);
    m.write(SdController::base + 0xa, 2, 2);
    const auto offset = size - 1024;
    command(m, writing ? 25 : 18, u32(offset));
    if (writing) {
        fifo_write(m, 0x1234, 256);
        fifo_write(m, 0x5678, 255);
    } else {
        for (unsigned i = 0; i < 256; ++i)
            check(m.read(SdController::base + 0x30, 2) == 0, "First sector read");
    }
    check(m.sd()->busy(), "Second sector in progress");
    std::filesystem::resize_file(path, size - 512);
    rejects([&] {
        if (writing)
            fifo_write(m, 0x5678, 1);
        else
            (void)m.read(SdController::base + 0x30, 2);
    });
    check(!m.sd()->busy() && (m.read(SdController::base + 0x1e, 2) & 0x308u) == 8 &&
              !(m.read(SdController::base + 0x1c, 2) & 4),
          "Media I/O fault terminates transfer without success");
    check(m.sd()->sectors_written() == (writing ? 1u : 0u) &&
              m.sd()->sectors_read() == (writing ? 0u : 1u),
          "Failed sector is not counted as completed");
    session.configure_sd({}, false);
    check(!session.machine().sd()->present(), "Faulted image can be ejected");
    check(std::filesystem::file_size(path) == size - 512 &&
              host_read(path, offset)[0] == (writing ? 0x12 : 0),
          "Eject preserves the host file and the previously completed sector");
    auto replacement = path;
    replacement += ".replacement.img";
    FileSdImage::create(replacement, size);
    session.configure_file_sd(FileSdImage::open(replacement, true));
    initialize(session.machine());
    check(guest_read(session.machine(), offset)[0] == 0, "Replacement media is usable");
    std::cout << "PASS external media " << (writing ? "write" : "read")
              << " fault, completed-sector accounting and eject/reinsert\n";
}
#endif
void sd_mount(const std::filesystem::path& dir) {
    auto rom = fixture();
    std::copy_n(std::array<u8, 4>{0xaf, 0xfe, 0, 9}.begin(), 4, rom.begin());
    Session session(std::make_unique<Machine>(rom));
    const auto source = dir / "card.img", staged = dir / "mounted.vhd";
    FileSdImage::create(source, 16 * mib);
    session.configure_file_sd(FileSdImage::open(source, true));
    auto* card = session.machine().sd();
    const auto digest = card->media_digest();
    const auto generation = session.media_generation();
    stage_sd_mount(*card, staged);
    check(!session.apply_sd_mount(staged, generation, digest), "Unchanged mount");
    constexpr std::array<u8, 11> label{'S', 'D', '-', '9', '8', '6', '0', 'G', '(', '2', ')'};
    const auto mount_labels = sd_mount_label_changes(*card, label);
    FileSdImage::open(staged, true)->apply_sector_changes(mount_labels);
    check(!session.apply_sd_mount(staged, generation, digest, mount_labels) &&
              card->media_digest() == digest && generation == session.media_generation(),
          "A staging volume label alone does not modify the card");
    {
        SdController host(FileSdImage::open(staged, true));
        const std::array<SdEditRequest, 1> request{
            {{SdEdit::import_file, {u"NEW.TXT"}, {}, {1, 2, 3}, {}}}};
        edit_sd_files(host, request);
    }
    rejects([&] { session.apply_sd_mount(staged, generation + 1, digest); });
    rejects([&] { session.apply_sd_mount(staged, generation, "wrong"); });
    check(card->media_digest() == digest, "Staged writes leave the card untouched");
    check(session.apply_sd_mount(staged, generation, digest, mount_labels),
          "Apply staged SD mount");
    for (const auto& [lba, bytes] : mount_labels) {
        (void)bytes;
        SdSector sector{};
        card->read_media(lba * 512, sector);
        check(std::ranges::search(sector, label).empty(), "Temporary volume name leaked to SD");
    }
    session.configure_sd({}, false);
    session.configure_file_sd(FileSdImage::open(source, false));
    check(extract(*session.machine().sd(), {u"NEW.TXT"}, 3) == std::vector<u8>({1, 2, 3}),
          "SD mount persisted to original RAW card");
    rejects([&] {
        session.apply_sd_mount(staged, session.media_generation(),
                               session.machine().sd()->media_digest());
    });
}
void maximum_media(const std::filesystem::path& path) {
    constexpr u64 size = 32ull * 1024 * mib;
    FileSdImage::create(path, size);
    check(std::filesystem::file_size(path) == size, "Maximum RAW size");
    const auto rom = fixture();
    Session s(std::make_unique<Machine>(rom));
    s.configure_file_sd(FileSdImage::open(path, true));
    initialize(s.machine());
    command(s.machine(), 24, u32(size / 512 - 1));
    fifo_write(s.machine(), 0xface, 256);
    check(guest_read(s.machine(), size - 512)[511] == 0xce, "Maximum LBA read");
    s.configure_sd({}, false);
    check(host_read(path, size - 512)[0] == 0xfa, "Maximum LBA persisted");
    std::cout << "PASS 32 GiB RAW maximum LBA direct file access\n";
}
} // namespace
int main() {
    try {
        TempDir temp;
        round_trip(temp.path / "round trip.img");
        round_trip(temp.path / "round trip.vhd");
        catalog_edges(temp.path / "catalog.img");
        fragmented_export(temp.path / "fragmented.img");
        auto image = make_sd_image();
        SdController memory(image, true);
        edit_files(memory);
        SdController sparse(SparseSdImage::formatted(256 * mib), true);
        edit_files(sparse);
        file_edits(temp.path / "edit.img", 32 * mib);
        file_edits(temp.path / "edit.vhd", 32 * mib);
        file_edits(temp.path / "edit32.img", 4ull * 1024 * mib);
        session_sd_edit();
        sd_mount(temp.path);
        convert_media(temp.path);
        reject_containers(temp.path);
        large_media(temp.path / "large.img");
        maximum_media(temp.path / "max.img");
#ifndef _WIN32
        external_media_fault(temp.path / "fault-read.img", false);
        external_media_fault(temp.path / "fault-write.img", true);
#endif
        // Invalid/truncated virtual-disk containers must never be attached as raw media.
        const auto malformed = temp.path / "invalid.vhd";
        FileSdImage::create(malformed, 16 * mib);
        const std::array<u8, 1> bad{0};
        host_write(malformed, 16 * mib, bad);
        rejects([&] { (void)FileSdImage::open(malformed, true); });
        std::cout << "PASS malformed fixed VHD refusal\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAIL " << error.what() << '\n';
        return 1;
    }
}
