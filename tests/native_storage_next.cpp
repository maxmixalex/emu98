// Local-only owned-ROM regression. No private paths or catalog names are printed.
// Run the independent GII 2.05 case with emu98-native-storage-next-tests <ROM> --exam.
#include "emu98/session.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <string_view>

using namespace emu98;
namespace {
std::vector<u8> read_rom(const char* path) {
    std::ifstream file(path, std::ios::binary);
    if (!file)
        throw Fault("Cannot read owned ROM");
    std::vector<u8> bytes((std::istreambuf_iterator<char>(file)), {});
    if (bytes.size() != gii_sh4a.flash_bytes)
        throw Fault("Expected complete owned ROM");
    return bytes;
}
void native_exam(const std::vector<u8>& rom) {
    const auto id = identify_rom(rom);
    if (id.profile_id != gii_sh4a.id || id.os_version != "02.05.0201")
        throw Fault("Examination regression requires a GII SH4A 2.05 ROM");
    Session session(Machine::open_image(rom));
    const auto tap = [&](std::string_view key) {
        session.machine().key(key);
        session.run(11'000'000);
    };
    const auto marker = [&](std::string_view expected) {
        const auto scalars = inspect_basic_scalars(session.machine());
        if (scalars.empty() || scalars.front().value != expected)
            throw Fault("Unexpected RUN-MAT variable A, expected " + std::string(expected));
    };

    // Use the calculator's RUN-MAT, OFF and confirmation keys throughout.
    session.run(75'000'000);
    if (session.machine().examination_mode())
        throw Fault("Expected a calculator outside examination mode");
    for (const auto* key : {"1", "7", "3", "STORE", "A", "EXE", "MENU"})
        tap(key);
    marker("73");
    tap("SHIFT");
    tap("AC/ON");
    session.run(73'000'000);
    if (!session.machine().deep_standby())
        throw Fault("SHIFT + AC/ON did not enter standby");
    for (const auto* key : {"COS", "7", "AC/ON"})
        session.machine().key(key, "down");
    session.run(12'000'000);
    session.machine().key("", "release-all");
    session.run(3'000'000);
    tap("F1");
    tap("F2");
    session.run(55'000'000);
    if (!session.machine().examination_mode())
        throw Fault("Expected the OS examination confirmation");
    marker("0");
    tap("EXIT");
    session.run(100'000'000);
    for (const auto* key : {"1", "4", "2", "STORE", "A", "EXE", "MENU"})
        tap(key);
    marker("42");
    if (!session.machine().examination_mode() || !session.machine().storage_transfer_idle())
        throw Fault("Expected an idle examination menu");

    const auto cycles = session.machine().cpu.cycles;
    const auto start = std::chrono::steady_clock::now();
    session.exit_examination_mode();
    const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - start);
    const auto& restored = session.machine();
    if (restored.examination_mode() || !restored.storage_transfer_idle() ||
        !restored.lcd_display_enabled() || restored.deep_standby() || restored.serial_attached() ||
        !restored.usb() || restored.usb()->attached() || restored.cpu.cycles <= cycles ||
        !std::equal(rom.begin(), rom.begin() + 0x250000, restored.flash_image().begin()))
        throw Fault("Native examination exit did not return to an idle, detached calculator");
    marker("73");
    std::cout << "GII 2.05 native examination exit restored A=73 after A=42 in " << elapsed.count()
              << " ms (" << restored.cpu.cycles - cycles << " cycles)\n";
}
} // namespace
int main(int argc, char** argv) {
    try {
        const bool exam = argc == 3 && std::string_view(argv[2]) == "--exam";
        if (argc != 2 && !exam)
            throw Fault("Pass one owned ROM, optionally followed by --exam");
        const auto start = std::chrono::steady_clock::now();
        const auto progress = [&](const char* phase) {
            const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now() - start);
            std::cout << phase << " (" << elapsed.count() << " ms)\n" << std::flush;
        };
        const auto rom = read_rom(argv[1]);
        if (exam) {
            native_exam(rom);
            if (read_rom(argv[1]) != rom)
                throw Fault("Original ROM changed");
            return 0;
        }
        // The reference fixture's native MEMORY menu contains a known add-in.
        // Exercise deletion inside the guest, not via the host storage API.
        if (identify_rom(rom).exact_reference) {
            Session native(std::make_unique<Machine>(rom));
            native.run(40'000'000);
            const auto entries = [](const StorageCatalog& catalog) {
                std::map<std::pair<std::string, std::string>, u32> result;
                for (const auto& entry : catalog.entries)
                    result.emplace(std::pair{entry.directory, entry.name}, entry.size);
                return result;
            };
            auto expected = entries(native.edit_storage(StorageEdit::optimize, {}));
            if (expected.erase({"", "RDSTAR.g1a"}) + expected.erase({"", "RDSTAR.G1A"}) != 1)
                throw Fault("Missing reference add-in before native deletion");
            for (const auto* key :
                 {"MENU", "RIGHT", "EXE", "F2", "DOWN", "DOWN", "DOWN", "F1", "F6", "F1"}) {
                native.machine().key(key);
                native.run(12'000'000);
            }
            const auto deleted = native.storage_catalog();
            if (entries(deleted) != expected)
                throw Fault("Native MEMORY did not delete the expected add-in");
            const auto optimized = native.edit_storage(StorageEdit::optimize, {});
            if (entries(optimized) != expected || optimized.free_bytes < deleted.free_bytes ||
                native.machine().usb()->attached())
                throw Fault("Optimization after native MEMORY deletion failed");
            progress("Native MEMORY deletion followed by optimization verified");
        }
        Session session(std::make_unique<Machine>(rom));
        session.run(40'000'000);
        const auto catalog = session.storage_catalog();
        if (!catalog.obsolete_bytes || catalog.reclaimable_bytes)
            throw Fault("Expected read-only Bfile allocation accounting");
        std::size_t exported = 0;
        for (const auto& entry : catalog.entries) {
            if (entry.name.empty() || !entry.size || entry.size > native_storage_capacity ||
                (entry.name.find('%') == std::string::npos &&
                 entry.directory.find('%') == std::string::npos))
                continue;
            const auto path =
                entry.directory.empty() ? entry.name : entry.directory + "/" + entry.name;
            if (session.export_storage(path).size() != entry.size)
                throw Fault("Encoded filename readback size mismatch");
            ++exported;
        }
        std::cout << "Encoded filename exports: " << exported << '\n' << std::flush;
        progress("Encoded exports complete");
        for (const auto* name : {"E98OPT.BIN", "E98OP2.BIN"}) {
            const std::array<StorageFile, 1> files{{{name, std::vector<u8>(777, 0x55)}}};
            session.import_storage(files);
            if (session.export_storage(name) != files[0].data)
                throw Fault("Repeat import data mismatch");
        }
        progress("Two consecutive generic imports verified");
        const std::array<std::string, 2> names{"E98OPT.BIN", "E98OP2.BIN"};
        session.edit_storage(StorageEdit::delete_files, names);
        const std::array<StorageFile, 1> survivor{{{"E98KEEP.BIN", std::vector<u8>(8193, 0x7b)}}};
        session.import_storage(survivor);
        progress("Deletion and survivor import complete");
        const auto baseline = session.save_snapshot();
        bool cancel = false, cancelled = false;
        try {
            session.edit_storage(
                StorageEdit::optimize, {}, [&] { return cancel; },
                [&](StorageEditStage stage) { cancel = stage == StorageEditStage::verifying; });
        } catch (const Fault&) {
            cancelled = cancel;
        }
        if (!cancelled || session.save_snapshot() != baseline)
            throw Fault("Cancellation did not preserve the complete original state");
        progress("Cancelled optimization preserved snapshot");
        const auto pending = session.storage_catalog();
        if (!pending.obsolete_bytes || *pending.obsolete_bytes < 1568u || pending.reclaimable_bytes)
            throw Fault("Deleted allocations were not reported by the read-only parser");
        const auto before = pending.free_bytes;
        const auto measured = session.storage_catalog(true);
        if (!measured.reclaimable_bytes || session.save_snapshot() != baseline)
            throw Fault("Explicit optimizer measurement changed the live session");
        const auto optimized = session.edit_storage(StorageEdit::optimize, {});
        const auto after = optimized.free_bytes;
        if (after - before != *measured.reclaimable_bytes)
            throw Fault("Measured gain differs from native optimization");
        progress("Verified optimization complete");
        if (after < before || session.export_storage(survivor[0].name) != survivor[0].data)
            throw Fault("Optimization failed to preserve surviving data");
        std::cout
            << "Cancellation at storage verification preserved snapshot; surviving file verified\n";
        std::cout << "Native optimize verified: free before " << before << ", after " << after
                  << '\n';
        if (read_rom(argv[1]) != rom)
            throw Fault("Original ROM changed");
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
