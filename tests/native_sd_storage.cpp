#include "emu98/session.hpp"
#include "emu98/sd_catalog.hpp"
#include <algorithm>
#include <cctype>
#include <fstream>
#include <iostream>
#include <iterator>
using namespace emu98;
namespace {
// The guest must see the empty socket before trying to initialize a card.
// Exercise the native MEMORY UI on the owned reference fixture, not a host
// dialog or OS patch. Ejection should behave exactly like a cold empty slot.
void card_detect_guest(const std::vector<u8>& rom) {
    Session session(Machine::open_image(rom));
    auto& machine = session.machine();
    session.run(30'000'000);
    const auto tap = [&](const char* key, u64 cycles = 12'000'000) {
        machine.key(key);
        session.run(cycles);
    };
    tap("MENU");
    tap("F");
    const auto menu = machine.lcd;
    const auto check_absent = [&] {
        const auto commands = machine.sd() ? machine.sd()->trace().size() : 0;
        tap("F3", 30'000'000);
        if (!machine.cpu.sleeping || machine.lcd == menu ||
            (machine.sd() && (machine.sd()->present() || machine.sd()->trace().size() != commands)))
            throw Fault("Native empty socket did not return promptly without SD commands");
        return machine.lcd;
    };
    const auto no_card = check_absent();
    tap("EXIT");
    const auto check_inserted = [&] {
        session.configure_sd(make_sd_image(16 * 1024 * 1024), true);
        tap("F3", 40'000'000);
        if (!machine.sd()->sectors_read() || machine.lcd == no_card)
            throw Fault("Native MEMORY failed to recognize inserted card");
        tap("EXIT");
    };
    check_inserted();
    session.configure_sd({}, false);
    if (check_absent() != no_card)
        throw Fault("Ejected card does not display the same native No Card screen");
    tap("EXIT");
    check_inserted();
    if (machine.cpu.illegal || machine.cpu.exceptions)
        throw Fault("Native card detection encountered CPU faults");
    std::cout << "PASS native cold empty socket, insertion, ejection and reinsertion\n"
              << std::flush;
}
// Real guest SD filesystem operations: reopen the SD browser after host editing,
// copy the newly introduced file into internal flash, and independently read it.
void hotplug_guest(const std::vector<u8>& rom) {
    Session session(Machine::open_image(rom));
    session.configure_sd(make_sd_image(), true);
    session.run(30'000'000);
    auto& machine = session.machine();
    const auto tap = [&](const char* key, u64 cycles = 12'000'000) {
        machine.key(key);
        session.run(cycles);
    };
    const std::array<SdEditRequest, 1> initial{
        {{SdEdit::import_file, {u"E98HT1.G1L"}, {}, {1, 2, 3}, {}}}};
    session.edit_sd(initial);
    tap("MENU");
    tap("F");
    tap("F3", 40'000'000);
    const auto first_reads = machine.sd()->sectors_read();
    if (!first_reads)
        throw Fault("Guest did not read the initial SD catalog");
    tap("EXIT");
    const std::vector<u8> payload{0x45, 0x39, 0x38, 0x21};
    const std::array<SdEditRequest, 2> edits{{
        {SdEdit::remove, {u"E98HT1.G1L"}, {}, {}, 3},
        {SdEdit::import_file, {u"E98HT2.G1L"}, {}, payload, {}},
    }};
    const auto cycles = machine.cpu.cycles;
    session.edit_sd(edits);
    if (&session.machine() != &machine || machine.cpu.cycles < cycles)
        throw Fault("Host SD edits reset guest execution");
    tap("F3", 40'000'000);
    if (machine.sd()->sectors_read() <= first_reads)
        throw Fault("Guest did not reread SD after simulated insertion");
    for (const auto* key : {"F1", "F2", "2", "EXE"})
        tap(key);
    Session cold(Machine::open_image(machine.flash_image()));
    cold.run(30'000'000);
    const auto catalog = cold.storage_catalog();
    const auto entry = std::ranges::find_if(catalog.entries, [](const auto& e) {
        auto name = e.name;
        for (auto& c : name)
            c = char(std::toupper(static_cast<unsigned char>(c)));
        return e.directory.empty() && name == "E98HT2.G1L";
    });
    if (entry == catalog.entries.end() || cold.export_storage(entry->name) != payload ||
        machine.cpu.illegal || machine.cpu.exceptions)
        throw Fault("Guest SD copy after hotplug did not preserve file bytes");
    std::cout << "PASS SD host edit, guest re-enumeration and cold byte readback without reset\n"
              << std::flush;
}
// Host-side file copy goes through the same transactions as imports and exports.
void copy_files(const std::vector<u8>& rom) {
    Session session(Machine::open_image(rom));
    session.configure_sd(make_sd_image(), true);
    session.run(30'000'000);
    const std::vector<u8> bytes(777, 0x39);
    const std::array<StorageFile, 1> files{{{"E98COPY.BIN", bytes}}};
    session.import_storage(files);
    const auto flash_source = StoragePath{std::string("E98COPY.BIN")};
    const auto sd_source = StoragePath{std::vector<std::u16string>{u"E98COPY.BIN"}};
    const auto copy = [&](StoragePath from, StoragePath to) {
        const std::array<StorageCopyRequest, 1> requests{
            {{std::move(from), std::move(to), u32(bytes.size())}}};
        session.copy_storage_files(requests);
    };
    const auto sd_read = [&](std::vector<std::u16string> path) {
        std::vector<u8> data;
        stream_sd_file(*session.machine().sd(), path, u32(bytes.size()),
                       [&](std::span<const u8> chunk) {
                           data.insert(data.end(), chunk.begin(), chunk.end());
                       });
        return data;
    };
    copy(flash_source, sd_source);
    if (sd_read({u"E98COPY.BIN"}) != bytes || session.export_storage("E98COPY.BIN") != bytes)
        throw Fault("Internal to SD copy failed");
    copy(sd_source, std::string("E98SDCP.BIN"));
    copy(flash_source, std::string("E98FLCP.BIN"));
    copy(sd_source, std::vector<std::u16string>{u"E98SDCP.BIN"});
    if (session.export_storage("E98SDCP.BIN") != bytes ||
        session.export_storage("E98FLCP.BIN") != bytes ||
        session.export_storage("E98COPY.BIN") != bytes || sd_read({u"E98COPY.BIN"}) != bytes ||
        sd_read({u"E98SDCP.BIN"}) != bytes)
        throw Fault("Storage copy readback mismatch");
    const auto before = session.save_snapshot();
    try {
        copy(sd_source, std::string("E98SDCP.BIN"));
        throw std::logic_error("Copy unexpectedly overwrote an existing file");
    } catch (const Fault&) {
    }
    if (session.save_snapshot() != before)
        throw Fault("Rejected copy changed session");
    std::cout << "PASS all four host copy directions, source retention and duplicate refusal\n"
              << std::flush;
}
} // namespace
int main(int argc, char** argv) {
    try {
        if (argc != 2)
            throw Fault("Pass an owned 4 MiB ROM");
        std::ifstream f(argv[1], std::ios::binary);
        const std::vector<u8> rom((std::istreambuf_iterator<char>(f)), {});
        auto image = make_sd_image(16 * 1024 * 1024);
        const auto digest = sha256(image);
        for (bool writable : {false, true}) {
            Session s(std::make_unique<Machine>(rom));
            s.configure_sd(image, writable);
            s.run(30'000'000);
            const auto before = s.storage_catalog();
            const std::array<StorageFile, 1> files{{{"E98SD.BIN", std::vector<u8>(777, 0x55)}}};
            s.import_storage(files);
            if (s.export_storage(files[0].name) != files[0].data)
                throw Fault("readback mismatch");
            const std::array<std::string, 1> names{files[0].name};
            s.edit_storage(StorageEdit::delete_files, names);
            if (sha256(s.machine().sd()->image()) != digest ||
                s.machine().sd()->writable() != writable || s.machine().sd()->modified())
                throw Fault("SD card changed");
            const auto after = s.storage_catalog();
            if (after.entries.size() != before.entries.size())
                throw Fault("catalog size changed");
            std::cout << "PASS " << (writable ? "writable" : "read-only")
                      << " 16 MiB SD with native internal storage import/export/delete\n"
                      << std::flush;
        }
        if (identify_rom(rom).exact_reference) {
            card_detect_guest(rom);
            hotplug_guest(rom);
        }
        copy_files(rom);
        return 0;
    } catch (std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
