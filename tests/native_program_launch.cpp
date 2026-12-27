#include "emu98/program_source.hpp"
#include "emu98/program_font.hpp"
#include "emu98/session.hpp"
#include <algorithm>
#include <array>
#include <fstream>
#include <iostream>

using namespace emu98;
namespace {
void check(bool condition, const char* what) {
    if (!condition)
        throw Fault(what);
}
Session boot(const std::vector<u8>& image) {
    const bool giii =
        image.size() == giii_firmware_bytes || image.size() == giii_sh4a_research.flash_bytes;
    Session s(giii ? Machine::open_giii_research(image)
                   : Machine::open_image(image, false, NorProfile{}));
    s.run(giii ? 200'000'000 : 40'000'000);
    s.machine().key(giii ? "EXIT" : "MENU");
    s.run(giii ? 120'000'000 : 17'000'000);
    check(s.machine().supports_python() == giii, "Interpreter detection");
    const ProgramFont font(s.machine().flash_image());
    check(font.available() && font.columns('A').size() == 6 && font.columns('A')[1] == 0x7e &&
              font.columns(0xe501).size() == 6 && font.columns(0xe601).size() == 6 &&
              font.columns(0x7f53).size() == 6 && font.columns(0xe741).size() == 6 &&
              font.columns(0xf701).empty() && font.columns(' ') == std::vector<u8>(6, 0),
          "Standard and multibyte native character pages");
    check(!font.columns(0x99).empty() && font.columns(0x99) == font.columns('-') &&
              font.columns(0x87) != font.columns(0x99) && font.columns(0x89) == font.columns('+') &&
              font.columns(0xab) == font.columns('!') && font.columns(0xa8) == font.columns('^'),
          "ROM operator glyph aliases and distinct unary minus");
    check(!ProgramFont(s.machine().flash_image().first(0x10000)).available(),
          "Missing pages must not expose arbitrary bytes as a font");
    return s;
}
void basic(Session& s) {
    s.import_main_programs(
        std::array{make_basic_program("SUM", "0→S\nFor 1→I To 10\nS+I→S\nNext\nS◢"),
                   make_basic_program("ADD", "1→S\n2→S"), make_basic_program("SUM2", "3→S\n4→S")});
    const auto before = s.machine().cpu.cycles;
    bool rejected = false;
    try {
        s.launch_program("SUM", std::nullopt, std::array{99u});
    } catch (const Fault&) {
        rejected = true;
    }
    check(rejected && s.machine().cpu.cycles == before, "Invalid line preserves the guest");
    s.launch_program("SUM", std::nullopt, std::array{5u});
    s.run(100'000'000);
    auto b = s.machine().debug_basic_inspection();
    check(s.machine().at_breakpoint() && b.location && b.location->program == "SUM" &&
              b.location->line == 5 &&
              inspect_basic_scalars(s.machine()).at('S' - 'A').value == "55",
          "BASIC non-first program, run to line and inspect sum");
    s.stop_program(false);
    check(!s.machine().has_debug_stops(), "BASIC detached");
    s.machine().debug_basic_enable();
    for (const auto& program : s.machine().debug_basic_programs())
        if (program.name == "SUM")
            s.machine().debug_basic_break("SUM", program.statements.front().offset);
    s.run_selected_program("SUM2", BasicStep::into);
    b = s.machine().debug_basic_inspection();
    check(s.machine().at_breakpoint() && b.location && b.location->program == "SUM2" &&
              b.location->line == 1 && b.breakpoints.size() == 1 &&
              b.breakpoints.front().program == "SUM",
          "BASIC restart at entry, SUM2 distinct from SUM");
}
void python(Session& s) {
    constexpr std::string_view source = "x=53\ny=x*2\nprint(y)\n";
    s.import_storage(std::array{StorageFile{"SUM.py", {source.begin(), source.end()}},
                                StorageFile{"ADD.py", {'x', '=', '1', '\n'}},
                                StorageFile{"SUM2.py", {'x', '=', '2', '\n'}}});
    s.launch_program("SUM.py", source, std::array{3u});
    s.run(100'000'000);
    auto p = s.machine().debug_python_inspection();
    check(p.file == "SUM.py" && p.source == source && p.line == 3 && p.stopped &&
              std::ranges::any_of(p.variables,
                                  [](const auto& v) { return v.name == "y" && v.value == "106"; }),
          "Python non-first program, run to line and inspect value");
    s.stop_program(true);
    check(!s.machine().has_debug_stops(), "Python detached");
    s.machine().debug_python_enable();
    const auto before = s.machine().cpu.cycles;
    s.run_selected_program(std::nullopt, BasicStep::into);
    check(s.machine().cpu.cycles == before &&
              s.machine().debug_python_inspection().step == BasicStep::into,
          "Passive attachment never starts an arbitrary script");
    s.machine().debug_python_disable();
    s.machine().debug_python_enable("SUM2.py", "x=2\n");
    s.machine().debug_python_break(1);
    s.run_selected_program(std::nullopt, BasicStep::resume);
    p = s.machine().debug_python_inspection();
    check(p.file == "SUM2.py" && p.line == 1 && p.stopped && !p.completed,
          "Python restart at entry, SUM2.py distinct from SUM.py");
}
void cg_basic(Session& s) {
    // Start with an idle Run-Matrix snapshot and an empty program list.
    for (auto key :
         {"MENU", "B", "F3", "SIN", "EXE", "1", "+", "2", "EXE", "3", "+", "4", "EXIT"}) {
        s.machine().key(key);
        s.run(50'000'000);
    }
    const auto files = s.main_memory_files();
    check(files.size() == 1 && files.front().name == "D.g1m" &&
              open_basic_archive(files.front().data).at(0).source == "1+2\n3+4",
          "Read CG BASIC through the program editor's archive reader");
    s.launch_program("D", std::nullopt, std::array{2u});
    s.run(100'000'000);
    auto b = s.machine().debug_basic_inspection();
    check(s.machine().at_breakpoint() && b.location && b.location->program == "D" &&
              b.location->line == 2,
          "Launch CG BASIC at the requested source line");
    s.stop_program(false);
    s.machine().debug_basic_enable();
    s.run_selected_program("D", BasicStep::into);
    b = s.machine().debug_basic_inspection();
    check(s.machine().at_breakpoint() && b.location && b.location->program == "D" &&
              b.location->line == 1,
          "Restart CG BASIC at the first statement");
}
void cg_python(Session& s) {
    constexpr std::string_view source = "x=53\ny=x*2\nprint(y)\n";
    s.import_storage(std::array{StorageFile{"ADD.py", {'x', '=', '1', '\n'}},
                                StorageFile{"SUM.py", {source.begin(), source.end()}},
                                StorageFile{"SUM2.py", {'x', '=', '2', '\n'}}});
    const auto before = s.machine().cpu.cycles;
    bool rejected = false;
    try {
        s.launch_program("other/SUM.py", source);
    } catch (const Fault&) {
        rejected = true;
    }
    check(rejected && s.machine().cpu.cycles == before,
          "Nested script must not start a root namesake");
    s.launch_program("SUM.py", source, std::array{3u});
    s.run(100'000'000);
    auto p = s.machine().debug_python_inspection();
    const auto value = [&](std::string_view name, std::string_view expected) {
        return std::ranges::any_of(p.variables, [&](const auto& v) {
            return !v.local() && v.name == name && v.value == expected;
        });
    };
    check(s.machine().at_breakpoint() && p.stopped && p.file == "SUM.py" && p.source == source &&
              p.line == 3 && value("x", "53") && value("y", "106"),
          "CG Python file selection, source breakpoint and global variables");
    s.machine().debug_python_assign(false, "y", 71);
    p = s.machine().debug_python_inspection();
    check(value("y", "71"), "CG Python breakpoint edit");
    s.machine().debug_python_step(BasicStep::resume);
    s.run(100'000'000);
    p = s.machine().debug_python_inspection();
    check(p.completed && !p.error && !p.stopped && value("y", "71"),
          "CG Python completed with the edited variable");
    s.stop_program(true);
    check(!s.machine().has_debug_stops(), "CG Python detached");
}
std::vector<u8> read_file(const char* path) {
    std::ifstream in(path, std::ios::binary);
    check(bool(in), "Open the private ROM or idle state");
    return {std::istreambuf_iterator<char>(in), {}};
}
} // namespace
int main(int argc, char** argv) try {
    // Private inputs only. Never save modified machine state to either file.
    if (argc == 4) {
        const auto& profile = find_profile(argv[1]);
        check(profile.color_lcd, "Expected a CG model, full image and idle state");
        Session s(Machine::open_image(read_file(argv[2]), true, std::nullopt, profile.id));
        s.load_snapshot(read_file(argv[3]));
        if (!is_cg100_family(profile.id)) {
            auto copy = s.fork();
            cg_basic(copy);
        }
        if (profile.id == cg50.id || profile.id == cg50au.id || profile.id == graph90e.id ||
            is_cg100_family(profile.id)) {
            check(s.machine().supports_python(), "CG MicroPython interpreter detection");
            cg_python(s);
        }
        std::cout << "Native CG program launch verified for " << profile.id << ".\n";
        return 0;
    }
    if (argc != 2)
        return 2;
    const auto image = read_file(argv[1]);
    auto s = boot(image);
    if (s.machine().supports_python()) {
        auto t = s.fork();
        python(t);
    }
    basic(s);
    std::cout << "Native program launch and restart verified.\n";
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
