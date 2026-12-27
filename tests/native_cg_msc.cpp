// Private-input test. Only a disposable virtual machine receives SCSI writes.
// The original CG models use Bfile. CG100-family devices use a FAT12 volume
// and verify each mounted edit on an independent reset-vector boot.
#include "emu98/session.hpp"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <ranges>

using namespace emu98;
namespace {
std::vector<u8> load(const char* path) {
    std::ifstream input(path, std::ios::binary | std::ios::ate);
    const auto n = input.tellg();
    if (n <= 0 || n > 128 * 1024 * 1024)
        throw Fault("Missing or oversized test input");
    std::vector<u8> bytes(static_cast<std::size_t>(n));
    input.seekg(0);
    if (!input.read(reinterpret_cast<char*>(bytes.data()), std::streamsize(bytes.size())))
        throw Fault("Short test input");
    return bytes;
}
void check(bool ok, const char* message) {
    if (!ok)
        throw Fault(message);
}
void test_cg100(Session& session) {
    const auto initial = session.save_snapshot();
    const auto catalog = session.storage_catalog();
    check(catalog.capacity_bytes && catalog.free_bytes > 32768, "Expected writable CG100 media");
    const auto original = session.read_usb_volume();
    check(original.size() == 32915 * 512 && session.save_snapshot() == initial,
          "CG100 projected reads changed the active calculator");
    const SdEditRequest forbidden{SdEdit::import_file, {u"@MainMem", u"TEST.py"}, {}, {1}, {}};
    bool refused = false;
    try {
        (void)session.edit_usb_storage(std::span(&forbidden, 1));
    } catch (const Fault&) {
        refused = true;
    }
    check(refused && session.save_snapshot() == initial, "CG100 protected edit was not atomic");

    std::vector<u8> data(8193);
    std::copy_n("print(42)", 9, data.begin());
    const std::array<SdEditRequest, 2> changes{{
        {SdEdit::create_directory, {u"E98 scripts"}, {}, {}, {}},
        {SdEdit::import_file, {u"E98 scripts", u"Long script.py"}, {}, data, {}},
    }};
    auto mounted = edit_fat_image(original, changes);
    mounted.back() ^= 1; // Host changes outside the partition must be discarded.
    (void)session.edit_usb_volume([&](std::span<const u8> before) {
        check(std::ranges::equal(before, original), "Mounted volume changed unexpectedly");
        return mounted;
    });
    const std::string source = "E98 scripts/Long script.py";
    check(session.export_storage(source) == data, "CG100 mounted script readback");

    const std::string target = "E98COPY.py";
    const StorageCopyRequest copy{source, target, u32(data.size())};
    session.copy_storage_files(std::span(&copy, 1));
    check(session.export_storage(target) == data, "CG100 copied script readback");
    const StorageFile replacement{"e98copy.py", {1, 2, 3}};
    session.import_storage(std::span(&replacement, 1), {}, {}, std::span(&target, 1));
    check(session.export_storage(target) == replacement.data &&
              session.export_storage(source) == data,
          "CG100 approved replacement changed another file");
    const auto& m = session.machine();
    check(!m.cpu.exceptions && !m.cpu.illegal && m.unknown_mmio().empty() && !m.usb()->attached(),
          "CG100 USB guest diagnostic");
}
} // namespace
int main(int argc, char** argv) try {
    if (argc != 4)
        throw Fault("usage: emu98-native-cg-msc-tests MODEL FLASH IDLE_STATE");
    Session s(Machine::open_image(load(argv[2]), true, std::nullopt, argv[1]));
    s.load_snapshot(load(argv[3]));
    if (is_cg100_family(s.machine().profile.id)) {
        test_cg100(s);
        std::cout << "PASS " << argv[1]
                  << " native USB mount, cold readback, copy and protected replacement\n";
        return 0;
    }
    check(s.machine().profile.color_lcd && s.storage_catalog().entries.empty(),
          "Expected empty CG storage");
    StorageFile file{"E98USB.BIN", std::vector<u8>(1537)};
    u32 seed = 98;
    for (auto& byte : file.data) {
        seed = 1664525u * seed + 1013904223u;
        byte = u8(seed >> 24);
    }
    s.import_storage(std::span(&file, 1));
    auto& m = s.machine();
    auto host = m.usb_mass_storage_host();
    const auto initial = m.lcd_generation;
    m.usb_connect(true);
    for (unsigned n = 0; n < 30 && (!m.cpu.sleeping || m.lcd_generation == initial); ++n)
        m.run(10'000'000);
    check(m.cpu.sleeping && m.lcd_generation != initial, "USB menu");
    m.key("F1");
    for (unsigned n = 0; n < 60 && !m.usb()->ready(); ++n)
        m.run(5'000'000);
    host.enumerate();
    const auto disk = host.read_volume();
    const auto match = std::ranges::search(disk, file.data);
    check(
        !match.empty() && (match.begin() - disk.begin()) % 512 == 0 &&
            std::ranges::search(std::ranges::subrange(match.end(), disk.end()), file.data).empty(),
        "Missing or ambiguous payload");
    const auto lba = u32((match.begin() - disk.begin()) / 512) + 1;
    auto block = host.read_blocks(lba, 1);
    for (auto& byte : block)
        byte ^= 0xa5;
    std::ranges::copy(block, file.data.begin() + 512);
    host.write_block(lba, block);
    check(host.read_blocks(lba, 1) == block, "WRITE(10) immediate verification");
    // As on a desktop copy, mark the root file as archived. Only change
    // the directory entry that points to this precise payload.
    const auto le = [&](std::size_t at, unsigned width) {
        check(at <= disk.size() && width <= disk.size() - at, "FAT field bounds");
        u32 value = 0;
        for (unsigned i = 0; i < width; ++i)
            value |= u32(disk[at + i]) << (8 * i);
        return value;
    };
    const auto boot = std::size_t(le(454, 4)) * 512;
    check(boot < disk.size() && le(boot + 11, 2) == 512, "FAT partition");
    const auto root = boot + 512 * (le(boot + 14, 2) + le(boot + 16, 1) * le(boot + 22, 2));
    const auto end = root + le(boot + 17, 2) * 32;
    const auto spc = le(boot + 13, 1);
    check(root < end && end <= disk.size() && end % 512 == 0 && spc, "FAT root");
    bool archived = false;
    for (auto at = root; at < end; at += 32) {
        const auto cluster = le(at + 26, 2);
        if (cluster < 2 || disk[at] == 0xe5 || (disk[at + 11] & 0x18) ||
            le(at + 28, 4) != file.data.size() || end / 512 + (cluster - 2) * spc != lba - 1)
            continue;
        check(!archived, "Duplicate probe entry");
        auto entry = host.read_blocks(u32(at / 512), 1);
        entry[at % 512 + 11] |= 0x20;
        host.write_block(u32(at / 512), entry);
        check(host.read_blocks(u32(at / 512), 1) == entry, "FAT archive attribute readback");
        archived = true;
    }
    check(archived, "Missing probe directory entry");
    // Exercise cable removal separately from SCSI eject. Wait for the
    // stock completion screen and acknowledge it before the cold boot.
    m.run(60'000'000);
    m.usb_connect(false);
    m.run(2'000'000'000);
    for (unsigned i = 0; i < 50 && !m.cpu.sleeping; ++i)
        m.run(1'000'000);
    check(m.cpu.sleeping && !m.usb()->attached(), "USB disconnect");
    m.key("EXIT");
    m.run(500'000'000);
    check(!m.cpu.exceptions && !m.cpu.illegal && m.unknown_mmio().empty(), "USB guest diagnostic");
    s.restart();
    s.run(2'000'000'000);
    check(s.export_storage(file.name) == file.data,
          "Cold Bfile verification including neighboring bytes");
    check(!s.machine().cpu.exceptions && !s.machine().cpu.illegal &&
              s.machine().unknown_mmio().empty(),
          "Cold boot diagnostic");
    std::cout << "PASS " << argv[1]
              << " native USB WRITE(10), disconnect and cold Bfile readback\n";
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
