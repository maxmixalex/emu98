#pragma once
#include "emu98/program_archive.hpp"
#include "../core/usb_msc.hpp"
#include <array>

namespace main_archive_tests {
using namespace emu98;

// A native decimal is twelve bytes. The dimensions and sixteen-byte prefix
// are part of the payload, not the outer G1M record header.
inline StorageFile numeric(u8 type, const std::string& name, u8 digit) {
    std::array<u8, 28> payload{};
    payload[9] = 1;
    if (type == 6)
        payload[11] = 1;
    payload[16] = 0x10;
    payload[17] = digit;
    return detail::data_archive(type, name, payload);
}

inline StorageFile mixed() {
    std::array<u8, 12> body{};
    body[10] = '7';
    const std::array files{detail::program_archive("MIX", body),
                           numeric(5, "1LIST1", 1),
                           numeric(5, "1LIST2", 2),
                           numeric(5, "2LIST1", 3),
                           numeric(6, "MAT_A", 4),
                           detail::data_archive(7, "PICT1", std::vector<u8>(2048))};
    const std::array choices{ProgramSelection{0, 0, "MIX"},    ProgramSelection{1, 0, "1LIST1"},
                             ProgramSelection{2, 0, "1LIST2"}, ProgramSelection{3, 0, "2LIST1"},
                             ProgramSelection{4, 0, "MAT_A"},  ProgramSelection{5, 0, "PICT1"}};
    return select_program_archive(files, choices);
}

inline void transfer(Session session) {
    const std::array files{mixed()};
    session.import_main_programs(files);
    const auto assert_value = [&](const std::string& id, const std::string& expected) {
        const auto array = session.machine().debug_basic_array(id);
        if (array.cells.size() != 1 || array.cells.front().real != expected)
            throw Fault("Native mixed G1M value mismatch");
    };
    assert_value("1LIST1", "1");
    assert_value("1LIST2", "2");
    assert_value("2LIST1", "3");
    assert_value("MAT_A", "4");
    const auto original = session.save_snapshot();
    const std::array replacement{numeric(5, "1LIST1", 5), numeric(6, "MAT_A", 6)};
    bool refused = false;
    try {
        session.import_main_programs(replacement);
    } catch (const Fault& e) {
        refused =
            std::string_view(e.what()) == "A main memory record with this name already exists";
    }
    session.import_main_programs(replacement, {}, ProgramConflict::skip);
    if (!refused || original != session.save_snapshot())
        throw Fault("Rejecting or skipping a data collision changed the guest");
    const auto ready = [&] {
        if (session.machine().uses_usb_mass_storage()) {
            session.machine().key("EXIT");
            session.run(120'000'000);
        }
        session.machine().key("MENU");
        session.run(15'000'000);
    };
    ready();
    session.import_main_programs(replacement, {}, ProgramConflict::replace);
    assert_value("1LIST1", "5");
    assert_value("MAT_A", "6");
    ready();
    session.delete_main_programs(replacement);
    assert_value("1LIST2", "2");
    assert_value("2LIST1", "3");
    const auto live = session.machine().main_memory_files();
    const auto exists = [&](std::string_view name) {
        return std::ranges::find(live, name, &StorageFile::name) != live.end();
    };
    if (exists("1LIST1.g1m") || exists("MAT_A.g1m") || !exists("MIX.g1m") || !exists("PICT1.g1m"))
        throw Fault("Mixed G1M replacement or deletion changed unrelated records");
}
} // namespace main_archive_tests
