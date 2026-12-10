#include "emu98/session.hpp"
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
                            std::streamsize(bytes.size()))), "Host write");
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
    s.load_snapshot(partial);
    check(s.machine().sd()->busy(), "Partial sector restoration");
    fifo_write(s.machine(), 0xabcd, 206);
    check(s.machine().sd()->sectors_written() == 1, "Complete guest write");
    const auto bytes = guest_read(s.machine(), size - 512);
    check(bytes[0] == 0x12 && bytes[99] == 0x34 && bytes[100] == 0xab && bytes[511] == 0xcd,
          "Direct sector read after restored write");
    rejects([&] { s.load_snapshot(before); });
    check(s.machine().sd()->file_backed() && !s.machine().sd()->busy(), "Rejected restore atomicity");
    const auto current = s.save_snapshot();
    s.restart();
    check(s.machine().sd()->file_backed(), "Direct media survives reset");
    s.load_snapshot(current);
    s.configure_sd({}, false);
    check(!s.machine().sd()->present(), "Eject leaves no card");
    check(host_read(path, size - 512) == bytes, "Guest sectors persisted after eject");
    if (vhd)
        check(host_read(path, size) == footer, "VHD footer never exposed to guest");
    const auto [root, data] = insert_host_file(path);
    s.configure_file_sd(FileSdImage::open(path, true));
    rejects([&] { s.load_snapshot(current); });
    initialize(s.machine());
    const auto entry = guest_read(s.machine(), root);
    check(std::equal(entry.begin(), entry.begin() + 11, "HELLO   TXT"), "Host directory entry visible");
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
void large_media(const std::filesystem::path& path) {
    constexpr u64 size = 8ull * 1024 * mib;
    FileSdImage::create(path, size);
    const auto mbr = host_read(path, 0);
    check(mbr[450] == 0x0c, "Large RAW FAT32 partition");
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
    initialize(s.machine());
    check(guest_read(s.machine(), size / 2 + 128 * mib)[0] == 0x5a,
          "Host data beyond prior resident limit");
    command(s.machine(), 24, u32(size / 512 - 1));
    fifo_write(s.machine(), 0xdead, 256);
    check(guest_read(s.machine(), size - 512)[511] == 0xad, "High LBA direct sector roundtrip");
    command(s.machine(), 24, u32(size / 512));
    check(!s.machine().sd()->busy(), "End-of-media write rejected");
    s.configure_sd({}, false);
    check(host_read(path, size - 512)[0] == 0xde, "High LBA persisted on disk");
    std::cout << "PASS 8 GiB RAW, 129 MiB populated, high LBA and capacity bounds\n";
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
        large_media(temp.path / "large.img");
        maximum_media(temp.path / "max.img");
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
