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
    require(file && file.tellg() == gii_sh4a.flash_bytes, "Expected complete owned SH4A ROM");
    std::vector<u8> bytes(gii_sh4a.flash_bytes);
    file.seekg(0);
    require(bool(file.read(reinterpret_cast<char*>(bytes.data()), bytes.size())), "Read ROM");
    Session s(std::make_unique<Machine>(bytes, false, NorProfile{}));
    s.run(25'000'000);
    keys(s, {"MENU", "B", "F3", "SIN", "EXE"}); // create D using PRGM's alpha entry
    return s;
}
BasicProgram program(Machine& m, std::string_view name) {
    const auto catalog = m.debug_basic_programs();
    const auto found = std::ranges::find(catalog, name, &BasicProgram::name);
    require(found != catalog.end(), "Native program missing");
    return *found;
}
void stop(Session& s, std::string_view name, u32 offset, u32 line, bool end = false) {
    s.run(15'000'000);
    const auto state = s.machine().debug_basic_inspection();
    require(state.enabled && s.machine().at_breakpoint() && state.location &&
                state.location->program == name && state.location->offset == offset &&
                state.location->line == line && state.location->end == end,
            "Wrong native BASIC statement-entry stop");
}
void next(Session& s, std::string_view name, u32 offset, u32 line, bool end = false) {
    const auto before = s.machine().cpu.cycles;
    s.machine().debug_basic_resume(true);
    stop(s, name, offset, line, end);
    require(s.machine().cpu.cycles > before, "Next must execute native instructions");
}
void bcd(Machine& m, char name, std::array<u8, 9> expected) {
    // The existing scalar classifier is conservative about record tails.
    // Verify the actual native decimal payload independently of that classifier.
    const auto vars = inspect_basic_scalars(m);
    require(vars.size() == 26, "Native scalar table not found");
    const auto actual = debug_read_array(m, vars[std::size_t(name - 'A')].address, expected.size());
    require(std::ranges::equal(actual, expected), "Original BASIC arithmetic result disagrees");
}
void arithmetic(const char* path) {
    auto s = start(path);
    auto& m = s.machine();
    keys(s, {"1", "2", "3", "4", "5", "STORE", "A", "EXE", "6", "7", "8", "9", "0",
             "STORE", "B", "EXE", "A", "+", "B", "STORE", "C", "EXE", "A", "+", "1",
             "STORE", "A", "EXE", "EXIT"});
    const auto source = program(m, "D");
    require(source.bytes == 28 && source.statements.size() == 4 &&
                source.statements[2].text == "A+B->C", "Native source decoding");
    const auto checkpoint = s.save_snapshot();
    (void)m.debug_basic_programs();
    require(s.save_snapshot() == checkpoint, "Program inspection modified guest state");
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
void branch(const char* path, bool condition) {
    auto s = start(path);
    auto& m = s.machine();
    keys(s, {"SHIFT", "VARS", "F1", "F1", condition ? "1" : "0", "EXE", "SHIFT", "VARS",
             "F1", "F2", "EXE", "8", "STORE", "A", "EXE", "SHIFT", "VARS", "F1", "F4",
             "EXE", "9", "STORE", "B", "EXE", "EXIT", "EXIT", "EXIT"});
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
} // namespace
int main(int argc, char** argv) {
    try {
        require(argc == 2, "Usage: emu98-native-basic-tests OWNED_ROM");
        arithmetic(argv[1]);
        branch(argv[1], true);
        branch(argv[1], false);
        std::cout << "PASS native BASIC arithmetic, relocated breakpoints, If true/false, "
                     "statement stepping and state replacement\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
