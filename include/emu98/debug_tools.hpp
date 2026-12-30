#pragma once
#include "emu98/types.hpp"
#include "emu98/cpu_state.hpp"

#include <functional>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace emu98 {
class Machine;
class Session;

// Debugger observations are owned copies, never reads of device FIFOs or IRQ flags.
struct TimerInspection {
    std::string name;
    u32 reload, counter, control;
    u64 clock_cycles, clock_ticks, deadline;
    bool enabled, configured;
};
struct PortInspection {
    u32 address, value;
};
struct HardwareInspection {
    std::vector<TimerInspection> timers;
    std::vector<PortInspection> latched_ports;
    std::vector<std::pair<u32, u64>> unknown_ports;
    std::vector<std::pair<u32, u32>> pending_interrupts;
    u32 rtc_control1, rtc_control2;
    u64 rtc_deadline;
    bool mmu_enabled, adc_pending, usb_attached, usb_ready, serial_attached;
    u32 serial_baud;
    u64 serial_incoming, serial_outgoing, lcd_writes;
};
struct InstructionTrace {
    u64 cycle;
    u32 pc;
    u16 opcode;
    bool delay_slot = false, completed = false;
    u32 exception = 0;
    std::optional<u16> extension{};
};
// Synchronous exception. pc is the faulting fetch or instruction, while
// spc is the architectural resume address (e.g. branch PC or post-TRAPA).
struct ExceptionTrace {
    u64 cycle;
    u32 pc, spc, code;
    bool fetched, delay_slot;
    std::optional<u32> fault_address;
};
struct PortTrace {
    u64 cycle;
    u32 pc, address, value;
    unsigned width;
    bool write;
};
enum class CallFrameKind : u8 { call, interrupt, exception };
struct DebugCallFrame {
    u32 site, target, return_pc, sp;
    CallFrameKind kind;
};
// Observed call stack from the point capture was enabled, not a guessed ABI unwind.
struct CallStackInspection {
    bool enabled;
    u64 discontinuities, dropped;
    std::vector<DebugCallFrame> frames;
    std::optional<u64> paused_at;
};
struct DebugTrace {
    bool instructions_enabled = false, ports_enabled = false;
    u64 instructions_dropped = 0, ports_dropped = 0;
    std::vector<InstructionTrace> instructions;
    std::vector<PortTrace> ports;
    u64 exceptions_dropped = 0;
    std::vector<ExceptionTrace> exceptions;
};

// Raw mapped array memory only; no translation or MMIO side effects.
std::vector<u8> debug_read_array(const Machine& machine, u32 address, std::size_t count);
std::vector<u32> debug_search_array(const Machine& machine, u32 address, std::size_t count,
                                    std::span<const u8> pattern, std::size_t limit = 256);
struct DebugSymbol {
    std::string name;
    u32 address;
    unsigned width = 4;
};
// GNU nm -n output, or NAME HEX_ADDRESS WIDTH (1/2/4 bytes).
std::vector<DebugSymbol> parse_debug_symbols(std::string_view text);
struct BasicComplex {
    std::string real, imaginary;
    bool operator==(const BasicComplex&) const = default;
};
struct BasicScalar {
    char name;
    u32 address;
    bool initialized;
    std::optional<std::string> value; // Real-only, for existing clients.
    std::optional<BasicComplex> complex;
};
// Recognize native OS 2.xx scalar storage via two independent literal-pool
// structures, then decode only validated real or complex BCD records. No ROM hash gate.
std::vector<BasicScalar> inspect_basic_scalars(const Machine& machine);
// Change only the decimal payload of a validated, initialized real record.
void edit_basic_scalar(Machine& machine, char name, std::string_view decimal);
// Edit both components of an existing validated complex record atomically.
void edit_basic_complex(Machine& machine, char name, std::string_view real,
                        std::string_view imaginary);
// Native main-memory arrays. IDs are stable native object names, not RAM addresses.
// A list has one column; list_file is 1..6, or zero for a matrix.
struct BasicArrayInfo {
    std::string id;
    u32 list_file, rows, columns;
    bool complex_storage;
    bool operator==(const BasicArrayInfo&) const = default;
};
struct BasicArrayCell {
    std::optional<std::string> real, imaginary;
    bool operator==(const BasicArrayCell&) const = default;
};
struct BasicArray {
    BasicArrayInfo info;
    std::vector<BasicArrayCell> cells; // Row-major, including real cells in complex arrays.
    bool operator==(const BasicArray&) const = default;
};
// Read-only recognized native string record. Display text escapes unknown
// bytes; hex preserves the exact stored bytes (including literal quotes).
struct BasicString {
    u32 number, bytes;
    std::string value, hex;
    bool operator==(const BasicString&) const = default;
};
// Original OS statement entry, not a second BASIC interpreter. Offsets refer
// to the native token stream; unknown tokens are displayed losslessly as hex.
struct BasicStatement {
    u32 offset, line;
    std::string text;
    bool breakable;
};
struct BasicProgram {
    std::string name, digest;
    u32 address, bytes;
    std::vector<BasicStatement> statements;
};
struct BasicLocation {
    std::string program;
    u32 offset, line;
    bool end;
};
// Interpreter conditions are debugger state. Evaluation reads the innermost
// guest frame or the calculator's real BASIC scalars without running guest code.
struct SourceCondition {
    std::string expression;
    bool hit_count = false;
    bool valid() const;
    bool matches(const Machine& machine, bool python) const;
    bool failed(u64 cycle) const {
        return error_cycle_ == cycle;
    }
    bool operator==(const SourceCondition& other) const {
        return expression == other.expression && hit_count == other.hit_count;
    }
    SourceCondition() = default;
    SourceCondition(std::string text, bool count = false)
        : expression(std::move(text)), hit_count(count) {}

  private:
    mutable u64 hits_ = 0;
    mutable std::optional<u64> last_cycle_, error_cycle_;
    mutable bool matched_ = false;
};
using SourceConditions = std::map<u32, SourceCondition>;
struct BasicBreakpoint {
    std::string program, digest;
    u32 offset;
    SourceCondition condition{};
    bool operator==(const BasicBreakpoint&) const = default;
};
enum class BasicStep : u8 { resume, into, over, out };
std::string_view basic_step_name(BasicStep step) noexcept;
struct BasicFrame {
    std::string program;
    u32 offset, line; // Saved caller cursor, or current statement in the top frame.
};
enum class BasicEndReason : u8 { completed, stopped, interrupted, error, unknown };
std::string_view basic_end_reason_name(BasicEndReason reason) noexcept;
struct BasicCompletion {
    BasicEndReason reason;
    std::string program;
    BasicLocation last;
    u32 return_code;
    std::optional<u32> error_code;
};
struct BasicDebugInspection {
    bool enabled, next;
    std::optional<BasicLocation> location;
    std::vector<BasicBreakpoint> breakpoints;
    BasicStep step;
    std::vector<BasicFrame> frames; // Oldest first; empty if native frames cannot be validated.
    bool lifecycle_supported;
    std::optional<BasicCompletion> completion;
    // Last validated entry during the current invocation; not a live stop.
    std::optional<BasicLocation> pending_statement;
};

// Locations and values read from the calculator's own MicroPython runtime.
// The frames are ordered from outermost to innermost, lines are one-based.
struct PythonFrame {
    std::string function;
    u32 line = 0, offset = 0;
    u8 opcode = 0;
    std::string file;
};
enum class PythonScope : u8 { global, parameter, local, cell, closure };
struct PythonVariable {
    std::string name, type, value;
    PythonScope scope = PythonScope::global;
    // For a captured cell this identifies its defining function, even
    // after control has returned and that frame is off the call stack.
    std::string owner;
    bool editable = false;
    bool local() const {
        return scope != PythonScope::global;
    }
};
struct PythonScript {
    std::string file, source;
    std::vector<u32> breakpoints;
    SourceConditions conditions{};
};
// The inherited fields describe the displayed frame. The remaining scripts
// retain independent source maps and line breakpoints, even before import.
struct PythonDebugInspection : PythonScript {
    bool enabled = false, stopped = false, completed = false, error = false;
    u32 line = 0;
    BasicStep step = BasicStep::resume;
    std::vector<PythonScript> modules;
    std::vector<PythonFrame> frames;
    std::vector<PythonVariable> variables;
    std::string exception;
};

// Conditions compare a CPU register or raw mapped array value before execution.
// A zero memory_width denotes a register. Configuration is not guest state.
struct ConditionalBreakpoint {
    u32 address, memory_address, mask, value;
    unsigned memory_width;
    std::string register_name;
    bool equal;
    bool operator==(const ConditionalBreakpoint&) const = default;
};
std::string describe_breakpoint_condition(const ConditionalBreakpoint& condition);
// Debugger configuration, not serialized as guest state. Register targets
// refer to the active R0..R15; memory targets refer to physical RAM.
struct DebugFreeze {
    std::string target;
    u32 value, address;
    unsigned memory_width, register_index;
};
struct EditablePort {
    u32 address, value;
    unsigned width;
    std::string name;
    // Optional pin readback, distinct from the output latch used by the editor.
    std::optional<u32> pins{};
};
struct StackWord {
    u32 address, value;
};
std::vector<StackWord> debug_stack(const Machine& machine, unsigned words = 32);
// The e98 BASIC compiler drives this API lazily. A conditional branch
// after a WAIT must inspect the isolated machine at that point in time.
struct TestStep {
    enum class Op : u8 { run, tap, down, up, hold, wait, reg, memory, lcd };
    Op op;
    unsigned line;
    u64 amount = 0;
    std::vector<std::string> operands{};
};
using NextTestStep = std::function<std::optional<TestStep>(const Machine&)>;
struct DebugTestResult {
    bool passed = false, cancelled = false;
    unsigned commands = 0, assertions = 0, line = 0;
    std::string message, expected, actual;
};
DebugTestResult run_debug_test(Session isolated, const NextTestStep& next,
                               const std::function<bool()>& cancelled = {});
} // namespace emu98
