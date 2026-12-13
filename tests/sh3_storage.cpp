#include "emu98/session.hpp"
#include "g1a_probe.hpp"

#include <algorithm>
#include <array>
#include <fstream>
#include <iostream>

using namespace emu98;
namespace {
void require(bool condition, const char* message) {
    if (!condition)
        throw Fault(message);
}
template <class F> void rejected_unchanged(Session& session, F action) {
    const auto before = session.save_snapshot();
    bool rejected = false;
    try {
        action();
    } catch (const Fault&) {
        rejected = true;
    }
    require(rejected, "Invalid storage transaction accepted");
    require(session.save_snapshot() == before, "Failed transaction modified live session");
}
void verify_apps(Session& initial) {
    auto session = initial.fork();
    const auto tap = [&](const char* key) {
        session.machine().key(key);
        session.run(12'000'000);
    };
    for (auto key : {"MENU", "DOWN", "EXE", "XTT", "EXE", "F6"})
        tap(key);
    require(sha256(session.machine().visible_lcd()) ==
                "447758edcaadda5edb51ca2796c09e03565a7bffa8919fb9c8dd6d6a8536c936",
            "Native GRAPH Y=X LCD mismatch");
    for (auto key : {"MENU", "RIGHT", "RIGHT", "EXE", "F6"})
        tap(key);
    require(sha256(session.machine().visible_lcd()) ==
                "ba098780daf308dea1f4c74ddcf21657df10a46f9b776e588a16b854f256629c",
            "Native TABLE Y=X LCD mismatch");
    const auto& m = session.machine();
    require(m.cpu.exceptions == 0 && m.cpu.illegal == 0 && m.unknown_mmio().empty(),
            "Native GRAPH/TABLE encountered unsupported execution");
}
void verify_addin(Session& session) {
    const auto app = test::probe();
    session.import_storage(std::array<StorageFile, 1>{{{"EMU98.G1A", app}}});
    session.restart();
    session.run(25'000'000);
    require(session.export_storage("EMU98.G1A") == app, "Native G1A readback mismatch");
    for (auto key : {"MENU", "DOWN", "DOWN", "DOWN", "DOWN", "RIGHT", "RIGHT"}) {
        session.machine().key(key);
        session.run(12'000'000);
    }
    auto& m = session.machine();
    m.set_breakpoint(0x00300200);
    m.key("EXE");
    session.run(12'000'000);
    require(m.at_breakpoint(), "Native G1A original loader entry");
    const auto pr = m.cpu.pr, sp = m.cpu.r[15];
    const auto exceptions = m.cpu.exceptions;
    m.set_breakpoint(0x00300202);
    session.run(2'000'000);
    require(m.at_breakpoint() && m.cpu.r[0] == 42 && m.cpu.pc == 0x00300202,
            "Native translated G1A instruction failed");
    require(m.cpu.exceptions == exceptions + 1 && m.cpu.last_exception == 0x40u,
            "Expected original OS demand TLB fill");
    const auto snapshot = session.save_snapshot();
    auto fork = session.fork();
    auto& copy = fork.machine();
    copy.set_breakpoint(pr);
    fork.run(10);
    require(copy.at_breakpoint() && copy.cpu.r[15] == sp, "Native G1A fork RTS failed");
    require(session.save_snapshot() == snapshot, "G1A snapshot fork affected original");
    m.set_breakpoint(pr);
    session.run(10);
    require(m.at_breakpoint() && m.cpu.r[15] == sp, "Native G1A RTS failed");
    m.clear_breakpoint();
    session.run(12'000'000);
    require(m.cpu.illegal == 0 && m.unknown_mmio().empty() && m.sh3_storage_idle(),
            "Native G1A return did not restore storage idle context");
    session.edit_storage(StorageEdit::delete_files, std::array<std::string, 1>{"EMU98.G1A"});
    require(session.storage_catalog().entries.empty(), "Native G1A deletion failed");
}
void verify(const char* filename) {
    std::ifstream file(filename, std::ios::binary | std::ios::ate);
    require(bool(file), "Cannot open archive");
    const auto size = file.tellg();
    require(size == 0x250000 || size == 0x270000, "Expected local SH3 archive prefix");
    std::vector<u8> image(0x400000, 0xff);
    file.seekg(0);
    require(bool(file.read(reinterpret_cast<char*>(image.data()), size)), "Cannot read archive");
    u32 sum = 0, expected_sum = 0;
    for (std::size_t i = 0x10000; i < 0x24fff8; ++i)
        sum += image[i];
    for (std::size_t i = 0x24fff8; i < 0x24fffc; ++i)
        expected_sum = (expected_sum << 8) | image[i];
    require(sum == expected_sum, "Original OS checksum mismatch");
    const auto identity = identify_rom(image);
    require(qualified_sh3_firmware(identity) != nullptr, "Unknown stock SH3 firmware");
    Session session(Machine::open_image(image, true));
    require(session.machine().profile.id == identity.profile_id, "SH3 automatic profile mismatch");
    session.run(25'000'000);
    for (auto key : {"F6", "EXE", "MENU"}) {
        session.machine().key(key);
        session.run(15'000'000);
    }
    require(session.machine().sh3_storage_idle(), "Expected native idle context");
    verify_apps(session);
    const auto empty = session.storage_catalog();
    require(empty.entries.empty() && empty.free_bytes > 0, "Native empty catalog mismatch");
    std::vector<u8> data(513);
    for (std::size_t i = 0; i < data.size(); ++i)
        data[i] = u8((i * 37 + 0xf0) & 255);
    const std::array<StorageFile, 1> files{{{"NATIVE.TXT", data}}};
    session.import_storage(files);
    require(session.export_storage("NATIVE.TXT") == data, "Native import/readback mismatch");
    rejected_unchanged(session, [&] { session.import_storage(files); });
    session.edit_storage(StorageEdit::create_directory, std::array<std::string, 1>{"TEST"});
    session.import_storage(files, "TEST");
    rejected_unchanged(session, [&] {
        session.edit_storage(StorageEdit::delete_empty_directory,
                             std::array<std::string, 1>{"TEST"});
    });
    session.edit_storage(StorageEdit::rename_file,
                         std::array<std::string, 2>{"TEST/NATIVE.TXT", "TEST/REN.TXT"});
    session.edit_storage(StorageEdit::rename_directory,
                         std::array<std::string, 2>{"TEST", "RENAMED"});
    // Real deleted storage creates a fragmented allocation. Optimize through
    // the original Memory Manager and verify every retained file after cold boot.
    const std::array<StorageFile, 1> discarded{{{"DELETE.TXT", std::vector<u8>(8192, 0x35)}}};
    session.import_storage(discarded);
    session.edit_storage(StorageEdit::delete_files, std::array<std::string, 1>{"DELETE.TXT"});
    const auto fragmented = session.storage_catalog().free_bytes;
    const auto original_flash = sha256(session.machine().flash_image());
    const auto measured = session.storage_catalog(true);
    require(measured.free_bytes == fragmented && measured.reclaimable_bytes &&
                sha256(session.machine().flash_image()) == original_flash,
            "Reclaimable space measured on disposable copy");
    unsigned cancellation_checks = 0;
    rejected_unchanged(session, [&] {
        session.edit_storage(StorageEdit::optimize, {}, [&] { return ++cancellation_checks >= 4; });
    });
    require(cancellation_checks >= 4, "Native storage cancellation not polled");
    const auto optimized = session.edit_storage(StorageEdit::optimize, {});
    require(optimized.free_bytes >= fragmented && optimized.reclaimable_bytes == u32{0} &&
                optimized.free_bytes - fragmented == *measured.reclaimable_bytes,
            "Native optimization agrees with disposable measurement");
    require(session.export_storage("NATIVE.TXT") == data &&
                session.export_storage("RENAMED/REN.TXT") == data,
            "Native optimization changed surviving files");
    std::cout << "Native optimization free bytes: " << fragmented << " -> " << optimized.free_bytes
              << '\n';
    auto saved = session.save_snapshot();
    auto fork = session.fork();
    fork.restart();
    fork.run(25'000'000);
    require(fork.export_storage("RENAMED/REN.TXT") == data, "Cold restart lost renamed file");
    require(fork.export_storage("NATIVE.TXT") == data, "Cold restart lost root file");
    require(session.save_snapshot() == saved, "Cold fork changed original session");
    session.edit_storage(StorageEdit::delete_files,
                         std::array<std::string, 2>{"NATIVE.TXT", "RENAMED/REN.TXT"});
    session.edit_storage(StorageEdit::delete_empty_directory,
                         std::array<std::string, 1>{"RENAMED"});
    require(session.storage_catalog().entries.empty(), "Deletion did not persist");
    session.load_snapshot(saved);
    require(session.export_storage("RENAMED/REN.TXT") == data, "Snapshot lost stored file");
    const auto& machine = session.machine();
    require(std::equal(image.begin(), image.begin() + 0x270000, machine.flash_image().begin()),
            "Boot/OS or supplementary firmware bytes changed");
    require(machine.cpu.exceptions == 0 && machine.cpu.illegal == 0 &&
                machine.unknown_mmio().empty(),
            "Native transaction encountered unsupported execution");
    session.edit_storage(StorageEdit::delete_files,
                         std::array<std::string, 2>{"NATIVE.TXT", "RENAMED/REN.TXT"});
    session.edit_storage(StorageEdit::delete_empty_directory,
                         std::array<std::string, 1>{"RENAMED"});
    verify_addin(session);
    std::cout
        << identity.profile_id << ' ' << identity.os_version
        << " storage CRUD/rollback/cold boot/snapshot, G1A, GRAPH and TABLE passed, initial free="
        << empty.free_bytes << '\n';
}
} // namespace
int main(int argc, char** argv) {
    try {
        require(argc == 2, "Pass one local SH3 archive prefix");
        verify(argv[1]);
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
