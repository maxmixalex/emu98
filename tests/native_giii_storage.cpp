// Optional regression with an external, uninitialized 3.50 or 3.71 firmware prefix.
// All writes go through the native USB device on a private virtual flash.
#include "main_archive.hpp"
#include "emu98/session.hpp"
#include "../core/usb_msc.hpp"
#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <tuple>

using namespace emu98;
namespace {
void check(bool condition, const char* message) {
    if (!condition)
        throw Fault(message);
}
std::vector<u8> read_rom(const char* path) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    check(file && file.tellg() == giii_firmware_bytes, "Expected a GIII firmware prefix");
    std::vector<u8> bytes(giii_firmware_bytes);
    file.seekg(0);
    check(bool(file.read(reinterpret_cast<char*>(bytes.data()), std::streamsize(bytes.size()))),
          "Cannot read firmware");
    return bytes;
}
template <class F> void refused(Session& session, F action) {
    const auto state = session.save_snapshot();
    try {
        action();
    } catch (const Fault&) {
        check(session.save_snapshot() == state, "Refused edit changed the live calculator");
        return;
    }
    throw Fault("Unexpectedly accepted storage edit");
}
void checkpoint(const Session& session, const char* filename) {
    check(!std::filesystem::exists(filename), "Use a fresh test directory");
    const auto bytes = session.save_snapshot();
    std::ofstream stream(filename, std::ios::binary);
    stream.write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
    stream.close();
    check(bool(stream), "Cannot save GIII checkpoint");
}
void restore(Session& session, const char* filename) {
    std::ifstream stream(filename, std::ios::binary | std::ios::ate);
    check(stream && stream.tellg() > 0 && stream.tellg() <= 16 * 1024 * 1024,
          "Invalid GIII test checkpoint");
    std::vector<u8> bytes(static_cast<std::size_t>(stream.tellg()));
    stream.seekg(0);
    check(bool(stream.read(reinterpret_cast<char*>(bytes.data()), std::streamsize(bytes.size()))),
          "Cannot read GIII checkpoint");
    session.load_snapshot(bytes);
    check(session.save_snapshot() == bytes, "Non-canonical GIII checkpoint");
}
void exercise(const char* path, std::string_view stage_name) {
    const auto rom = read_rom(path);
    Session session(Machine::open_giii_research(rom));
    const auto acknowledge = [&] {
        session.machine().key("EXIT");
        session.run(120'000'000);
    };
    const auto edit = [&](StorageEdit operation, std::initializer_list<std::string> names) {
        const auto result = session.edit_storage(operation, names);
        acknowledge();
        return result;
    };
    const auto compare_directory = [](Session& source) {
        const auto state = source.save_snapshot();
        auto direct = source.storage_catalog();
        auto usb = detail::msc_storage_catalog(source.read_giii_usb_volume());
        const auto identity = [](const UsbEntry& entry) {
            return std::tie(entry.directory, entry.name, entry.size);
        };
        std::ranges::sort(direct.entries, {}, identity);
        std::ranges::sort(usb.entries, {}, identity);
        check(direct.capacity_bytes == usb.capacity_bytes && direct.free_bytes == usb.free_bytes &&
                  std::ranges::equal(direct.entries, usb.entries, {}, identity, identity),
              "Live directory differs from native MSC");
        check(source.save_snapshot() == state, "Reading the directory changed the calculator");
        return direct;
    };
    using enum StorageEdit;
    const std::array<StorageFile, 2> files{{
        {"First file.py", {'a', '=', '1', 13, 10}},
        {"Second.txt", std::vector<u8>(4097, 0x52)},
    }};
    if (stage_name == "programs") {
        session.run(200'000'000);
        acknowledge();
        compare_directory(session);
        main_archive_tests::transfer(session.fork());
        // A normal calculation adds a RUN-MAT history object. Its host name
        // is SYSTEM.g2m, even though RAM labels the object RUN2D1.
        {
            auto history = session.fork();
            for (const auto* key : {"MENU", "1", "2", "+", "3", "EXE", "MENU"}) {
                history.machine().key(key);
                history.run(15'000'000);
            }
            const auto view = compare_directory(history);
            check(std::ranges::any_of(view.entries,
                                      [](const auto& entry) {
                                          return entry.directory == "@MainMem" &&
                                                 entry.name == "SYSTEM.g2m" && entry.size > 76;
                                      }),
                  "Missing RUN-MAT history");
        }
        // Cancel MANUAL TEST with the native EXIT keys and start the very
        // first mount while the firmware is still returning to its menu.
        auto diagnostic = session.fork();
        auto& guest = diagnostic.machine();
        guest.enable_gpio_keys();
        const auto run = [&](u64 ms) { diagnostic.run(ms * (guest.profile.model_ips / 1000)); };
        const auto tap = [&](const char* key, u64 ms) {
            guest.key(key);
            run(ms);
        };
        tap("SHIFT", 600);
        tap("AC/ON", 2450);
        for (const auto* key : {"OPTN", "EXP", "AC/ON"})
            guest.key(key, "down");
        run(1300);
        guest.key("", "release-all");
        run(900);
        tap("F1", 800);
        tap("9", 800);
        tap("3", 1000);
        tap("EXIT", 1400);
        tap("EXIT", 25);
        const auto returning = diagnostic.save_snapshot();
        check(!diagnostic.read_giii_usb_volume().empty() &&
                  !diagnostic.storage_catalog().entries.empty() &&
                  diagnostic.save_snapshot() == returning,
              "First USB mount after diagnostics must not resume the paused calculator");
        std::array<u8, 16> body{};
        body[10] = '7';
        body[11] = 0x0e;
        body[12] = 'A';
        const std::string name = std::string(2, '\x99') + "CHECK";
        std::array input{detail::program_archive(name, body)};
        session.import_main_programs(input);
        acknowledge();
        const auto state = session.save_snapshot();
        session.import_main_programs(input, {}, ProgramConflict::skip);
        check(state == session.save_snapshot(), "Skipping a program modified the machine");
        body[10] = '9';
        input.front() = detail::program_archive(name, body);
        session.import_main_programs(input, {}, ProgramConflict::replace);
        acknowledge();
        compare_directory(session);
        const auto ram = session.main_memory_files();
        const auto it = std::ranges::find_if(
            ram, [](const auto& f) { return main_memory_path(f).category == "PROGRAM"; });
        check(it != ram.end() && it->data == input.front().data, "Replacement program mismatch");
        const std::array copies{StorageCopyRequest{main_memory_path(*it), std::string("COPY.g1m"),
                                                   u32(it->data.size())}};
        session.copy_storage_files(copies);
        acknowledge();
        check(session.export_storage("COPY.g1m") == it->data, "Copy to storage failed");
        session.delete_main_programs(std::span(&*it, 1));
        acknowledge();
        compare_directory(session);
        check(std::ranges::none_of(
                  session.main_memory_files(),
                  [](const auto& f) { return main_memory_path(f).category == "PROGRAM"; }),
              "Deleted program survived");
        const std::array paste{StorageCopyRequest{
            std::string("COPY.g1m"), MainMemoryPath{"PROGRAM", ""}, u32(it->data.size())}};
        session.copy_storage_files(paste);
        check(std::ranges::any_of(session.main_memory_files(),
                                  [&](const auto& f) { return f.data == it->data; }),
              "Paste into main memory failed");
        std::cout << "PASS native GIII main program copy, paste, skip, replace and delete\n";
        acknowledge();
        const std::array<std::string, 2> fixed_paths{"@MainMem/SETUP.g2m", "@MainMem/ALPHAMEM.g1m"};
        const auto original = session.export_storage_batch(fixed_paths);
        auto changed = original;
        changed[0].data.at(76) ^= 1;
        changed[1].data.at(88) ^= 1;
        refused(session, [&] { session.restore_main_records(changed, ProgramConflict::reject); });
        refused(session, [&] { session.delete_main_programs(original); });
        session.restore_main_records(changed, ProgramConflict::replace);
        acknowledge();
        const auto projected = session.export_storage_batch(fixed_paths);
        check(projected[0].data == changed[0].data && projected[1].data == changed[1].data,
              "Restored fixed records differ on the next real USB connection");
        session.restore_main_records(original, ProgramConflict::replace);
        check(std::ranges::any_of(session.main_memory_files(),
                                  [&](const auto& f) { return f.data == it->data; }),
              "Restoring SETUP or ALPHAMEM changed an unrelated program");
        std::cout << "PASS native GIII SETUP and ALPHAMEM restore and remount\n";
    } else if (stage_name == "prepare") {
        session.run(200'000'000);
        acknowledge();
        const auto original = session.storage_catalog();
        check(original.free_bytes == 3'112'960u && original.capacity_bytes == 3'125'248u,
              "Unexpected factory FAT capacity");
        edit(create_directory, {"Projects"});
        std::cout << "PASS create directory" << '\n';
        auto initial = files;
        initial.front().data = {0xff, 0x00};
        unsigned polls = 0;
        refused(session, [&] {
            session.import_storage(initial, "Projects", {}, {}, [&] { return ++polls >= 12; });
        });
        check(polls >= 12, "Batch import did not reach the cancellation hook");
        // Leave the native disconnect notice on screen. The next transaction
        // must reconnect without asking the user to dismiss it first.
        session.import_storage(initial, "Projects");
        const auto unchanged = session.save_snapshot();
        const std::array<std::string, 2> all{initial.front().name, initial.back().name};
        session.import_storage(initial, "Projects", {}, all);
        check(session.save_snapshot() == unchanged,
              "Identical replacement should not eject or commit");
        const std::array<std::string, 1> approved{files.front().name};
        refused(session, [&] { session.import_storage(files, "Projects", {}, approved); });
        session.import_storage(std::span(files).first(1), "Projects", {}, approved);
        acknowledge();
        std::cout << "PASS cancelled import and consecutive native batch imports across clusters"
                  << '\n';
        refused(session, [&] { session.import_storage(files, "Projects"); });
        refused(session, [&] { edit(delete_empty_directory, {"Projects"}); });
        refused(session, [&] { edit(rename_directory, {"Projects", "@MainMem"}); });
        refused(session, [&] { edit(delete_files, {"@mainmem/SETUP.g2m"}); });
        bool cancel = false;
        const std::array<std::string, 1> transient{"Cancelled"};
        refused(session, [&] {
            session.edit_storage(
                create_directory, transient, [&] { return cancel; },
                [&](StorageEditStage stage) { cancel = stage == StorageEditStage::verifying; });
        });
        check(cancel, "Cancellation did not reach verification");
        std::cout << "PASS collision, non-empty directory, Main Memory and late cancellation"
                  << '\n';
        checkpoint(session, "prepared.e98state");
    } else if (stage_name == "copy") {
        restore(session, "prepared.e98state");
        edit(rename_file, {"Projects/First file.py", "Projects/Renamed.py"});
        edit(rename_directory, {"Projects", "Examples"});
        std::cout << "PASS file and directory rename" << '\n';
        const std::array<StorageCopyRequest, 2> copies{{
            {std::string("Examples/Renamed.py"), std::string("Copy.py"), u32(files[0].data.size())},
            {std::string("Examples/Second.txt"), std::string("Copy.txt"),
             u32(files[1].data.size())},
        }};
        session.copy_storage_files(copies);
        acknowledge();
        checkpoint(session, "copied.e98state");
    } else if (stage_name == "cleanup") {
        restore(session, "copied.e98state");
        auto restored = session.fork();
        restored.restart();
        restored.run(200'000'000);
        restored.machine().key("EXIT");
        restored.run(120'000'000);
        const std::array<std::string, 4> paths{"Copy.py", "Copy.txt", "Examples/Renamed.py",
                                               "Examples/Second.txt"};
        const auto exported = restored.export_storage_batch(paths);
        check(exported.size() == paths.size(), "Missing cold readback files");
        for (std::size_t i = 0; i < paths.size(); ++i)
            check(exported[i].name == paths[i] && exported[i].data == files[i % 2].data,
                  "Cold file copy mismatch");
        std::cout << "PASS copy, fork, cold reboot and batch export" << '\n';
        edit(delete_files, {"Examples/Renamed.py", "Examples/Second.txt", "Copy.py", "Copy.txt"});
        const auto final_catalog = edit(delete_empty_directory, {"Examples"});
        check(final_catalog.free_bytes == 3'112'960u &&
                  std::ranges::all_of(
                      final_catalog.entries,
                      [](const auto& entry) { return entry.directory == "@MainMem"; }),
              "FAT allocation or catalog not restored");
        std::cout << "PASS native GIII storage cleanup\n";
    } else {
        throw Fault("Expected programs, prepare, copy or cleanup");
    }
    const auto& m = session.machine();
    check(!m.cpu.illegal && !m.cpu.exceptions && m.unknown_mmio().empty() && !m.usb()->attached() &&
              !m.nor_status()->busy && !m.nor_status()->rejected,
          "Fault or pending transfer after native edits");
    check(read_rom(path) == rom && std::ranges::equal(rom, m.flash_image().first(rom.size())),
          "Firmware changed");
    std::cout << "PASS native GIII firmware integrity\n";
}
} // namespace

int main(int argc, char** argv) {
    try {
        check(argc == 3, "Expected a stock GIII 3.50 or 3.71 ROM and test stage");
        exercise(argv[1], argv[2]);
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
