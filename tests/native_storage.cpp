// Opt-in integration test. All media are disposable copies of a user-supplied
// exact ROM; no image, user listing, or private bytes are emitted or committed.
#include "emu98/session.hpp"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <memory>
using namespace emu98;
void check(bool b, const char* s) {
    if (!b)
        throw Fault(s);
}
template <class F> void fail(F f) {
    try {
        f();
    } catch (const Fault&) {
        return;
    }
    throw Fault("expected failure");
}
std::vector<u8> copy(std::span<const u8> s) {
    return {s.begin(), s.end()};
}
std::vector<u8> probe(std::size_t size = 0x320) {
    std::vector<u8> b(size);
    const std::array<u8, 14> magic{'U', 'S',  'B', 'P',  'o', 'w',  'e',
                                   'r', 0xf3, 0,   0x10, 0,   0x10, 0};
    std::copy(magic.begin(), magic.end(), b.begin());
    auto put = [&](unsigned at, unsigned width, u32 v) {
        for (unsigned i = 0; i < width; ++i)
            b[at + i] = u8(v >> (8 * (width - i - 1)));
    };
    b[0xe] = u8(b.size() + 0x41);
    b[0xf] = 1;
    put(0x10, 4, u32(b.size()));
    b[0x14] = u8(b.size() + 0xb8);
    for (unsigned i = 0; i < 0x20; ++i)
        b[i] = u8(~b[i]);
    for (unsigned i = 0x200; i < b.size(); i += 2)
        put(i, 2, 9);
    put(0x200, 2, 0xe02a);
    put(0x202, 2, 0x000b);
    put(0x204, 2, 9);
    put(0x16, 2, u16(~72));
    auto str = [&](unsigned at, std::string_view s) {
        std::copy(s.begin(), s.end(), b.begin() + at);
    };
    str(0x20, "@EMU98");
    str(0x30, "01.00.0000");
    str(0x3c, "2026.1207.0000");
    str(0x1d4, "EMU98");
    put(0x1f0, 4, u32(b.size()));
    for (unsigned y = 0; y < 17; ++y)
        for (unsigned x = 0; x < 30; ++x)
            if (y == 0 || y == 16 || x == 0 || x == 29 || x == y + 4)
                b[0x4c + y * 4 + x / 8] |= u8(128 >> (x % 8));
    return b;
}
void clean(Machine& m) {
    check(m.cpu.illegal == 0 && !m.nor_status()->busy && m.nor_status()->rejected == 0,
          "guest quiescence");
}
void boot_usb(Machine& m) {
    m.enable_usb();
    m.run(25'000'000);
    m.usb_connect(true);
    m.run(20'000'000);
    check(sha256(m.lcd) == "0a6bd20149612fc029f2f221018770e006c56e4fb4d588dd2a1acdb6c998c690",
          "native connection menu");
    m.key("F1");
    m.run(12'000'000);
    m.usb_host().enumerate();
    check(m.usb()->active(), "native P7 session");
}
void end_usb(Machine& m) {
    m.usb_host().end();
    m.usb_connect(false);
    m.run(20'000'000);
    clean(m);
}
void launch(Machine& m) {
    m.run(25'000'000);
    for (auto k : {"DOWN", "DOWN", "DOWN", "DOWN", "RIGHT", "RIGHT"}) {
        m.key(k);
        m.run(12'000'000);
    }
    m.set_breakpoint(0x00300200);
    m.key("EXE");
    m.run(12'000'000);
    check(m.at_breakpoint(), "G1A original menu loader entry");
    auto pr = m.cpu.pr, sp = m.cpu.r[15];
    m.clear_breakpoint();
    m.run(1);
    check(m.cpu.r[0] == 42 && m.cpu.pc == 0x00300202, "SH guest instruction executed");
    m.set_breakpoint(pr);
    m.run(10);
    check(m.at_breakpoint() && m.cpu.r[15] == sp, "native RTS return");
    m.clear_breakpoint();
    m.run(20'000'000);
    clean(m);
}
void legacy_import(const std::vector<u8>& rom) {
    const auto identity = identify_rom(rom);
    check(identity.known_firmware() && !identity.reference_os &&
              identity.os_version == "02.02.0201",
          "Known 2.02 firmware is distinct from the 2.05 fingerprint");
    Session session(std::make_unique<Machine>(rom));
    session.run(25'000'000);
    const auto original = session.save_snapshot();
    const std::vector<u8> data(777, 0x52), resource(8193, 0xa7);
    const auto g1a = probe();
    const std::vector<StorageFile> files{
        {"E98LEG.G1L", data}, {"E98LEG.G1A", g1a}, {"E98LEG.G1N", resource}};
    const auto old_catalog = session.storage_catalog();
    const auto cycles = session.machine().cpu.cycles;
    session.import_storage(files);
    check(session.machine().cpu.cycles > cycles && session.flash_modified() &&
              session.machine().usb() && !session.machine().usb()->attached(),
          "Successful native import continues running session without reset");
    check(session.baseline_digest() == identity.sha256 &&
              std::equal(rom.begin(), rom.begin() + 0x250000,
                         session.machine().flash_image().begin()),
          "Import preserves original baseline and Boot/OS");
    session.run(25'000'000);
    const std::array<std::string, 3> paths{"E98LEG.G1L", "E98LEG.G1A", "E98LEG.G1N"};
    const auto persisted = session.export_storage_batch(paths);
    check(persisted.size() == files.size(), "Imported files survive cold boot");
    for (std::size_t i = 0; i < files.size(); ++i)
        check(persisted[i].name == files[i].name && persisted[i].data == files[i].data,
              "Legacy import preserves file bytes");
    const auto catalog = session.storage_catalog();
    check(catalog.entries.size() == old_catalog.entries.size() + files.size(),
          "Legacy import preserves existing catalog entries");
    const auto checkpoint = session.save_snapshot();
    const std::vector<StorageFile> duplicate{{"E98NEW.G1L", resource}, {"e98leg.g1l", resource}};
    fail([&] { session.import_storage(duplicate); });
    const std::vector<StorageFile> malformed{{"E98BAD.G1A", {1, 2, 3}}};
    fail([&] { session.import_storage(malformed); });
    check(session.save_snapshot() == checkpoint, "Failed legacy batch preserves complete state");
    const std::vector<StorageFile> next{{"E98NEW.G1L", resource}};
    session.import_storage(next);
    const std::array<std::string, 2> after{"E98NEW.G1L", "E98LEG.G1L"};
    const auto existing = session.export_storage_batch(after);
    check(existing.size() == 2 && existing[0].data == resource && existing[1].data == data,
          "Second import preserves prior file contents");
    session.load_snapshot(original);
    check(session.save_snapshot() == original, "Pre-import snapshot restores original session");
    auto modified = rom;
    modified[0] ^= 1;
    fail([&] { Machine::stage_files(modified, files); });
    std::cout << "PASS 2.02 native multi-file import, cold persistence, no-overwrite, "
                 "snapshot rollback and Boot/OS protection\n";
}
int main(int argc, char** argv) {
    try {
        if (argc != 2)
            throw Fault("provide a supported owned 2.02 or 2.05 ROM");
        std::ifstream f(argv[1], std::ios::binary | std::ios::ate);
        if (!f || f.tellg() != gii_sh4a.flash_bytes)
            throw Fault("expected 4 MiB image");
        std::vector<u8> rom(gii_sh4a.flash_bytes);
        f.seekg(0);
        if (!f.read(reinterpret_cast<char*>(rom.data()), rom.size()))
            throw Fault("read failure");
        const auto identity = identify_rom(rom);
        if (identity.os_version == "02.02.0201") {
            legacy_import(rom);
            return 0;
        }
        auto digest = sha256(rom);
        check(digest == "d1b3380c6b6df5952646df3e96861dd76f361e8eea36a16d5c2a0c5465cdd9ac",
              "wrong owned regression image");
        check(identity.exact_reference && identity.reference_bootcode && identity.reference_os &&
                  identity.os_version == "02.05.0201",
              "Reference bootcode and OS fingerprints");
        auto modified = rom;
        modified[0] ^= 1;
        auto changed_identity = identify_rom(modified);
        check(!changed_identity.exact_reference && !changed_identity.reference_bootcode &&
                  changed_identity.reference_os && changed_identity.os_version == "02.05.0201",
              "Bootcode modification is independent of OS fingerprint");
        modified = rom;
        modified[0x10008] ^= 1;
        changed_identity = identify_rom(modified);
        check(!changed_identity.exact_reference && changed_identity.reference_bootcode &&
                  !changed_identity.reference_os && changed_identity.os_version.empty(),
              "OS modification is independent of bootcode fingerprint");
        std::vector<u8> data(777);
        for (unsigned i = 0; i < data.size(); ++i)
            data[i] = u8(i * 53 + 17);
        const auto g1a = probe();
        std::vector<StorageFile> files{{"EMUTEST.G1L", data}, {"EMU98.G1A", g1a}};
        auto staged = Machine::stage_files(rom, files);
        check(std::equal(rom.begin(), rom.begin() + 0x250000, staged.begin()),
              "Protocol 7 boot/OS unchanged");
        const auto staged_identity = identify_rom(staged);
        check(!staged_identity.exact_reference && staged_identity.reference_bootcode &&
                  staged_identity.reference_os && staged_identity.os_version == "02.05.0201" &&
                  staged_identity.sha256 != identity.sha256 &&
                  staged_identity.boot_sha256 == identity.boot_sha256 &&
                  staged_identity.os_sha256 == identity.os_sha256,
              "Native storage changes preserve known firmware identity");
        auto before = staged;
        fail([&] { Machine::stage_files(staged, files); });
        check(staged == before, "duplicate Protocol 7 staging leaves source intact");
        Machine imported(staged, false, NorProfile{});
        launch(imported);
        std::cout
            << "PASS Protocol 7 multi-file create/write/readback, no-overwrite, native Add-in "
               "entry/return\n";
        Session browser(std::make_unique<Machine>(staged), rom);
        browser.run(25'000'000);
        const auto browser_before = browser.save_snapshot();
        const auto listing = browser.storage_catalog();
        check(listing.free_bytes > 0 &&
                  std::ranges::any_of(listing.entries,
                                      [](const UsbEntry& entry) {
                                          return entry.directory.empty() &&
                                                 entry.name == "EMUTEST.G1L" && entry.size == 777;
                                      }),
              "Read-only session catalog");
        check(browser.export_storage("EMUTEST.G1L") == data &&
                  browser.export_storage("EMU98.G1A") == g1a,
              "Read-only session export bytes");
        const std::array<std::string, 2> paths{"EMUTEST.G1L", "EMU98.G1A"};
        const auto batch = browser.export_storage_batch(paths);
        check(batch.size() == 2 && batch[0].name == paths[0] && batch[0].data == data &&
                  batch[1].name == paths[1] && batch[1].data == g1a,
              "Native batch export preserves order and bytes");
        const std::array<std::string, 2> duplicate{paths[0], paths[0]};
        const std::array<std::string, 2> invalid{paths[0], "../INVALID.G1A"};
        fail([&] { browser.export_storage_batch({}); });
        fail([&] { browser.export_storage_batch(duplicate); });
        fail([&] { browser.export_storage_batch(invalid); });
        const std::vector<std::string> oversized(Session::export_file_limit + 1, paths[0]);
        fail([&] { browser.export_storage_batch(oversized); });
        fail([&] { browser.export_storage("../INVALID.G1A"); });
        check(browser.save_snapshot() == browser_before,
              "Storage browser must preserve entire live session");
        const std::vector<StorageFile> conflict{{"E98NEW.G1L", data}, {"emutest.g1l", data}};
        fail([&] { browser.import_storage(conflict); });
        check(browser.save_snapshot() == browser_before,
              "Conflicting Protocol 7 import preserves the entire live session");
        const std::array<StorageFile, 1> fresh_file{{{"E98NEW.G1L", data}}};
        const auto before_import_cycles = browser.machine().cpu.cycles;
        browser.import_storage(fresh_file);
        check(browser.machine().cpu.cycles > before_import_cycles &&
                  browser.export_storage("E98NEW.G1L") == data &&
                  browser.export_storage("EMUTEST.G1L") == data,
              "2.05 live Protocol 7 import preserves old bytes and persists new bytes");
        browser.load_snapshot(browser_before);
        check(browser.save_snapshot() == browser_before,
              "Snapshot rewind after 2.05 Protocol 7 import restores the complete session");
        std::cout << "PASS isolated native storage browse/export and full state identity\n";
        // Preserve the conservative default; explicit research opt-in restores the
        // legacy large-Add-in staging path. This fixture contains synthetic code only.
        std::vector<StorageFile> large{{"LARGE.G1A", probe(160 * 1024)}};
        fail([&] { Machine::stage_files(rom, large); });
        fail([&] { Machine::stage_files(rom, large, NorProfile{}, 768 * 1024 + 1); });
        auto large_image = Machine::stage_files(rom, large, NorProfile{}, 768 * 1024);
        check(std::equal(rom.begin(), rom.begin() + 0x250000, large_image.begin()),
              "large staging changed Boot/OS");
        std::cout << "PASS explicit large Add-in staging with native readback and default limit "
                     "preserved\n";
        Machine usb(rom, false, NorProfile{});
        boot_usb(usb);
        auto original = copy(usb.flash_image());
        auto host = usb.usb_host();
        auto entries = host.list();
        auto free = host.free_bytes();
        check(!entries.empty() && free > 0 && copy(usb.flash_image()) == original,
              "list/capacity read-only");
        host.mkdir("EMUTEST");
        host.put("EMUTEST/DEMO.BIN", data);
        check(host.get("EMUTEST/DEMO.BIN") == data, "directory transfer");
        host.put("EMU98.G1A", g1a);
        check(host.get("EMU98.G1A") == g1a, "G1A USB readback");
        entries = host.list();
        check(std::any_of(entries.begin(), entries.end(),
                          [](auto e) {
                              return e.directory == "EMUTEST" && e.name == "DEMO.BIN" &&
                                     e.size == 777;
                          }),
              "native listing new entry");
        check(host.free_bytes() < free, "capacity decreased");
        // P7 host is synchronous: save between completed commands, then resume
        // the already-enumerated guest session without a fresh handshake.
        const auto usb_state = SnapshotCodec::save(usb, rom);
        auto branch = SnapshotCodec::load(usb_state, rom);
        check(branch->usb()->active() && branch->usb()->attached() &&
                  SnapshotCodec::save(*branch, rom) == usb_state,
              "Active native Protocol 7 snapshot");
        check(branch->usb_host().get("EMUTEST/DEMO.BIN") == data &&
                  host.get("EMUTEST/DEMO.BIN") == data &&
                  SnapshotCodec::save(*branch, rom) == SnapshotCodec::save(usb, rom),
              "Native P7 resume without re-enumeration");
        end_usb(*branch);
        check(usb.usb()->active() && branch->usb()->attached() == false,
              "Independent native P7 continuation");
        std::cout << "PASS active native Protocol 7 snapshot and independent continuation\n";
        end_usb(usb);
        check(std::equal(rom.begin(), rom.begin() + 0x250000, usb.flash_image().begin()),
              "USB Boot/OS unchanged");
        auto fresh = usb.cold_restart();
        boot_usb(*fresh);
        check(fresh->usb_host().get("EMUTEST/DEMO.BIN") == data &&
                  fresh->usb_host().get("EMU98.G1A") == g1a,
              "USB cold reconnect readback");
        auto checkpoint = copy(fresh->flash_image());
        fail([&] { fresh->usb_host().put("EMU98.G1A", data); });
        check(copy(fresh->flash_image()) == checkpoint && !fresh->usb()->active(),
              "duplicate USB put preserved Flash, session invalidated");
        fresh->usb_connect(false);
        fresh->run(20'000'000);
        clean(*fresh);
        auto boot = fresh->cold_restart();
        launch(*boot);
        std::cout << "PASS USB descriptor/P7, list/free, mkdir, put/get, cold persistence, "
                     "duplicate protection and native USB-distributed G1A execution\n";
        Machine recovery(rom, false, NorProfile{});
        recovery.enable_usb();
        recovery.enable_gpio_keys();
        recovery.audit_boot_fetches();
        auto r0 = copy(recovery.flash_image());
        for (auto k : {"OPTN", "EXP", "AC/ON"})
            recovery.key(k, "down");
        recovery.run(830000);
        recovery.key("", "release-all");
        recovery.run(2'000'000);
        check(sha256(recovery.lcd) ==
                  "2563ddcc590010b5b556f67847474f05d23b3151a35ede78dc9bc2b6c8ebc2c2",
              "native recovery LCD");
        recovery.usb_connect(true);
        recovery.run(6'000'000);
        recovery.usb_host().enumerate();
        check(recovery.status_json().find("\"boot_first_outside\":null") != std::string::npos &&
                  recovery.cpu.illegal == 0 && copy(recovery.flash_image()) == r0,
              "boot-only recovery provenance, unchanged flash");
        std::cout << "PASS Bootcode-only recovery LCD and USB/P7 handshake\n";
        check(sha256(rom) == digest, "source image preserved");
        std::cout << "native storage and recovery integration passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
