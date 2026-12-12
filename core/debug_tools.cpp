#include "emu98/debug_tools.hpp"
#include "emu98/session.hpp"

#include <algorithm>
#include <charconv>
#include <limits>
#include <sstream>

namespace emu98 {
namespace {
constexpr std::size_t trace_limit = 4096;
constexpr std::size_t array_limit = 4 * 1024 * 1024;
template <class T> void append_trace(std::deque<T>& buffer, T item, u64& dropped) {
    if (buffer.size() == trace_limit) {
        buffer.pop_front();
        ++dropped;
    }
    buffer.push_back(item);
}
u64 number(std::string_view text, int base) {
    if (base == 16 && text.starts_with("0x"))
        text.remove_prefix(2);
    u64 value = 0;
    const auto result = std::from_chars(text.data(), text.data() + text.size(), value, base);
    if (text.empty() || result.ec != std::errc{} || result.ptr != text.data() + text.size())
        throw Fault("Invalid numeric test argument");
    return value;
}
u32 hex_number(std::string_view text) {
    const auto value = number(text, 16);
    if (value > std::numeric_limits<u32>::max())
        throw Fault("Test argument exceeds 32 bits");
    return u32(value);
}
std::vector<u8> hex_bytes(std::string_view text) {
    if (text.empty() || text.size() % 2 || text.size() > 8192)
        throw Fault("Expected 1..4096 hexadecimal bytes");
    std::vector<u8> bytes;
    for (std::size_t i = 0; i < text.size(); i += 2)
        bytes.push_back(u8(number(text.substr(i, 2), 16)));
    return bytes;
}
u32 register_value(const CpuState& cpu, std::string_view name) {
    if (name == "PC")
        return cpu.pc;
    if (name == "PR")
        return cpu.pr;
    if (name == "SR")
        return cpu.sr;
    if (name == "GBR")
        return cpu.gbr;
    if (name == "VBR")
        return cpu.vbr;
    if (name == "SPC")
        return cpu.spc;
    if (name == "SSR")
        return cpu.ssr;
    if (name == "MACH")
        return cpu.mach;
    if (name == "MACL")
        return cpu.macl;
    if (name.starts_with('R')) {
        const auto index = number(name.substr(1), 10);
        if (index < cpu.r.size())
            return cpu.r[std::size_t(index)];
    }
    throw Fault("Unknown test register");
}
} // namespace

HardwareInspection Machine::inspect_hardware() const {
    HardwareInspection result{};
    const auto add_timer = [&](const Timer& timer, bool extended, unsigned index) {
        const auto divisor = timer_divisor(timer, extended);
        result.timers.push_back({std::string(extended ? "ETMU" : "TMU") + std::to_string(index),
                                 timer.reload, timer.value(cpu.cycles, divisor), timer.control,
                                 divisor, timer.deadline, timer.active, timer.configured});
    };
    for (unsigned i = 0; i < tmu_.size(); ++i)
        add_timer(tmu_[i], false, i);
    const auto extended_count =
        profile.architecture == CpuArchitecture::sh3 ? 1u : unsigned(etmu_.size());
    for (unsigned i = 0; i < extended_count; ++i)
        add_timer(etmu_[i], true, i);
    // These are cached register values, not simulated bus reads. Registers with
    // read-to-clear side effects and peripheral FIFO reads are never performed.
    for (const auto& [address, value] : regs_)
        result.latched_ports.push_back({address, value});
    for (const auto& [address, count] : unknown_)
        result.unknown_ports.emplace_back(address, count);
    for (const auto& irq : pending_)
        result.pending_interrupts.emplace_back(irq.event, irq.level);
    result.rtc_control1 = rtc1_;
    result.rtc_control2 = rtc2_;
    result.rtc_deadline = rtc_next_;
    result.mmu_enabled = mmu_.enabled();
    result.adc_pending = adc_sw_ || adc_armed_;
    result.usb_attached = usb_ && usb_->attached();
    result.usb_ready = usb_ && usb_->ready();
    result.serial_attached = serial_attached();
    result.serial_baud = serial_->baud();
    result.serial_incoming = serial_->incoming();
    result.serial_outgoing = serial_->outgoing();
    result.lcd_writes = lcd_writes;
    return result;
}
DebugTrace Machine::inspect_trace() const {
    return {trace_instructions_,
            trace_ports_,
            trace_instructions_dropped_,
            trace_ports_dropped_,
            {instruction_trace_.begin(), instruction_trace_.end()},
            {port_trace_.begin(), port_trace_.end()}};
}
void Machine::configure_trace(bool instructions, bool ports) {
    trace_instructions_ = instructions;
    trace_ports_ = ports;
    trace_pc_.reset();
}
void Machine::clear_trace() noexcept {
    instruction_trace_.clear();
    port_trace_.clear();
    trace_instructions_dropped_ = trace_ports_dropped_ = 0;
}
void Machine::record_instruction(u32 pc, u16 opcode) {
    append_trace(instruction_trace_, InstructionTrace{cpu.cycles, pc, opcode},
                 trace_instructions_dropped_);
}
void Machine::record_port(u32 address, unsigned width, u32 value, bool write) {
    if (trace_ports_ && trace_pc_)
        append_trace(port_trace_, PortTrace{cpu.cycles, *trace_pc_, address, value, width, write},
                     trace_ports_dropped_);
}

void Machine::debug_write_array(u32 address, std::span<const u8> bytes) {
    if (bytes.empty() || bytes.size() > 4096 || u64(address) + bytes.size() > (u64{1} << 32))
        throw Fault("RAM edits require 1..4096 bytes without address wrap");
    // Preflight the complete range; never send debugger writes to NOR or MMIO.
    for (std::size_t i = 0; i < bytes.size(); ++i)
        if (!memory_.read_ram(address + u32(i), 1))
            throw Fault("RAM edit refused: address is not writable mapped RAM");
    for (std::size_t i = 0; i < bytes.size(); ++i)
        (void)memory_.write_ram(address + u32(i), 1, bytes[i]);
}

std::vector<u8> debug_read_array(const Machine& machine, u32 address, std::size_t count) {
    if (!count || count > array_limit || u64(address) + count > (u64{1} << 32))
        throw Fault("Debug memory range exceeds 4 MiB or wraps the address space");
    std::vector<u8> bytes;
    bytes.reserve(count);
    for (std::size_t i = 0; i < count; ++i)
        bytes.push_back(u8(machine.peek(address + u32(i), 1)));
    return bytes;
}
std::vector<u32> debug_search_array(const Machine& machine, u32 address, std::size_t count,
                                    std::span<const u8> pattern, std::size_t limit) {
    if (pattern.empty() || pattern.size() > 4096 || !limit || limit > 4096)
        throw Fault("Invalid debug search pattern or result limit");
    const auto bytes = debug_read_array(machine, address, count);
    std::vector<u32> matches;
    auto begin = bytes.begin();
    while (begin != bytes.end() && matches.size() < limit) {
        const auto found = std::search(begin, bytes.end(), pattern.begin(), pattern.end());
        if (found == bytes.end())
            break;
        matches.push_back(address + u32(found - bytes.begin()));
        begin = found + 1;
    }
    return matches;
}
std::vector<StackWord> debug_stack(const Machine& machine, unsigned words) {
    if (!words || words > 256)
        throw Fault("Invalid stack inspection size");
    std::vector<StackWord> result;
    const auto sp = machine.cpu.r[15];
    for (unsigned i = 0; i < words; ++i) {
        if (u64(sp) + u64(i) * 4 + 4 > (u64{1} << 32))
            break;
        const auto address = sp + i * 4;
        try {
            result.push_back({address, machine.peek(address, 4)});
        } catch (const Fault&) {
            break;
        }
    }
    return result;
}

DebugTestResult run_debug_test(const Session& session, std::string_view script,
                               const std::function<bool()>& cancelled) {
    DebugTestResult result;
    try {
        if (script.empty() || script.size() > 65536)
            throw Fault("Test script must contain 1..65536 bytes");
        if (session.machine().serial_attached() ||
            (session.machine().usb() && session.machine().usb()->attached()))
            throw Fault("Disconnect communication links before running an isolated test");
        auto isolated = session.fork();
        auto& machine = isolated.machine();
        std::istringstream input{std::string(script)};
        std::string line;
        u64 total = 0;
        const auto check_cancelled = [&] {
            if (cancelled && cancelled()) {
                result.cancelled = true;
                throw Fault("Test cancelled");
            }
        };
        while (std::getline(input, line)) {
            ++result.line;
            check_cancelled();
            std::istringstream command(line);
            std::string op, a, b, extra;
            if (!(command >> op) || op.starts_with('#'))
                continue;
            if (++result.commands > 1024)
                throw Fault("Test command limit exceeded");
            if (!(command >> a))
                throw Fault("Missing test command argument");
            if (op == "run") {
                if (command >> extra)
                    throw Fault("run takes one cycle count");
                auto cycles = number(a, 10);
                if (!cycles || cycles > 200'000'000 - total)
                    throw Fault("Test cycle budget exceeded (200 million)");
                total += cycles;
                while (cycles) {
                    check_cancelled();
                    const auto chunk = std::min<u64>(cycles, 100'000);
                    isolated.run(chunk);
                    cycles -= chunk;
                }
            } else if (op == "tap" || op == "down" || op == "up") {
                if (command >> extra)
                    throw Fault("Key command takes one key name");
                machine.key(a, op);
            } else if (op == "assert-lcd") {
                if (command >> extra || sha256(machine.visible_lcd()) != a)
                    throw Fault("LCD SHA-256 assertion failed");
                ++result.assertions;
            } else if (op == "assert-reg" || op == "assert-mem") {
                if (!(command >> b) || (command >> extra))
                    throw Fault("Assertion takes two arguments");
                if (op == "assert-reg") {
                    if (register_value(machine.cpu, a) != hex_number(b))
                        throw Fault("Register assertion failed: " + a);
                } else {
                    const auto expected = hex_bytes(b);
                    if (debug_read_array(machine, hex_number(a), expected.size()) != expected)
                        throw Fault("Memory assertion failed: " + a);
                }
                ++result.assertions;
            } else
                throw Fault("Unknown test command: " + op);
        }
        if (!result.assertions)
            throw Fault("Test must contain at least one assertion");
        result.passed = true;
        result.message = "All assertions passed";
    } catch (const std::exception& error) {
        result.message = error.what();
    }
    return result;
}
} // namespace emu98
