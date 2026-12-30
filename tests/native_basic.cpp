#include "main_archive.hpp"
#include "emu98/program_archive.hpp"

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
void tap(Session& s, std::string_view key) {
    s.machine().key(key);
    s.run(s.machine().profile.model_ips / 3);
}
void keys(Session& s, std::initializer_list<const char*> sequence) {
    for (const auto* key : sequence)
        tap(s, key);
}
Session start(const char* path) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    require(bool(file), "Open native ROM or stock archive");
    const auto size = file.tellg();
    if (size == giii_firmware_bytes || size == giii_sh4a_research.flash_bytes) {
        static const Session editor = [&] {
            std::vector<u8> firmware(static_cast<std::size_t>(size));
            file.seekg(0);
            require(bool(file.read(reinterpret_cast<char*>(firmware.data()), size)),
                    "Read GIII ROM");
            Session s(Machine::open_giii_research(firmware));
            s.run(200'000'000);
            s.machine().key("EXIT");
            s.run(120'000'000);
            keys(s, {"B", "F3", "SIN", "EXE"});
            return s;
        }();
        return editor.fork();
    }
    require(size == gii_sh4a.flash_bytes || size == 0x250000 || size == 0x270000,
            "Expected complete owned ROM or stock archive prefix");
    std::vector<u8> bytes(gii_sh4a.flash_bytes, 0xff);
    file.seekg(0);
    require(bool(file.read(reinterpret_cast<char*>(bytes.data()), size)), "Read ROM");
    Session s(Machine::open_image(bytes, false, NorProfile{}));
    s.run(s.machine().profile.architecture == CpuArchitecture::sh3 ? 25'000'000 : 40'000'000);
    if (s.machine().profile.architecture == CpuArchitecture::sh3) {
        for (auto key : {"F6", "EXE", "MENU"}) {
            s.machine().key(key);
            s.run(15'000'000);
        }
    }
    keys(s, {"MENU", "B", "F3", "SIN", "EXE"}); // create D using PRGM's alpha entry
    return s;
}
BasicProgram program(Machine& m, std::string_view name) {
    const auto catalog = m.debug_basic_programs();
    const auto found = std::ranges::find(catalog, name, &BasicProgram::name);
    require(found != catalog.end(), "Native program missing");
    return *found;
}
void main_transfer(const char* path) {
    auto s = start(path);
    if (s.machine().profile.id != gii_sh4a.id)
        return;
    keys(s, {"7", "EXIT", "MENU"});
    for (int i = 0; i < 50 && !s.machine().storage_transfer_idle(); ++i)
        s.run(1'000'000);
    const auto initial = s.save_snapshot();
    const auto files = s.main_memory_files();
    const auto setup = std::ranges::find(files, "SETUP.g2m", &StorageFile::name);
    require(setup != files.end() && setup->data.size() == 176 && setup->data[8] == 0x9d &&
                setup->data[68] == 0x14 && setup->data[72] == 100 && initial == s.save_snapshot(),
            "Native setup descriptor did not produce an isolated SETUP archive");
    const auto d = std::ranges::find(files, "D.g1m", &StorageFile::name);
    require(d != files.end(), "Native main memory source program");
    main_archive_tests::transfer(s.fork());
    auto copy = *d;
    copy.data[60] = 'X';
    // Compare can bundle several selected versions into a single archive.
    // Progress must still visit each destination program.
    auto bundle_session = s.fork();
    const std::array<ProgramSelection, 2> selected_records{{{0, 0, "E98F1"}, {0, 0, "E98F2"}}};
    const auto selected_bundle = select_program_archive(std::span(&copy, 1), selected_records);
    std::vector<std::size_t> progress;
    bundle_session.import_main_programs(std::span(&selected_bundle, 1),
                                        [&](std::size_t done) { progress.push_back(done); });
    require(progress == std::vector<std::size_t>{1, 2} &&
                program(bundle_session.machine(), "E98F1").digest ==
                    program(bundle_session.machine(), "E98F2").digest,
            "Progress should follow selected programs in a bundle");
    const auto old = s.save_snapshot();
    bool interrupted = false;
    try {
        s.import_main_programs(std::span(&copy, 1), [&](std::size_t done) {
            interrupted = done == 1;
            throw Fault("Cancel before commit");
        });
    } catch (const Fault&) {
        if (!interrupted)
            throw;
    }
    require(interrupted && s.save_snapshot() == old,
            "Interrupted main memory transfer changed state");
    s.import_main_programs(std::span(&copy, 1));
    require(program(s.machine(), "D").digest == program(s.machine(), "X").digest,
            "Native main memory program readback");
    const auto committed = s.save_snapshot();
    bool duplicate = false;
    try {
        s.import_main_programs(std::span(&copy, 1));
    } catch (const Fault&) {
        duplicate = true;
    }
    require(duplicate && s.save_snapshot() == committed,
            "Duplicate main memory transfer changed state");

    // Real exported programs may have arbitrary alignment bytes following
    // their terminator. Do not confuse these with the eight-byte password.
    auto& padded = copy.data;
    padded.resize(92);
    const auto inverted_size_byte = [&](unsigned offset) {
        return u8(~(padded.size() + offset) & 0xffu);
    };
    padded[14] = inverted_size_byte(0x41);
    padded[19] = inverted_size_byte(0);
    padded[20] = inverted_size_byte(0xb8);
    padded[60] = 'P';
    padded[72] = 16;
    constexpr std::array<u8, 6> code{'7', 0x0e, 'A', 0, 0x43, 0x4c};
    std::ranges::copy(code, padded.begin() + 86);
    padded[76] = 'X';
    bool password = false;
    try {
        (void)inspect_g1m_programs(copy.data);
    } catch (const Fault& e) {
        password = std::string_view(e.what()).starts_with("Password-protected");
    }
    require(password && s.save_snapshot() == committed, "Editor exposed a protected program");
    auto opaque = s.fork();
    opaque.import_main_programs(std::span(&copy, 1));
    require(std::ranges::any_of(opaque.machine().main_memory_files(),
                                [&](const auto& file) { return file.data == padded; }) &&
                std::ranges::none_of(opaque.machine().debug_basic_programs(),
                                     [](const auto& p) { return p.name == "P"; }),
            "Protected program must survive opaque transfer without debugger access");
    padded[76] = 0;
    s.import_main_programs(std::span(&copy, 1));
    const auto actual = s.machine().main_memory_files();
    const auto p = std::ranges::find(actual, "P.g1m", &StorageFile::name);
    require(p != actual.end() && p->data == padded, "Nonzero G1M alignment bytes lost");

    // A bundle can contain more than one record in a PROGRAM group.
    auto bundle = padded;
    bundle.insert(bundle.end(), padded.begin() + 52, padded.end());
    bundle[14] = u8(~(bundle.size() + 0x41u));
    bundle[19] = u8(~bundle.size());
    bundle[20] = u8(~(bundle.size() + 0xb8u));
    bundle[31] = 0xfd;
    bundle[51] = 2;
    bundle[padded.size() + 8] = 'Q';
    const auto preview = inspect_g1m_programs(bundle);
    require(preview.size() == 2 && preview.front().name == "P" && preview.back().name == "Q" &&
                preview.front().size == 16 && preview.back().size == 16,
            "Program bundle preview lost record names, order or lengths");

    auto replacement = copy;
    replacement.data[86] = '9';
    const auto before_skip = s.save_snapshot();
    s.import_main_programs(std::span(&replacement, 1), {}, ProgramConflict::skip);
    require(s.save_snapshot() == before_skip, "Skipping an existing program changed state");
    s.import_main_programs(std::span(&replacement, 1), {}, ProgramConflict::replace);
    const auto replaced = s.save_snapshot();
    bool stale = false;
    try {
        s.delete_main_programs(std::span(&*p, 1));
    } catch (const Fault&) {
        stale = true;
    }
    require(stale && s.save_snapshot() == replaced, "Deleted a replaced program from stale data");
    const StorageCopyRequest request{main_memory_path(*p), MainMemoryPath{"PROGRAM", "Q"},
                                     u32(padded.size())};
    s.copy_storage_files(std::span(&request, 1));
    auto remove = s.main_memory_files();
    std::erase_if(remove,
                  [](const auto& file) { return file.name != "P.g1m" && file.name != "Q.g1m"; });
    require(remove.size() == 2 && remove.front().data[86] == '9' &&
                program(s.machine(), "P").digest == program(s.machine(), "Q").digest,
            "Renamed main memory copy lost replaced program");
    s.delete_main_programs(remove);
    const auto remaining = s.main_memory_files();
    require(std::ranges::none_of(
                remaining,
                [](const auto& file) { return file.name == "P.g1m" || file.name == "Q.g1m"; }) &&
                program(s.machine(), "D").digest == program(s.machine(), "X").digest,
            "Main memory batch deletion changed unrelated programs");
    require(!editable_main_record(*setup), "SETUP is a fixed object");
    std::vector<StorageFile> records;
    for (const auto& file : remaining) {
        if (file.name == "ALPHAMEM.g1m")
            require(!editable_main_record(file), "ALPHAMEM is a fixed object");
        if (editable_main_record(file))
            records.push_back(file);
    }
    if (records.empty())
        return;
    const auto before_records = s.save_snapshot();
    bool interrupted_records = false;
    try {
        s.restore_main_records(records, ProgramConflict::reject);
    } catch (const Fault&) {
        interrupted_records = true;
    }
    require(interrupted_records && s.save_snapshot() == before_records,
            "Application restore without replacement approval");
    s.delete_main_programs(records);
    s.restore_main_records(records, ProgramConflict::reject);
    const auto restored = s.main_memory_files();
    for (const auto& file : records) {
        const auto item = std::ranges::find(restored, main_memory_path(file), main_memory_path);
        require(item != restored.end() && item->data == file.data,
                "Restored application record differs from the original");
    }
    require(program(s.machine(), "X").digest == program(s.machine(), "D").digest,
            "Restoring application files altered a program");
}
void stop(Session& s, std::string_view name, u32 offset, u32 line, bool end = false) {
    s.run(15'000'000);
    const auto state = s.machine().debug_basic_inspection();
    require(state.enabled && s.machine().at_breakpoint() && state.location &&
                state.location->program == name && state.location->offset == offset &&
                state.location->line == line && state.location->end == end,
            "Wrong native BASIC statement-entry stop");
    require(!state.frames.empty() && state.frames.back().program == name &&
                state.frames.back().offset == offset,
            "Native call frame at statement");
}
void next(Session& s, std::string_view name, u32 offset, u32 line, bool end = false) {
    const auto before = s.machine().cpu.cycles;
    s.machine().debug_basic_resume(true);
    stop(s, name, offset, line, end);
    require(s.machine().cpu.cycles > before, "Next must execute native instructions");
}
void bcd(Machine& m, char name, std::array<u8, 9> expected) {
    // Verify the actual native decimal payload independently of the inspector.
    const auto vars = inspect_basic_scalars(m);
    require(vars.size() == 26, "Native scalar table not found");
    const auto actual = debug_read_array(m, vars[std::size_t(name - 'A')].address, expected.size());
    require(std::ranges::equal(actual, expected), "Original BASIC arithmetic result disagrees");
}
void arithmetic(const char* path) {
    auto s = start(path);
    auto& m = s.machine();
    keys(s, {"1", "2",   "3", "4",     "5", "STORE", "A", "EXE", "6",   "7",
             "8", "9",   "0", "STORE", "B", "EXE",   "A", "+",   "B",   "STORE",
             "C", "EXE", "A", "+",     "1", "STORE", "A", "EXE", "EXIT"});
    const auto source = program(m, "D");
    require(source.bytes == 28 && source.statements.size() == 4 &&
                source.statements[2].text == "A+B->C",
            "Native source decoding");
    const auto checkpoint = s.save_snapshot();
    (void)m.debug_basic_programs();
    require(s.save_snapshot() == checkpoint, "Program inspection modified guest state");
    {
        // Exercise display-only parsing on an isolated native program object.
        // Do not execute this deliberately mixed/unknown byte stream.
        auto edited = s.fork();
        auto& guest = edited.machine();
        constexpr std::array<u8, 25> tokens{0x81, '0',  0x0e, 'A',  0x0d, '"',  'x',  ':',  'y',
                                            '"',  ':',  0x7f, 0x00, 0x10, '1',  0x0c, 0xf7, 0xff,
                                            0x0d, '\'', 'c',  ':',  'd',  0x0d, 0};
        guest.debug_write_array(source.address, tokens);
        const auto decoded = program(guest, "D");
        const auto& rows = decoded.statements;
        require(decoded.bytes == 24 && rows.size() == 5 && rows[0].text == "sin 0->A" &&
                    rows[1].offset == 5 && rows[1].text == "\"x:y\"" && rows[2].offset == 11 &&
                    rows[2].text == "Xmin\342\211\244"
                                    "1\342\227\242" &&
                    rows[3].offset == 16 && rows[3].text == "\\xF7\\xFF" && rows[4].offset == 19 &&
                    rows[4].line == 3 && rows[4].text == "'c:d",
                "Expanded spelling must preserve paired tokens, quotes, comments and delimiters");
    }

    {
        auto edited = s.fork();
        auto& guest = edited.machine();
        guest.debug_basic_break("D", 8);
        // Simulate a changed source byte in the isolated copy. An old breakpoint
        // must not silently bind to new code that happens to use the same offset.
        constexpr std::array<u8, 1> replacement{'2'};
        guest.debug_write_array(source.address, replacement);
        require(program(guest, "D").digest != source.digest, "Edited source identity");
        guest.key("F1");
        edited.run(15'000'000);
        require(!guest.at_breakpoint(), "Stale source breakpoint must not fire");
        bcd(guest, 'A', {0x10, 0x42, 0x23, 0x46, 0, 0, 0, 0, 0});
    }
    m.debug_basic_break("D", 8);
    // Add a program that sorts before D; the native storage manager relocates D.
    keys(s, {"F3", "XTT", "EXE", "9", "STORE", "Z", "EXE", "EXIT"});
    const auto relocated = program(m, "D");
    require(source.address != relocated.address && source.digest == relocated.digest,
            "Native program must relocate without changing its source identity");
    // Select D in the two-program list (newly created A is selected).
    tap(s, "DOWN");
    m.key("F1");
    stop(s, "D", 8, 2);
    bcd(m, 'A', {0x10, 0x41, 0x23, 0x45, 0, 0, 0, 0, 0});
    next(s, "D", 16, 3);
    bcd(m, 'B', {0x10, 0x46, 0x78, 0x90, 0, 0, 0, 0, 0});
    next(s, "D", 22, 4);
    bcd(m, 'C', {0x10, 0x48, 0x02, 0x35, 0, 0, 0, 0, 0});
    next(s, "D", 28, 5, true);
    bcd(m, 'A', {0x10, 0x41, 0x23, 0x46, 0, 0, 0, 0, 0});
    const auto saved = s.save_snapshot();
    s.load_snapshot(saved);
    require(!s.machine().debug_basic_inspection().enabled &&
                s.machine().debug_basic_inspection().breakpoints.empty(),
            "Native BASIC debug configuration must not be restored into guest state");
}
void token_functions(const char* path) {
    auto s = start(path);
    auto& m = s.machine();
    keys(s, {"SIN", "0", "STORE", "A", "EXE", "COS", "0", "STORE", "B", "EXE", "EXIT"});
    const auto source = program(m, "D");
    require(source.statements.size() == 2 && source.statements[0].text == "sin 0->A" &&
                source.statements[1].text == "cos 0->B",
            "Decode native trigonometric function tokens");
    m.debug_basic_resume(true);
    m.key("F1");
    stop(s, "D", 0, 1);
    next(s, "D", 5, 2);
    next(s, "D", 10, 3, true);
    bcd(m, 'A', {0, 0, 0, 0, 0, 0, 0, 0, 0});
    bcd(m, 'B', {0x10, 0x01, 0, 0, 0, 0, 0, 0, 0});
}
void branch(const char* path, bool condition) {
    auto s = start(path);
    auto& m = s.machine();
    keys(s, {"SHIFT", "VARS",  "F1",    "F1",  condition ? "1" : "0",
             "EXE",   "SHIFT", "VARS",  "F1",  "F2",
             "EXE",   "8",     "STORE", "A",   "EXE",
             "SHIFT", "VARS",  "F1",    "F4",  "EXE",
             "9",     "STORE", "B",     "EXE", "EXIT",
             "EXIT",  "EXIT"});
    const auto source = program(m, "D");
    require(source.bytes == 18 && source.statements.size() == 5 &&
                source.statements[0].text == (condition ? "If 1" : "If 0") &&
                source.statements[1].text == "Then" && !source.statements[1].breakable,
            "Decode native F7 00 token without truncation and recognize structural Then");
    bool refused = false;
    try {
        m.debug_basic_break("D", 4);
    } catch (const Fault&) {
        refused = true;
    }
    require(refused, "Structural Then must not accept a breakpoint");
    m.debug_basic_resume(true);
    m.key("F1");
    stop(s, "D", 0, 1);
    if (condition) {
        next(s, "D", 7, 3);
        next(s, "D", 11, 4);
    }
    next(s, "D", 14, 5);
    next(s, "D", 18, 6, true);
    bcd(m, 'B', {0x10, 0x09, 0, 0, 0, 0, 0, 0, 0});
    if (condition)
        bcd(m, 'A', {0x10, 0x08, 0, 0, 0, 0, 0, 0, 0});
}
void calls(const char* path) {
    auto s = start(path);
    auto& m = s.machine();
    // D is the callee, A the caller. All source bytes are generated by PRGM.
    keys(s, {"A",     "+",   "1",     "STORE", "A",    "EXE",   "EXIT", "F3", "XTT",
             "EXE",   "1",   "STORE", "A",     "EXE",  "SHIFT", "VARS", "F2", "F1",
             "ALPHA", "EXP", "D",     "ALPHA", "EXP",  "EXE",   "A",    "+",  "2",
             "STORE", "B",   "EXE",   "EXIT",  "EXIT", "EXIT"});
    const auto source = program(m, "A");
    require(source.statements.size() == 3 && source.statements[1].text == "Prog \"D\"",
            "Native Prog token decoding");
    const auto begin = s.save_snapshot();
    // Step into and back out of the original interpreter's child frame.
    m.debug_basic_resume(true);
    m.key("F1");
    stop(s, "A", 0, 1);
    next(s, "A", 4, 2);
    require(m.debug_basic_inspection().frames.size() == 1, "Caller depth");
    bool refused = false;
    try {
        m.debug_basic_step(BasicStep::out);
    } catch (const Fault&) {
        refused = true;
    }
    require(refused, "Top-level Step Out must refuse");
    next(s, "D", 0, 1);
    const auto frames = m.debug_basic_inspection().frames;
    require(frames.size() == 2 && frames[0].program == "A" && frames[0].offset == 8 &&
                frames[1].program == "D",
            "Native caller resume cursor");
    m.debug_basic_step(BasicStep::out);
    stop(s, "A", 9, 3);
    bcd(m, 'A', {0x10, 0x02, 0, 0, 0, 0, 0, 0, 0});
    next(s, "A", 15, 4, true);
    bcd(m, 'B', {0x10, 0x04, 0, 0, 0, 0, 0, 0, 0});
    // Independently run the same call with Step Over, which must execute D.
    s.load_snapshot(begin);
    auto& other = s.machine();
    other.debug_basic_break("A", 4);
    other.key("F1");
    stop(s, "A", 4, 2);
    other.debug_basic_step(BasicStep::over);
    stop(s, "A", 9, 3);
    bcd(other, 'A', {0x10, 0x02, 0, 0, 0, 0, 0, 0, 0});
    // Explicit callee breakpoints take priority over Step Over.
    s.load_snapshot(begin);
    auto& child = s.machine();
    child.debug_basic_break("A", 4);
    child.debug_basic_break("D", 0);
    child.key("F1");
    stop(s, "A", 4, 2);
    child.debug_basic_step(BasicStep::over);
    stop(s, "D", 0, 1);
    child.debug_basic_step(BasicStep::out);
    stop(s, "A", 9, 3);
}
void loop(const char* path) {
    auto s = start(path);
    auto& m = s.machine();
    keys(s, {"1",     "STORE", "A",     "EXE",  "SHIFT", "VARS",  "F1",   "F6",  "F1",  "1",
             "STORE", "B",     "SHIFT", "VARS", "F1",    "F6",    "F2",   "3",   "EXE", "A",
             "+",     "1",     "STORE", "A",    "EXE",   "SHIFT", "VARS", "F1",  "F6",  "F4",
             "EXE",   "9",     "STORE", "C",    "EXE",   "EXIT",  "EXIT", "EXIT"});
    const auto p = program(m, "D");
    require(p.bytes == 26 && p.statements.size() == 5 && p.statements[1].text == "For 1->B To 3" &&
                p.statements[3].text == "Next",
            "Original loop tokens");
    m.debug_basic_resume(true);
    m.key("F1");
    stop(s, "D", 0, 1);
    next(s, "D", 4, 2);
    for (int i = 0; i < 3; ++i) {
        next(s, "D", 13, 3);
        m.debug_basic_step(BasicStep::over);
        stop(s, "D", 19, 4);
    }
    next(s, "D", 22, 5);
    next(s, "D", 26, 6, true);
    bcd(m, 'A', {0x10, 0x04, 0, 0, 0, 0, 0, 0, 0});
    bcd(m, 'C', {0x10, 0x09, 0, 0, 0, 0, 0, 0, 0});
}
void recursion(const char* path) {
    auto s = start(path);
    auto& m = s.machine();
    keys(s, {"A",   "-",     "1",     "STORE", "A",     "EXE",   "SHIFT", "VARS",  "F1",    "F1",
             "A",   "EXE",   "SHIFT", "VARS",  "F1",    "F2",    "EXE",   "SHIFT", "VARS",  "F2",
             "F1",  "ALPHA", "EXP",   "D",     "ALPHA", "EXP",   "EXE",   "SHIFT", "VARS",  "F1",
             "F4",  "EXE",   "SHIFT", "VARS",  "F2",    "F2",    "EXE",   "9",     "STORE", "Z",
             "EXE", "EXIT",  "EXIT",  "EXIT",  "F3",    "XTT",   "EXE",   "3",     "STORE", "A",
             "EXE", "SHIFT", "VARS",  "F2",    "F1",    "ALPHA", "EXP",   "D",     "ALPHA", "EXP",
             "EXE", "7",     "STORE", "B",     "EXE",   "EXIT",  "EXIT",  "EXIT"});
    require(program(m, "D").statements[5].text == "Return", "Native Return token");
    const auto z = inspect_basic_scalars(m).at(25).address;
    const auto original_z = debug_read_array(m, z, 24);
    m.debug_basic_resume(true);
    m.key("F1");
    stop(s, "A", 0, 1);
    next(s, "A", 4, 2);
    next(s, "D", 0, 1);
    next(s, "D", 6, 2);
    next(s, "D", 13, 4);
    next(s, "D", 0, 1);
    const auto frames = m.debug_basic_inspection().frames;
    require(frames.size() == 3 && frames[1].program == "D" && frames[2].program == "D" &&
                frames[1].offset == 17,
            "Recursive native frames must not collapse by name");
    next(s, "D", 6, 2);
    next(s, "D", 13, 4);
    m.debug_basic_step(BasicStep::over);
    stop(s, "D", 18, 5);
    require(m.debug_basic_inspection().frames.size() == 3, "Step Over skips deeper recursion");
    m.debug_basic_step(BasicStep::out);
    stop(s, "D", 18, 5);
    require(m.debug_basic_inspection().frames.size() == 2, "Step Out returns one recursive frame");
    m.debug_basic_step(BasicStep::out);
    stop(s, "A", 9, 3);
    next(s, "A", 13, 4, true);
    bcd(m, 'B', {0x10, 0x07, 0, 0, 0, 0, 0, 0, 0});
    require(debug_read_array(m, z, 24) == original_z,
            "Explicit Return skips unreachable assignment");
}
void scalars(const char* path) {
    auto s = start(path);
    auto& m = s.machine();
    keys(s, {"1",     "STORE", "A",     "EXE",   "2",     "+",   "3",     "SHIFT", "0",     "STORE",
             "B",     "EXE",   "9",     "STORE", "C",     "EXE", "0",     "STORE", "D",     "EXE",
             "NEG",   "2",     ".",     "5",     "STORE", "E",   "EXE",   "NEG",   "3",     "SHIFT",
             "0",     "STORE", "G",     "EXE",   "NEG",   "2",   "-",     "4",     "SHIFT", "0",
             "STORE", "H",     "EXE",   "B",     "+",     "H",   "STORE", "I",     "EXE",   "C",
             "+",     "E",     "STORE", "F",     "EXE",   "EXIT"});
    const auto p = program(m, "D");
    require(p.statements.size() == 9 && p.statements[1].text == "2+3i->B", "Native i token");
    m.debug_basic_break("D", p.statements[6].offset, {"E > 0"});
    m.debug_basic_break("D", p.statements[7].offset, {"A=1 And C+E≥6.5"});
    m.key("F1");
    stop(s, "D", p.statements[7].offset, 8);
    const auto vars = inspect_basic_scalars(m);
    require(vars.size() == 26 && vars[0].value == "1" && vars[1].initialized && !vars[1].value &&
                vars[2].value == "9" && vars[3].value == "0" && vars[4].value == "-2.5" &&
                vars[1].complex == BasicComplex{"2", "3"} &&
                vars[6].complex == BasicComplex{"0", "-3"} &&
                vars[7].complex == BasicComplex{"-2", "-4"},
            "Native PRGM real and complex records, including stale imaginary payload");
    const auto before = s.save_snapshot();
    bool refused = false;
    try {
        edit_basic_scalar(m, 'B', "3");
    } catch (const Fault&) {
        refused = true;
    }
    require(refused && s.save_snapshot() == before, "Real edit must refuse a complex record");
    refused = false;
    try {
        edit_basic_complex(m, 'B', "2.5", "1e100");
    } catch (const Fault&) {
        refused = true;
    }
    require(refused && s.save_snapshot() == before, "Complex edit is atomic on validation failure");
    edit_basic_complex(m, 'B', "2.5", "6.75");
    require(inspect_basic_scalars(m)[1].complex == BasicComplex{"2.5", "6.75"},
            "Exact complex edit readback");
    const auto tail = debug_read_array(m, vars[2].address + 9, 15);
    edit_basic_scalar(m, 'C', "10.25");
    require(debug_read_array(m, vars[2].address + 9, 15) == tail, "Edit preserves native tail");
    next(s, "D", p.statements.back().offset, 9);
    require(inspect_basic_scalars(m)[8].complex == BasicComplex{"0.5", "2.75"},
            "Original complex arithmetic after edit");
    next(s, "D", p.bytes, 10, true);
    require(inspect_basic_scalars(m)[5].value == "7.75", "Original PRGM arithmetic after edit");
}
void aggregate_values(const char* path) {
    auto s = start(path);
    auto& m = s.machine();
    // Native editor creates both real and complex lists/matrices. Use a
    // rectangular matrix so a column-major interpretation cannot pass.
    keys(s,
         {"SHIFT", "*",     "1",     ",",     "NEG",   "2",     ".",     "5",     ",",     "0",
          "SHIFT", "/",     "STORE", "SHIFT", "1",     "1",     "EXE",   "SHIFT", "*",     "2",
          "+",     "3",     "SHIFT", "0",     ",",     "0",     ",",     "NEG",   "4",     "SHIFT",
          "0",     "SHIFT", "/",     "STORE", "SHIFT", "1",     "2",     "EXE",   "SHIFT", "+",
          "SHIFT", "+",     "1",     ",",     "2",     ",",     "3",     "SHIFT", "-",     "SHIFT",
          "+",     "4",     ",",     "5",     ",",     "6",     "SHIFT", "-",     "SHIFT", "-",
          "STORE", "SHIFT", "2",     "A",     "EXE",   "SHIFT", "+",     "SHIFT", "+",     "2",
          "+",     "3",     "SHIFT", "0",     ",",     "4",     "SHIFT", "-",     "SHIFT", "+",
          "0",     ",",     "NEG",   "5",     "SHIFT", "0",     "SHIFT", "-",     "SHIFT", "-",
          "STORE", "SHIFT", "2",     "B",     "EXE",   "SHIFT", "1",     "1",     "SHIFT", "+",
          "2",     "SHIFT", "-",     "+",     "SHIFT", "2",     "A",     "SHIFT", "+",     "2",
          ",",     "3",     "SHIFT", "-",     "STORE", "X",     "EXE",   "SHIFT", "1",     "2",
          "SHIFT", "+",     "1",     "SHIFT", "-",     "+",     "SHIFT", "2",     "B",     "SHIFT",
          "+",     "1",     ",",     "1",     "SHIFT", "-",     "STORE", "Y",     "EXE",   "EXIT"});
    const auto p = program(m, "D");
    require(p.statements.size() == 6 && p.statements[0].text == "{1,-2.5,0}->List 1" &&
                p.statements[2].text == "[[1,2,3][4,5,6]]->Mat A",
            "Native array token decoding");
    m.debug_basic_break("D", p.statements[4].offset);
    m.key("F1");
    stop(s, "D", p.statements[4].offset, 5);
    const auto before = s.save_snapshot();
    const auto catalog = m.debug_basic_arrays();
    const auto check = [&](const BasicArrayInfo& expected,
                           const std::vector<BasicArrayCell>& cells) {
        require(std::ranges::find(catalog, expected) != catalog.end(), "Native array metadata");
        const auto array = m.debug_basic_array(expected.id);
        require(array.info == expected && array.cells == cells, "Native array cell values");
    };
    check({"1LIST1", 1, 3, 1, false}, {{"1", {}}, {"-2.5", {}}, {"0", {}}});
    check({"1LIST2", 1, 3, 1, true}, {{"2", "3"}, {"0", {}}, {"0", "-4"}});
    check({"MAT_A", 0, 2, 3, false},
          {{"1", {}}, {"2", {}}, {"3", {}}, {"4", {}}, {"5", {}}, {"6", {}}});
    check({"MAT_B", 0, 2, 2, true}, {{"2", "3"}, {"4", {}}, {"0", {}}, {"0", "-5"}});
    require(s.save_snapshot() == before, "Array inspection is read-only");
    const auto refuses = [&](const auto& action) {
        bool refused = false;
        try {
            action();
        } catch (const Fault&) {
            refused = true;
        }
        require(refused && s.save_snapshot() == before,
                "Invalid array edit must leave RAM unchanged");
    };
    refuses([&] { m.debug_basic_array_edit("1LIST1", 0, 1, "1"); });
    refuses([&] { m.debug_basic_array_edit("MAT_A", 1, 4, "1"); });
    refuses([&] { m.debug_basic_array_edit("MAT_A", 1, 1, "1", "2"); });
    refuses([&] { m.debug_basic_array_edit("MAT_B", 1, 1, "4.25", "1e100"); });
    refuses([&] { m.debug_basic_array_edit("MAT_B", 1, 1, "4.25"); });
    m.debug_basic_array_edit("1LIST1", 2, 1, "-10.25");
    m.debug_basic_array_edit("MAT_A", 2, 3, "12.75");
    m.debug_basic_array_edit("1LIST2", 1, 1, "1.25", "2.5");
    m.debug_basic_array_edit("MAT_B", 1, 1, "4.25", "-1.5");
    m.debug_basic_array_edit("MAT_B", 2, 1, "7");
    check({"1LIST1", 1, 3, 1, false}, {{"1", {}}, {"-10.25", {}}, {"0", {}}});
    check({"1LIST2", 1, 3, 1, true}, {{"1.25", "2.5"}, {"0", {}}, {"0", "-4"}});
    check({"MAT_A", 0, 2, 3, false},
          {{"1", {}}, {"2", {}}, {"3", {}}, {"4", {}}, {"5", {}}, {"12.75", {}}});
    check({"MAT_B", 0, 2, 2, true}, {{"4.25", "-1.5"}, {"4", {}}, {"7", {}}, {"0", "-5"}});
    next(s, "D", p.statements[5].offset, 6);
    require(inspect_basic_scalars(m)['X' - 'A'].value == "2.5",
            "Original array arithmetic uses edited real values");
    next(s, "D", p.bytes, 7, true);
    require(inspect_basic_scalars(m)['Y' - 'A'].complex == BasicComplex{"5.5", "1"},
            "Original array arithmetic uses edited complex values");
    const auto saved = s.save_snapshot();
    s.load_snapshot(saved);
    require(s.machine().debug_basic_array("MAT_B").cells[0] == BasicArrayCell{"4.25", "-1.5"},
            "Native edited values persist through snapshot restore");
}
// PRGM generates every fixture through original editor keys. A completed
// invocation is distinct from an end-token breakpoint (the OS has not yet
// returned at the latter). Verify cancellation of a pending source step.
void lifecycle(const char* path) {
    const auto check = [](Machine& m, BasicEndReason reason, u32 code, std::optional<u32> error,
                          bool stopped) {
        const auto state = m.debug_basic_inspection();
        require(state.lifecycle_supported && state.completion && !state.location &&
                    state.completion->program == "D" && state.completion->last.program == "D" &&
                    state.completion->reason == reason && state.completion->return_code == code &&
                    state.completion->error_code == error && !state.next &&
                    state.step == BasicStep::resume && state.frames.empty() &&
                    m.at_breakpoint() == stopped,
                "Native program completion and step lifecycle");
    };
    {
        auto s = start(path);
        auto& m = s.machine();
        keys(s, {"1", "STORE", "A", "EXE", "2", "STORE", "B", "EXE", "EXIT"});
        m.debug_basic_resume(true);
        m.key("F1");
        stop(s, "D", 0, 1);
        next(s, "D", 4, 2);
        next(s, "D", 8, 3, true);
        m.debug_basic_resume(true);
        s.run(15'000'000);
        check(m, BasicEndReason::completed, 1, {}, true);
        m.debug_basic_resume(false);
        s.run(15'000'000);
        check(m, BasicEndReason::completed, 1, {}, false);
        const auto saved = s.save_snapshot();
        s.load_snapshot(saved);
        require(!s.machine().debug_basic_inspection().completion,
                "Program completion is debug observation, not snapshot state");
    }
    {
        auto s = start(path);
        auto& m = s.machine();
        keys(s, {"1", "/", "0", "STORE", "A", "EXE", "9", "STORE", "B", "EXE", "EXIT"});
        m.debug_basic_resume(true);
        m.key("F1");
        stop(s, "D", 0, 1);
        m.debug_basic_step(BasicStep::over);
        s.run(15'000'000);
        check(m, BasicEndReason::error, 0, 3, true);
        require(m.debug_basic_inspection().completion->last.offset == 0, "Math error location");
    }
    {
        auto s = start(path);
        auto& m = s.machine();
        keys(s, {"1", "STORE", "A", "EXE", "SHIFT", "VARS", "F2", "F4", "EXE", "9", "STORE", "B",
                 "EXE", "EXIT", "EXIT", "EXIT"});
        m.debug_basic_resume(true);
        m.key("F1");
        stop(s, "D", 0, 1);
        next(s, "D", 4, 2);
        m.debug_basic_resume(true);
        s.run(15'000'000);
        check(m, BasicEndReason::stopped, 1, {}, true);
        require(m.debug_basic_inspection().completion->last.offset == 4, "Explicit Stop location");
    }
    {
        auto s = start(path);
        auto& m = s.machine();
        keys(s, {"1",     "STORE", "A",   "EXE",   "SHIFT", "VARS", "F1",  "F6", "F1",
                 "1",     "STORE", "B",   "SHIFT", "VARS",  "F1",   "F6",  "F2", "9",
                 "9",     "9",     "9",   "9",     "9",     "EXE",  "A",   "+",  "1",
                 "STORE", "A",     "EXE", "SHIFT", "VARS",  "F1",   "F6",  "F4", "EXE",
                 "9",     "STORE", "C",   "EXE",   "EXIT",  "EXIT", "EXIT"});
        m.debug_basic_resume(true);
        m.key("F1");
        stop(s, "D", 0, 1);
        m.debug_basic_resume(false);
        s.run(m.profile.model_ips / 3);
        require(!m.at_breakpoint() && !m.debug_basic_inspection().completion,
                "Long native loop is still active");
        m.key("AC/ON");
        s.run(m.profile.model_ips * 2);
        check(m, BasicEndReason::interrupted, 0, 1, false);
    }
}
} // namespace
int main(int argc, char** argv) {
    try {
        require(argc == 2, "Usage: emu98-native-basic-tests OWNED_ROM");
        main_transfer(argv[1]);
        arithmetic(argv[1]);
        token_functions(argv[1]);
        branch(argv[1], true);
        branch(argv[1], false);
        calls(argv[1]);
        loop(argv[1]);
        recursion(argv[1]);
        scalars(argv[1]);
        aggregate_values(argv[1]);
        lifecycle(argv[1]);
        std::cout << "PASS native BASIC arithmetic, relocated breakpoints, If true/false, "
                     "statement stepping, native calls, recursion, step over/out, loops, real "
                     "scalar edits, list and matrix cells, native array arithmetic and state "
                     "replacement and native completion\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
