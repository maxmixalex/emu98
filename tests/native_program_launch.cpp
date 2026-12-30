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
              !font.columns(0xce).empty() && font.columns(0xce) == font.columns(0xe647) &&
              font.columns(0xd0) == font.columns(0xe64f) &&
              font.columns(0x0e) == font.columns(0xe691) &&
              font.columns(0x8b) == font.columns(0xe5c2) &&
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
    s.launch_program("SUM", std::nullopt, std::array{1u, 3u, 5u},
                     {{1u, {"0"}}, {3u, {"5", true}}, {5u, {"S = 55"}}});
    s.run(100'000'000);
    const auto loop = s.machine().debug_basic_inspection();
    check(loop.location && loop.location->line == 3 && s.machine().at_breakpoint() &&
              s.machine().at_breakpoint() &&
              inspect_basic_scalars(s.machine()).at('I' - 'A').value == "5",
          "Skip entry and stop on the fifth loop iteration, including repeated probes");
    s.machine().debug_basic_step(BasicStep::resume);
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
    s.launch_program("SUM.py", source, std::array{1u, 2u, 3u},
                     {{1u, {"False"}}, {2u, {"x < 0"}}, {3u, {"y == 106"}}});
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
} // namespace
int main(int argc, char** argv) try {
    if (argc != 2)
        return 2;
    std::ifstream rom(argv[1], std::ios::binary);
    check(bool(rom), "Open the program launch test ROM");
    const std::vector<u8> image{std::istreambuf_iterator<char>(rom), {}};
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
