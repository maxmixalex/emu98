// Owned-ROM integration: exercise real USB transfers from an active RUN-MAT
// session. Only generated test files and non-private test results are emitted.
#include "emu98/session.hpp"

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
std::vector<u8> load(const char* path) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    require(file && file.tellg() == gii_sh4a.flash_bytes, "Expected complete owned ROM");
    std::vector<u8> bytes(gii_sh4a.flash_bytes);
    file.seekg(0);
    require(bool(file.read(reinterpret_cast<char*>(bytes.data()), bytes.size())), "Read ROM");
    return bytes;
}
void key(Session& s, std::string_view name) {
    s.machine().key(name);
    s.run(12'000'000);
}
void recall(Session& s) {
    for (const auto* k : {"MENU", "1", "AC/ON", "ALPHA", "XTT", "EXE"})
        key(s, k);
}
template <typename F> void refuse(F&& action) {
    try {
        action();
    } catch (const Fault&) {
        return;
    }
    throw Fault("Expected live storage refusal");
}
void test(const char* path) {
    const auto rom = load(path);
    const auto identity = identify_rom(rom);
    require(identity.known_firmware(), "Verified native firmware required");
    Session session(std::make_unique<Machine>(rom));
    require(session.machine().usb() && !session.machine().usb()->attached(),
            "Ordinary session has a disconnected USB controller from reset");
    session.run(40'000'000);
    const auto alpha = [](const Session& current) {
        const auto files = current.current_main_records();
        const auto it = std::ranges::find(files, "ALPHAMEM.g1m", &StorageFile::name);
        require(it != files.end(), "Missing RAM variable table");
        return it->data;
    };
    const auto original_variables = alpha(session);
    for (const auto* k : {"EXE", "4", "2", "STORE", "ALPHA", "XTT", "EXE"})
        key(session, k);
    const auto checkpoint = session.save_snapshot();
    require(alpha(session) != original_variables && checkpoint == session.save_snapshot(),
            "RAM-only change detection sees variable writes without advancing the CPU");
    auto control = session.fork();
    recall(control);
    const auto expected = control.machine().lcd;
    const std::vector<u8> data(777, 0x5a);
    const std::array<StorageFile, 1> files{{{"E98HOT.G1L", data}}};
    auto cycles = session.machine().cpu.cycles;
    const auto continued = [&] {
        const auto& m = session.machine();
        require(m.cpu.cycles > cycles && !m.cpu.exceptions && !m.cpu.illegal && m.usb() &&
                    !m.usb()->attached() && !m.usb()->active() && !m.nor_status(),
                "Native transfer preserves execution timeline, NOR mode and detached USB");
        cycles = m.cpu.cycles;
    };
    bool cancelled = false;
    refuse([&] {
        session.import_storage(
            files, {}, [&](std::size_t) { cancelled = true; }, {}, [&] { return cancelled; });
    });
    require(cancelled && session.save_snapshot() == checkpoint,
            "Cancelling before publication rolls back a completed file");
    session.import_storage(files);
    continued();
    require(session.export_storage("E98HOT.G1L") == data, "Native hot import readback");
    const auto before_refusal = session.save_snapshot();
    refuse([&] { session.import_storage(files); });
    require(session.save_snapshot() == before_refusal, "Failed hot import is atomic");
    const std::array<std::string, 1> dir{"E98HOT"};
    session.edit_storage(StorageEdit::create_directory, dir);
    continued();
    const std::array<std::string, 2> rename{"E98HOT.G1L", "E98REN.G1L"};
    session.edit_storage(StorageEdit::rename_file, rename);
    continued();
    require(session.export_storage(rename[1]) == data, "Live rename bytes");
    const std::array<std::string, 1> remove{rename[1]};
    session.edit_storage(StorageEdit::delete_files, remove);
    continued();
    session.edit_storage(StorageEdit::delete_empty_directory, dir);
    continued();
    recall(session);
    // Transfers advance the RTC and cursor blink phase. Require the exact
    // reference frame within one second rather than masking any LCD pixels.
    for (unsigned i = 0; i < 60 && session.machine().lcd != expected; ++i)
        session.run(500'000);
    require(session.machine().lcd == expected,
            "RUN-MAT variable and calculation history survive writes");
    const auto live = session.save_snapshot();
    auto resumed = session.fork();
    require(resumed.save_snapshot() == live, "Post-transfer compatibility USB snapshot round trip");
    session.load_snapshot(checkpoint);
    require(session.save_snapshot() == checkpoint, "Rewind restores pre-transfer RAM and flash");
    session.machine().enable_serial();
    refuse([&] { session.import_storage(files); });
    require(session.machine().serial_attached(), "Refused write leaves attached transport intact");
    session.machine().serial_disconnect();
    // Legacy states that had no USB controller at boot cannot silently hot-add it.
    Machine old(rom);
    old.run(40'000'000);
    const auto legacy = SnapshotCodec::save(old, rom);
    session.load_snapshot(legacy);
    refuse([&] { session.import_storage(files); });
    require(session.save_snapshot() == legacy, "Legacy-state refusal preserves exact state");
    require(load(path) == rom, "Original ROM is unchanged");
    std::cout << identity.os_version << " live LINK import/mkdir/rename/delete; RAM history, "
              << "snapshot rollback and repeated cable cycles passed\n";
}
} // namespace
int main(int argc, char** argv) {
    try {
        require(argc == 2, "Pass one owned ROM");
        test(argv[1]);
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
