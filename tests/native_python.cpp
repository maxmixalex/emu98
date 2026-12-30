#include "emu98/session.hpp"
#include "emu98/msc_mount.hpp"
#include <algorithm>
#include <array>
#include <fstream>
#include <iostream>

using namespace emu98;
namespace {
void check(bool condition, const char* message) {
    if (!condition)
        throw Fault(message);
}
constexpr std::string_view script = R"(def add(a, b):
    temp = a * 10
    return temp + b
count = 5
message = "TEST"
for index in range(3):
    count = add(count, index)
    print(count)
table = {"a": [3, 4, 5]}
pair = (True, None)
num = 3.141592
big = -1999999999900000000000
result = 100 // (count - 5012)
print(result)
)";
PythonDebugInspection inspect(Session& s, u32 line) {
    s.run(50'000'000);
    auto state = s.machine().debug_python_inspection();
    if (!state.stopped || !s.machine().at_breakpoint() || state.line != line) {
        std::cerr << "Expected Python stop " << line << ", got " << state.line << " "
                  << state.exception << '\n';
        throw Fault("Python source location");
    }
    return state;
}
void variable(const PythonDebugInspection& state, std::string_view name, std::string_view expected,
              bool local = false) {
    for (const auto& var : state.variables) {
        if (var.name == name && var.local() == local && var.value == expected)
            return;
    }
    std::cerr << "Expected " << name << " = " << expected << '\n';
    throw Fault("Python value");
}
void debug(Session& s) {
    auto& m = s.machine();
    m.debug_python_enable("demo.PY", script);
    m.debug_python_break(7);
    m.debug_python_break(7);
    m.debug_python_break(13);
    m.key("F1");
    auto state = inspect(s, 7);
    check(state.breakpoints == std::vector<u32>({7, 13}), "Sorted unique line breakpoints");
    variable(state, "count", "5");
    variable(state, "index", "0");
    variable(state, "message", "'TEST'");
    m.debug_python_step(BasicStep::into);
    state = inspect(s, 2);
    check(state.frames.size() == 2 && state.frames.back().function == "add" &&
              state.frames.front().line == 7,
          "MicroPython function stack");
    variable(state, "a", "5", true);
    variable(state, "b", "0", true);
    m.debug_python_assign(true, "a", 6);
    m.debug_python_step(BasicStep::into);
    variable(inspect(s, 3), "temp", "60", true);
    m.debug_python_step(BasicStep::out);
    variable(inspect(s, 8), "count", "60");
    m.debug_python_step(BasicStep::resume);
    variable(inspect(s, 7), "index", "1");
    m.debug_python_step(BasicStep::over);
    variable(inspect(s, 8), "count", "601");
    m.debug_python_remove(7);
    m.debug_python_step(BasicStep::resume);
    state = inspect(s, 13);
    variable(state, "count", "6012");
    variable(state, "table", "{'a': [3, 4, 5]}");
    variable(state, "pair", "(True, None)");
    variable(state, "num", "3.141592");
    variable(state, "big", "-1999999999900000000000");
    m.debug_python_assign(false, "count", 5014);
    m.debug_python_step(BasicStep::into);
    variable(inspect(s, 14), "result", "50");
    m.debug_python_step(BasicStep::out);
    state = inspect(s, 14);
    check(state.completed && !state.error, "Normal return to firmware");
    bool refused = false;
    try {
        (void)s.storage_catalog();
    } catch (const UsbStorageNotReady&) {
        refused = true;
    }
    check(refused && m.at_breakpoint(), "Active Python stop blocks USB capture");
    m.debug_python_disable();
    check(!m.has_debug_stops() && !m.at_breakpoint(), "Disable detaches and clears Python stops");

    // No manual resume or RESET in between. Both catalog and first mount must
    // finish the interpreter return on their own isolated USB connection.
    const auto stopped = s.save_snapshot();
    const auto catalog = s.storage_catalog();
    check(std::ranges::any_of(catalog.entries,
                              [](const auto& file) { return file.name == "DEMO.py"; }),
          "Refresh after detaching Python");
    check(!s.read_giii_usb_volume().empty() && s.save_snapshot() == stopped,
          "First mount after Python leaves paused CPU and RAM untouched");
}
void error(Session& s) {
    auto& m = s.machine();
    m.debug_python_enable();
    m.debug_python_step(BasicStep::into);
    m.key("F1");
    check(inspect(s, 1).file == "DEMO.py", "Attach to user script, skip the shell");
    m.debug_python_step(BasicStep::resume);
    auto state = inspect(s, 13);
    check(state.completed && state.error && state.exception == "ZeroDivisionError",
          "Uncaught Python exception");
}
void prepare(Session& s, std::string_view source) {
    s.import_storage(std::array{StorageFile{"DEMO.py", {source.begin(), source.end()}}});
    s.machine().key("EXIT");
    s.run(120'000'000);
    s.machine().key("MENU");
    s.run(17'000'000);
    s.machine().key("H");
    s.run(42'000'000);
}
void modules(Session& s) {
    constexpr std::string_view entry =
        "from arith import twice\nq=21\nresult=twice(q)\nprint(result)\n";
    constexpr std::string_view lib =
        "import num\ndef twice(n):\n    mid=num.add(n,n)\n    return mid\n";
    constexpr std::string_view sub = "def add(a,b):\n    x=a+b\n    return x\n";
    s.import_storage(std::array{StorageFile{"main.py", {entry.begin(), entry.end()}},
                                StorageFile{"arith.py", {lib.begin(), lib.end()}},
                                StorageFile{"num.py", {sub.begin(), sub.end()}}});
    auto& original = s.machine();
    original.debug_python_enable("main.py", entry);
    original.debug_python_module("arith.py", lib);
    original.debug_python_module("num.py", sub);
    original.debug_python_break(3, "ARITH.PY");
    original.debug_python_break(2, "num.py");
    s.run_selected_program(std::nullopt, BasicStep::into);
    auto& m = s.machine();
    auto state = m.debug_python_inspection();
    check(state.file == "main.py" && state.line == 1 && state.breakpoints.empty(),
          "First instruction and file-specific breakpoints");
    m.debug_python_step(BasicStep::into);
    state = inspect(s, 1);
    check(state.file == "arith.py" && state.source == lib && state.frames.size() == 2 &&
              state.frames[0].file == "main.py" && state.frames[1].file == state.file &&
              state.breakpoints == std::vector<u32>{3},
          "Step into an imported module initializer");
    m.debug_python_step(BasicStep::over);
    state = inspect(s, 2);
    check(state.file == "arith.py", "Step over nested import");
    m.debug_python_step(BasicStep::resume);
    state = inspect(s, 3);
    check(state.file == "arith.py" && state.frames.back().function == "twice",
          "Module breakpoint in a function called from another script");
    variable(state, "n", "21", true);
    m.debug_python_step(BasicStep::into);
    state = inspect(s, 2);
    check(state.file == "num.py" && state.source == sub && state.frames.size() == 3 &&
              state.frames.back().function == "add" && state.breakpoints == std::vector<u32>{2},
          "Third script has its own line map");
    variable(state, "a", "21", true);
    const auto caller = m.debug_python_inspection(1);
    check(caller.file == "arith.py" && caller.line == 3 && caller.source == lib &&
              std::ranges::none_of(caller.variables, &PythonVariable::editable),
          "Caller source and variables while the callee is paused");
    variable(caller, "n", "21", true);
    variable(m.debug_python_inspection(2), "q", "21");
    m.debug_python_remove(2);
    m.debug_python_step(BasicStep::over);
    state = inspect(s, 3);
    variable(state, "x", "42", true);
    m.debug_python_step(BasicStep::out);
    state = inspect(s, 4);
    check(state.file == "arith.py" && state.source == lib, "Return to the intermediate script");
    variable(state, "mid", "42", true);
    m.debug_python_step(BasicStep::out);
    state = inspect(s, 4);
    check(state.file == "main.py" && state.source == entry && state.breakpoints.empty(),
          "Return to the entry script at the same line number");
    variable(state, "result", "42");
}
void closures(Session& s) {
    constexpr std::string_view code = R"(def outer(a):
    x,y=3,4
    def middle(w):
        def inner(b):
            nonlocal a
            a+=1
            val=x+b+a+y+w
            return val
        return inner
    return middle(10)
f=outer(4)
g=outer(14)
z=f(6)
t=g(2)
u=f(0)
print(z,t,u)
)";
    prepare(s, code);
    auto& m = s.machine();
    m.debug_python_enable("DEMO.py", code);
    m.debug_python_break(3);
    m.debug_python_break(6);
    m.debug_python_break(16);
    m.key("F1");
    auto state = inspect(s, 3);
    const auto expect = [&](std::string_view name, PythonScope scope, std::string_view owner,
                            std::string_view value) {
        const auto it = std::ranges::find(state.variables, name, &PythonVariable::name);
        check(it != state.variables.end() && it->scope == scope && it->owner == owner &&
                  it->type == "int" && it->value == value && it->editable,
              "Closure binding, declaring function and current value");
    };
    expect("a", PythonScope::cell, "outer", "4");
    expect("x", PythonScope::cell, "outer", "3");
    expect("y", PythonScope::cell, "outer", "4");
    m.debug_python_remove(3);
    m.debug_python_step(BasicStep::resume);
    state = inspect(s, 6);
    check(state.frames.size() == 2 && state.frames.back().function == "inner",
          "Captured names survive return from both defining frames");
    expect("a", PythonScope::closure, "outer", "4");
    expect("x", PythonScope::closure, "outer", "3");
    expect("y", PythonScope::closure, "outer", "4");
    expect("w", PythonScope::closure, "middle", "10");
    expect("b", PythonScope::parameter, "inner", "6");
    m.debug_python_assign(true, "a", 20);
    m.debug_python_step(BasicStep::into);
    state = inspect(s, 7);
    expect("a", PythonScope::closure, "outer", "21");
    m.debug_python_step(BasicStep::into);
    state = inspect(s, 8);
    expect("val", PythonScope::local, "inner", "44");
    m.debug_python_step(BasicStep::resume);
    state = inspect(s, 6);
    expect("a", PythonScope::closure, "outer", "14");
    m.debug_python_step(BasicStep::resume);
    state = inspect(s, 6);
    expect("a", PythonScope::closure, "outer", "21");
    m.debug_python_step(BasicStep::resume);
    state = inspect(s, 16);
    variable(state, "z", "44");
    variable(state, "t", "34");
    variable(state, "u", "39");
}
void same_instruction_loop(Session& s) {
    // A real back edge may re-enter the same IP, unlike an interrupt return.
    constexpr std::string_view code = "while True: pass\n";
    prepare(s, code);
    auto& m = s.machine();
    m.debug_python_enable("DEMO.py", code);
    m.debug_python_break(1);
    m.key("F1");
    const auto first = inspect(s, 1);
    check(first.frames.size() == 1, "Single-opcode loop frame");
    for (int i = 0; i < 2; ++i) {
        const auto before = m.cpu.cycles;
        m.debug_python_step(BasicStep::resume);
        const auto again = inspect(s, 1);
        check(m.cpu.cycles > before && again.frames.size() == 1 &&
                  again.frames.back().offset == first.frames.back().offset,
              "Re-enter the same bytecode through a loop");
    }
}
} // namespace
int main(int argc, char** argv) try {
    check(argc == 2, "Expected an owned GIII firmware");
    std::ifstream file(argv[1], std::ios::binary);
    check(bool(file), "Open GIII firmware");
    std::vector<u8> firmware(std::istreambuf_iterator<char>(file), {});
    Session s(Machine::open_giii_research(firmware));
    s.run(200'000'000);
    s.machine().key("EXIT");
    s.run(120'000'000);
    auto loop = s.fork();
    auto nested = s.fork();
    auto package = s.fork();
    prepare(s, script);
    auto second = s.fork();
    {
        auto conditional = s.fork();
        auto& m = conditional.machine();
        m.debug_python_enable("DEMO.py", script);
        m.debug_python_break(2, {}, {"a == 50 and b == 1 and message == 'TEST'"});
        m.debug_python_break(7, {}, {"3", true});
        m.key("F1");
        auto state = inspect(conditional, 2);
        variable(state, "b", "1", true);
        check(!state.conditions.at(2).failed(m.cpu.cycles), "Evaluate locals and globals");
        m.debug_python_step(BasicStep::resume);
        state = inspect(conditional, 7);
        variable(state, "index", "2");
        m.debug_python_remove(7);
        check(!m.debug_python_inspection().conditions.contains(7), "Clear hit count with marker");
    }
    debug(s);
    error(second);
    same_instruction_loop(loop);
    closures(nested);
    modules(package);
    std::cout << "Native Python debugger passed\n";
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
