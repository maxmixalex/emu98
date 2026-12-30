#include "emu98/debug_tools.hpp"
#include "emu98/session.hpp"
#include "basic_decimal.hpp"
#include "source_condition.hpp"

#include <algorithm>
#include <charconv>
#include <limits>
#include <sstream>
#include <set>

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
u32 condition_number(std::string_view token) {
    const bool hex = token.starts_with("0x") || token.starts_with("0X");
    if (hex)
        token.remove_prefix(2);
    if (token.starts_with("0x") || token.starts_with("0X"))
        throw Fault("Invalid numeric breakpoint argument");
    const auto value = number(token, hex ? 16 : 10);
    if (value > std::numeric_limits<u32>::max())
        throw Fault("Breakpoint condition exceeds 32 bits");
    return u32(value);
}
u32 condition_mask(unsigned width) {
    return width == 1 ? 0xffu : width == 2 ? 0xffffu : 0xffffffffu;
}
} // namespace
bool SourceCondition::valid() const {
    if (expression.empty())
        return true;
    if (hit_count) {
        u64 count = 0;
        const auto end = expression.data() + expression.size();
        const auto n = std::from_chars(expression.data(), end, count);
        return n.ec == std::errc{} && n.ptr == end && count > 0;
    }
    try {
        source_condition::Parser(expression, nullptr).evaluate();
        return true;
    } catch (const source_condition::Invalid&) {
        return false;
    }
}
bool SourceCondition::matches(const Machine& machine, bool python) const {
    if (expression.empty())
        return true;
    // The run loop and UI may both probe a stopped instruction.
    if (last_cycle_ == machine.cpu.cycles)
        return matched_;
    last_cycle_ = machine.cpu.cycles;
    error_cycle_.reset();
    if (hit_count) {
        u64 target = 0;
        std::from_chars(expression.data(), expression.data() + expression.size(), target);
        matched_ = ++hits_ == target;
        return matched_;
    }
    source_condition::Variables values;
    try {
        if (python) {
            const auto variables = machine.python_variables();
            // Locals and closure cells precede globals in the interpreter frame.
            for (const auto& var : variables)
                values.try_emplace(var.name, var.value);
            matched_ = source_condition::Parser(expression, &values).evaluate();
        } else {
            const auto scalars = inspect_basic_scalars(machine);
            for (const auto& scalar : scalars)
                if (scalar.value)
                    values.emplace(std::string_view(&scalar.name, 1), *scalar.value);
            matched_ = source_condition::Parser(expression, &values).evaluate();
        }
    } catch (const source_condition::Invalid&) {
        // A missing binding or unsupported value should be visible to the user.
        error_cycle_ = last_cycle_;
        matched_ = true;
    }
    return matched_;
}

std::string describe_breakpoint_condition(const ConditionalBreakpoint& condition) {
    std::ostringstream out;
    if (condition.memory_width)
        out << 'M' << condition.memory_width * 8 << "@0x" << std::hex << condition.memory_address;
    else
        out << condition.register_name;
    if (condition.mask != condition_mask(condition.memory_width))
        out << " & 0x" << std::hex << condition.mask;
    out << (condition.equal ? " == 0x" : " != 0x") << std::hex << condition.value;
    return out.str();
}

void Machine::add_conditional_breakpoint(u32 address, std::string_view expression) {
    if ((address & 1u) || expression.empty() || expression.size() > 160)
        throw Fault("Invalid conditional breakpoint address or expression length");
    std::istringstream in{std::string(expression)};
    std::string operand, op, mask, value, extra;
    if (!(in >> operand >> op))
        throw Fault(
            "Expected REGISTER or M8/M16/M32@ADDRESS, optional & MASK, then == or != VALUE");
    ConditionalBreakpoint condition{address, 0, 0xffffffffu, 0, 0, {}, true};
    if (operand.starts_with("M8@") || operand.starts_with("M16@") || operand.starts_with("M32@")) {
        condition.memory_width = operand.starts_with("M8@")    ? 1u
                                 : operand.starts_with("M16@") ? 2u
                                                               : 4u;
        condition.memory_address = condition_number(operand.substr(operand.find('@') + 1));
        if (condition.memory_address % condition.memory_width ||
            !memory_.peek(condition.memory_address, condition.memory_width))
            throw Fault("Breakpoint memory must be aligned and mapped array memory");
        condition.mask = condition_mask(condition.memory_width);
    } else {
        (void)register_value(cpu, operand);
        condition.register_name = std::move(operand);
    }
    if (op == "&") {
        if (!(in >> mask >> op))
            throw Fault("Expected a mask and comparison operator");
        condition.mask = condition_number(mask);
    }
    if ((op != "==" && op != "!=") || !(in >> value) || (in >> extra))
        throw Fault("Expected == or != followed by a number");
    condition.equal = op == "==";
    condition.value = condition_number(value);
    if (!condition.mask || (condition.mask & ~condition_mask(condition.memory_width)) ||
        (condition.value & ~condition.mask))
        throw Fault("Breakpoint mask or value exceeds the selected bits");
    const auto it = std::ranges::lower_bound(conditional_breakpoints_, address, {},
                                             &ConditionalBreakpoint::address);
    if (it != conditional_breakpoints_.end() && it->address == address) {
        *it = std::move(condition);
        return;
    }
    if (conditional_breakpoints_.size() >= 256)
        throw Fault("Conditional breakpoint limit reached (256)");
    conditional_breakpoints_.insert(it, std::move(condition));
}

void Machine::remove_conditional_breakpoint(u32 address) {
    const auto it = std::ranges::lower_bound(conditional_breakpoints_, address, {},
                                             &ConditionalBreakpoint::address);
    if (it != conditional_breakpoints_.end() && it->address == address)
        conditional_breakpoints_.erase(it);
}

bool Machine::conditional_breakpoint_hit() const {
    const auto it = std::ranges::lower_bound(conditional_breakpoints_, cpu.pc, {},
                                             &ConditionalBreakpoint::address);
    if (it == conditional_breakpoints_.end() || it->address != cpu.pc)
        return false;
    const auto value = it->memory_width
                           ? memory_.peek(it->memory_address, it->memory_width)
                           : std::optional<u32>(register_value(cpu, it->register_name));
    return value && (((*value & it->mask) == it->value) == it->equal);
}

HardwareInspection Machine::inspect_hardware() const {
    HardwareInspection result{};
    const auto add_timer = [&](const Timer& timer, bool extended, unsigned index) {
        const auto clock = timer_clock(timer, extended);
        result.timers.push_back({std::string(extended ? "ETMU" : "TMU") + std::to_string(index),
                                 timer.reload, timer.value(cpu.cycles, clock), timer.control,
                                 clock.cycles, clock.ticks, timer.deadline, timer.active,
                                 timer.configured});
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
            {port_trace_.begin(), port_trace_.end()},
            trace_exceptions_dropped_,
            {exception_trace_.begin(), exception_trace_.end()}};
}
void Machine::configure_trace(bool instructions, bool ports) {
    trace_instructions_ = instructions;
    trace_ports_ = ports;
    trace_pc_.reset();
}
void Machine::clear_trace() noexcept {
    exception_trace_.clear();
    trace_exceptions_dropped_ = 0;
    clear_instruction_trace();
    clear_port_trace();
}
void Machine::clear_instruction_trace() noexcept {
    instruction_trace_.clear();
    trace_instructions_dropped_ = 0;
}
void Machine::clear_port_trace() noexcept {
    port_trace_.clear();
    trace_ports_dropped_ = 0;
}
void Machine::configure_call_stack(bool enabled) {
    if (enabled == trace_calls_)
        return;
    if (enabled)
        clear_call_stack();
    else
        calls_paused_at_ = cpu.cycles;
    trace_calls_ = enabled;
}
void Machine::clear_call_stack() noexcept {
    calls_paused_at_.reset();
    call_frames_.clear();
    call_discontinuities_ = call_dropped_ = 0;
}
CallStackInspection Machine::inspect_call_stack() const {
    return {trace_calls_,
            call_discontinuities_,
            call_dropped_,
            {call_frames_.begin(), call_frames_.end()},
            calls_paused_at_};
}
void Machine::push_call_frame(DebugCallFrame frame) {
    constexpr std::size_t limit = 256;
    if (call_frames_.size() == limit) {
        call_frames_.pop_front();
        ++call_dropped_;
    }
    call_frames_.push_back(frame);
}
void Machine::record_call_transition(u32 at, u32 sp, std::optional<u16> opcode, u64 exceptions) {
    // A fetch or delay-slot fault must not fabricate a successful call/return.
    if (cpu.exceptions != exceptions) {
        if (cpu.last_exception == 0x20 ||
            (profile.architecture == CpuArchitecture::sh4a && cpu.last_exception == 0x140)) {
            call_frames_.clear();
            ++call_discontinuities_;
            return;
        }
        push_call_frame({cpu.spc, cpu.pc, cpu.spc, cpu.sgr, CallFrameKind::exception});
        return;
    }
    if (!opcode)
        return;
    const auto op = *opcode;
    if ((op & 0xf000u) == 0xb000u || (op & 0xf0ffu) == 0x0003u || (op & 0xf0ffu) == 0x400bu) {
        push_call_frame({at, cpu.pc, at + 4, sp, CallFrameKind::call});
    } else if (op == 0x000bu || op == 0x002bu) {
        const auto matches = [&](const DebugCallFrame& frame) {
            const bool call = frame.kind == CallFrameKind::call;
            return call == (op == 0x000bu) && frame.return_pc == cpu.pc;
        };
        if (call_frames_.empty()) {
            // Capture can start in the middle of a function or interrupt.
            ++call_discontinuities_;
        } else if (matches(call_frames_.back())) {
            call_frames_.pop_back();
        } else {
            // An unusual return (e.g. setjmp/longjmp or an edited PC) breaks
            // exact tracking. Recover an observed ancestor when possible.
            const auto found = std::find_if(call_frames_.rbegin(), call_frames_.rend(), matches);
            ++call_discontinuities_;
            if (found == call_frames_.rend())
                call_frames_.clear();
            else
                call_frames_.erase(std::prev(found.base()), call_frames_.end());
        }
    }
}
// Stop on a fetchable instruction, not on the attempt that enters
// the refill handler. Never read the bus or change the replacement way.
// Other faults remain debuggable at their original PC.
bool Machine::instruction_refill_pending() const {
    if (!mmu_.translates(cpu.pc) || (cpu.pc & 1) || (!(cpu.sr & MD) && cpu.pc >= 0x80000000u))
        return false;
    try {
        if (profile.architecture == CpuArchitecture::sh3) {
            u32 replacement = 0;
            sh3_lookup(cpu.pc, false, replacement);
        } else {
            auto probe = mmu_;
            probe.translate(cpu.pc, false, (cpu.sr & MD) != 0, reg(0xff000000), reg(0xff000010));
        }
    } catch (const MmuFault& fault) {
        return fault.code == 0x40;
    }
    return false;
}
void Machine::finish_instruction_trace(unsigned fetched,
                                       const std::optional<ExceptionTrace>& fault) {
    if (fault)
        append_trace(exception_trace_, *fault, trace_exceptions_dropped_);
    // A delayed branch retires together with its slot. TRAPA completes
    // before vector entry. A failed fetch never creates a fictitious opcode.
    auto it = instruction_trace_.rbegin();
    while (fetched) {
        it->delay_slot = fetched == 2;
        it->completed = !fault || fault->code == 0x160;
        it->exception = fault ? fault->code : 0;
        ++it;
        --fetched;
    }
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

void Machine::debug_set_freeze(std::string_view target, u32 value) {
    if (target.empty() || target.size() > 32)
        throw Fault("Invalid freeze target");
    if (serial_attached() || (usb_ && usb_->attached()))
        throw Fault("Disconnect communication links before freezing values");
    DebugFreeze point{std::string(target), value, 0, 0, 0};
    if (target.starts_with('R')) {
        const auto index = number(target.substr(1), 10);
        if (index >= cpu.r.size())
            throw Fault("Only active R0..R15 can be frozen");
        point.register_index = unsigned(index);
        point.target = "R" + std::to_string(index);
    } else {
        const auto separator = target.find('@');
        const auto kind = target.substr(0, separator);
        point.memory_width = kind == "M8" ? 1 : kind == "M16" ? 2 : kind == "M32" ? 4 : 0;
        if (separator == std::string_view::npos || !point.memory_width)
            throw Fault("Expected R0..R15 or M8/M16/M32@ADDRESS");
        point.address = condition_number(target.substr(separator + 1));
        if (point.address % point.memory_width ||
            !memory_.read_ram(point.address, point.memory_width) ||
            (value & ~condition_mask(point.memory_width)))
            throw Fault("Freeze requires aligned writable RAM and a fitting value");
        std::ostringstream out;
        out << kind << "@0x" << std::hex << point.address;
        point.target = out.str();
    }
    // Compare mapped bytes rather than virtual addresses so mirrored RAM aliases
    // cannot acquire conflicting freezes. Identical ranges replace the old value.
    const auto bytes = point.memory_width
                           ? MemoryBus::mapped_ram(memory_, point.address, point.memory_width)
                           : std::span<u8>{};
    for (auto& current : freezes_) {
        bool same = !current.memory_width && !point.memory_width &&
                    current.register_index == point.register_index;
        if (current.memory_width && point.memory_width) {
            const auto old = MemoryBus::mapped_ram(memory_, current.address, current.memory_width);
            same = bytes.data() == old.data() && bytes.size() == old.size();
            if (!same)
                for (auto& a : bytes)
                    for (auto& b : old)
                        if (&a == &b)
                            throw Fault("Overlapping RAM freezes are not allowed");
        }
        if (same) {
            current = std::move(point);
            apply_debug_freezes();
            clear_call_stack();
            return;
        }
    }
    if (freezes_.size() >= 128)
        throw Fault("Freeze limit reached (128)");
    freezes_.push_back(std::move(point));
    apply_debug_freezes();
    clear_call_stack();
}
void Machine::debug_remove_freeze(std::size_t index) {
    if (index >= freezes_.size())
        throw Fault("Invalid freeze index");
    freezes_.erase(freezes_.begin() + std::ptrdiff_t(index));
}
namespace {
// Debugger edits are external mutations. Patch every resident alias of
// the edited bytes without touching LRU state or unrelated dirty words.
void patch_cache(auto& bank, u32 address, unsigned width, u32 value) {
    if (!bank.sets || address >= 0xe0000000)
        return;
    const auto p = MemoryBus::physical(address);
    // All translations preserve at least the low ten address bits.
    // Limit the search to possible virtual colors even for a hot freeze.
    for (unsigned i = 0; i < width; ++i) {
        const auto base = (p + i) & ~(bank.size - 1);
        const auto data = u8(value >> (8 * (width - i - 1)));
        for (auto j = 4 * ((base & 1023u) / bank.size); j < bank.lines.size();
             j += 4096 / bank.size) {
            for (unsigned way = 0; way < 4; ++way) {
                auto& line = bank.lines[j + way];
                if (line.valid && line.base == base)
                    line.bytes[p + i - base] = data;
            }
        }
    }
}
} // namespace
void Machine::apply_memory_freezes() {
    for (const auto& point : freezes_)
        if (point.memory_width) {
            (void)memory_.write_ram(point.address, point.memory_width, point.value);
            patch_cache(dcache_, point.address, point.memory_width, point.value);
            patch_cache(icache_, point.address, point.memory_width, point.value);
        }
}
void Machine::apply_debug_freezes() {
    for (const auto& point : freezes_)
        if (!point.memory_width)
            cpu.r[point.register_index] = point.value;
    apply_memory_freezes();
}

std::vector<EditablePort> Machine::debug_editable_ports() const {
    std::vector<EditablePort> ports;
    const auto add = [&](u32 address, unsigned width, std::string name, u32 value) {
        ports.push_back({address, value & condition_mask(width), width, std::move(name)});
    };
    const bool sh3 = profile.architecture == CpuArchitecture::sh3;
    const u32 rtc = sh3 ? 0xfffffec0u : 0xa413fec0u;
    add(rtc + 0x1c, 1, "RCR1", rtc1_);
    add(rtc + 0x1e, 1, "RCR2", rtc2_);
    if (sh3) {
        for (unsigned i = 0; i < 14; ++i) {
            const u32 control = 0xa4000100u + i * 2, data = 0xa4000120u + i * 2;
            add(control, 2, "GPIO_CR" + std::to_string(i), reg(control));
            add(data, 1, "GPIO_DR" + std::to_string(i), reg(data));
        }
        constexpr std::array<u32, 9> priorities{0xfffffee2, 0xfffffee4, 0xa4000016,
                                                0xa4000018, 0xa400001a, 0xa4080000,
                                                0xa4080002, 0xa4080004, 0xa4080006};
        for (unsigned i = 0; i < priorities.size(); ++i)
            add(priorities[i], 2, "IPR" + std::string(1, char('A' + i)), reg(priorities[i]));
    } else {
        add(0xa405011a, 2, "PQCR", reg(0xa405011a));
        add(0xa405013a, 1, "PQDR", reg(0xa405013a));
        if (profile.id == giii_sh4a_research.id)
            ports.back().pins = port_q_data();
        add(0xa44b000c, 2, "KEY_CONTROL", key_ctrl_);
        add(0xa44b0010, 2, "KEY_MODE", key_mode_);
        add(0xa44b0014, 2, "KEY_IRQ", key_ie_ << 8 | key_flags_);
        for (unsigned i = 0; i < ipr_.size(); ++i)
            add(0xa4080000u + i * 4, 2, "IPR" + std::to_string(i), ipr_[i]);
    }
    return ports;
}
void Machine::debug_write_port(u32 address, unsigned width, u32 value) {
    if (serial_attached() || (usb_ && usb_->attached()))
        throw Fault("Disconnect communication links before editing ports");
    const auto ports = debug_editable_ports();
    const auto found = std::ranges::find(ports, address, &EditablePort::address);
    if (found == ports.end() || found->width != width || (value & ~condition_mask(width)))
        throw Fault("Port is not editable at this width or value is out of range");
    // Bypass guest translation, not the peripheral's real write semantics.
    write_mmio(address, width, value);
}

void Machine::debug_write_array(u32 address, std::span<const u8> bytes) {
    if (bytes.empty() || bytes.size() > 4096 || u64(address) + bytes.size() > (u64{1} << 32))
        throw Fault("RAM edits require 1..4096 bytes without address wrap");
    // Preflight the complete range; never send debugger writes to NOR or MMIO.
    for (std::size_t i = 0; i < bytes.size(); ++i)
        if (!memory_.read_ram(address + u32(i), 1))
            throw Fault("RAM edit refused: address is not writable mapped RAM");
    for (std::size_t i = 0; i < bytes.size(); ++i) {
        (void)memory_.write_ram(address + u32(i), 1, bytes[i]);
        patch_cache(dcache_, address + u32(i), 1, bytes[i]);
        patch_cache(icache_, address + u32(i), 1, bytes[i]);
    }
    if (!freezes_.empty())
        apply_memory_freezes();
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
std::vector<DebugSymbol> parse_debug_symbols(std::string_view text) {
    if (text.empty() || text.size() > 1024 * 1024)
        throw Fault("Symbol file must contain 1 byte to 1 MiB");
    std::istringstream input{std::string(text)};
    std::vector<DebugSymbol> result;
    std::set<std::string> names;
    for (std::string line; std::getline(input, line);) {
        if (const auto comment = line.find('#'); comment != std::string::npos)
            line.resize(comment);
        std::istringstream fields(line);
        std::string first, second, third, extra;
        if (!(fields >> first))
            continue;
        if (!(fields >> second))
            throw Fault("Incomplete symbol entry");
        if (!(fields >> third)) {
            if (first == "U" || first == "w" || first == "v")
                continue;
            throw Fault("Incomplete symbol entry");
        }
        if (fields >> extra)
            throw Fault("Expected three fields per symbol entry");
        DebugSymbol symbol;
        constexpr std::string_view nm_types = "aAbBcCdDgGiInNpPrRsStTuUvVwW?";
        if (second.size() == 1 && nm_types.find(second[0]) != std::string_view::npos) {
            symbol = {third, hex_number(first), 4};
        } else {
            const auto width = number(third, 10);
            if (width != 1 && width != 2 && width != 4)
                throw Fault("Invalid symbol width");
            symbol = {first, hex_number(second), unsigned(width)};
        }
        if (symbol.name.size() > 128 || u64(symbol.address) + symbol.width > (u64{1} << 32))
            throw Fault("Invalid symbol name or range");
        if (!names.insert(symbol.name).second)
            throw Fault("Duplicate symbol name");
        if (result.size() >= 4096)
            throw Fault("Symbol table exceeds 4096 entries");
        result.push_back(std::move(symbol));
    }
    if (result.empty())
        throw Fault("No defined symbols in file");
    return result;
}
namespace basic_decimal {
std::optional<std::string> decode_basic_decimal(std::span<const u8> bytes, bool flagged) {
    if (bytes.size() != 12 || !std::ranges::all_of(bytes.subspan(9), [](u8 b) { return b == 0; }))
        return std::nullopt;
    std::string digits;
    for (std::size_t i = 0; i < 9; ++i) {
        const auto b = u8(i == 0 && flagged ? bytes[i] & 0x7fu : bytes[i]);
        if ((b >> 4) > 9 || (b & 15u) > 9)
            return std::nullopt;
        digits += char('0' + (b >> 4));
        digits += char('0' + (b & 15u));
    }
    auto exponent = (digits[0] - '0') * 100 + (digits[1] - '0') * 10 + digits[2] - '0';
    auto mantissa = digits.substr(3);
    if (exponent == 0 && mantissa.find_first_not_of('0') == std::string::npos)
        return "0";
    const bool negative = exponent >= 501 && exponent <= 699;
    if (negative)
        exponent -= 500;
    if (exponent < 1 || exponent > 199 || mantissa[0] == '0')
        return std::nullopt;
    exponent -= 100;
    while (mantissa.size() > 1 && mantissa.back() == '0')
        mantissa.pop_back();
    std::string value = negative ? "-" : "";
    if (exponent >= 0 && exponent < 15) {
        const auto point = std::size_t(exponent + 1);
        if (point >= mantissa.size())
            value += mantissa + std::string(point - mantissa.size(), '0');
        else
            value += mantissa.substr(0, point) + "." + mantissa.substr(point);
    } else if (exponent < 0 && exponent >= -6) {
        value += "0." + std::string(std::size_t(-exponent - 1), '0') + mantissa;
    } else {
        value += mantissa.substr(0, 1);
        if (mantissa.size() > 1)
            value += "." + mantissa.substr(1);
        value += "e" + std::to_string(exponent);
    }
    return value;
}
std::array<u8, 9> encode_basic_decimal(std::string_view text) {
    if (text.empty() || text.size() > 128)
        throw Fault("Invalid BASIC scalar edit");
    bool negative = false;
    if (text.front() == '+' || text.front() == '-') {
        negative = text.front() == '-';
        text.remove_prefix(1);
    }
    std::string digits;
    int point = -1;
    while (!text.empty() && text.front() != 'e' && text.front() != 'E') {
        const auto c = text.front();
        text.remove_prefix(1);
        if (c == '.' && point < 0)
            point = int(digits.size());
        else if (c >= '0' && c <= '9')
            digits += c;
        else
            throw Fault("Expected a decimal real number");
    }
    if (digits.empty())
        throw Fault("Expected a decimal real number");
    int explicit_exp = 0;
    if (!text.empty()) {
        text.remove_prefix(1);
        bool minus = false;
        if (!text.empty() && (text.front() == '-' || text.front() == '+')) {
            minus = text.front() == '-';
            text.remove_prefix(1);
        }
        if (text.empty() || text.size() > 3)
            throw Fault("Invalid decimal exponent");
        const auto parsed = std::from_chars(text.data(), text.data() + text.size(), explicit_exp);
        if (parsed.ec != std::errc{} || parsed.ptr != text.data() + text.size() || explicit_exp < 0)
            throw Fault("Invalid decimal exponent");
        if (minus)
            explicit_exp = -explicit_exp;
    }
    std::array<u8, 9> payload{};
    const auto first = digits.find_first_not_of('0');
    if (first != std::string::npos) {
        if (point < 0)
            point = int(digits.size());
        const int exponent = point - int(first) - 1 + explicit_exp;
        if (exponent < -99 || exponent > 99)
            throw Fault("Native real exponent is out of range");
        digits.erase(0, first);
        while (digits.size() > 1 && digits.back() == '0')
            digits.pop_back();
        if (digits.size() > 15)
            throw Fault("Native real accepts at most 15 significant decimal digits");
        digits.resize(15, '0');
        const auto tag = unsigned(exponent + 100 + (negative ? 500 : 0));
        const auto packed = std::to_string(tag + 1000).substr(1) + digits;
        for (std::size_t i = 0; i < payload.size(); ++i)
            payload[i] = u8((packed[i * 2] - '0') * 16 + (packed[i * 2 + 1] - '0'));
    }
    return payload;
}
} // namespace basic_decimal
using basic_decimal::decode_basic_decimal;
using basic_decimal::encode_basic_decimal;
std::vector<BasicScalar> inspect_basic_scalars(const Machine& machine) {
    const auto flash = machine.flash_image();
    const bool giii = machine.profile.id == giii_sh4a_research.id;
    const auto end = std::min<std::size_t>(flash.size(), giii ? giii_firmware_bytes : 0x250000);
    const auto word = [&](std::size_t offset) {
        return (u32(flash[offset]) << 24) | (u32(flash[offset + 1]) << 16) |
               (u32(flash[offset + 2]) << 8) | u32(flash[offset + 3]);
    };
    // The two independently observed literal pools describe the variable
    // table and its adjacent bookkeeping. Addresses may move between OSes.
    const auto low = machine.profile.ram_base | 0x80000000u;
    const auto high = u64(low) + machine.profile.ram_bytes;
    std::set<u32> candidates;
    for (std::size_t i = machine.profile.boot_bytes; i + 20 <= end; i += 4) {
        const auto base = word(i + 16);
        if (base < low + 0xd0 || base >= high || (base & 3u))
            continue;
        // Graph 35+E II 03.00/03.10 and the 03.50 family share both
        // descriptors but place the auxiliary table at different offsets.
        const auto auxiliary = word(i + 8);
        const auto delta = auxiliary - base;
        if ((giii ? delta != 0x2ccu && delta != 0x3bcu : delta != 0x2c8u) ||
            u64(auxiliary) + 4 > high)
            continue;
        if (word(i) == base - 0xd0 && word(i + 4) == base - 0xbc && word(i + 12) == base - 0x64)
            candidates.insert(base);
    }
    if (candidates.size() != 1)
        return {};
    const auto base = *candidates.begin();
    bool descriptor = false;
    for (std::size_t i = machine.profile.boot_bytes; i + 20 <= end; i += 4)
        if (word(i) == base - 0x64 && word(i + 4) == base && word(i + 8) == 0x01000000 &&
            word(i + 12) == 0 && word(i + 16) == 0) {
            descriptor = true;
            break;
        }
    if (!descriptor)
        return {};
    std::vector<BasicScalar> result;
    for (unsigned index = 0; index < 26; ++index) {
        const auto address = base + index * 24;
        const auto bytes = debug_read_array(machine, address, 24);
        const bool initialized = std::ranges::any_of(bytes, [](u8 b) { return b != 0; });
        BasicScalar entry{char('A' + index), address, initialized, std::nullopt, std::nullopt};
        // A..Z are numeric scalar slots. Complex values have a high flag in the
        // first component; both twelve-byte components must validate. Real
        // records may retain stale data in the unused imaginary half.
        if (initialized) {
            const auto record = std::span(bytes);
            if (bytes[0] & 0x80u) {
                const auto real = decode_basic_decimal(record.first(12), true);
                const auto imaginary = decode_basic_decimal(record.last(12), false);
                if (real && imaginary)
                    entry.complex = BasicComplex{*real, *imaginary};
            } else {
                entry.value = decode_basic_decimal(record.first(12), false);
            }
        }
        result.push_back(std::move(entry));
    }
    return result;
}
void edit_basic_scalar(Machine& machine, char name, std::string_view text) {
    if (name < 'A' || name > 'Z')
        throw Fault("Invalid BASIC scalar edit");
    const auto vars = inspect_basic_scalars(machine);
    if (vars.size() != 26 || !vars[std::size_t(name - 'A')].value)
        throw Fault("Only initialized, recognized native real scalars can be edited");
    const auto payload = encode_basic_decimal(text);
    machine.debug_write_array(vars[std::size_t(name - 'A')].address, payload);
}
void edit_basic_complex(Machine& machine, char name, std::string_view real,
                        std::string_view imaginary) {
    if (name < 'A' || name > 'Z')
        throw Fault("Invalid BASIC scalar edit");
    const auto vars = inspect_basic_scalars(machine);
    if (vars.size() != 26 || !vars[std::size_t(name - 'A')].complex)
        throw Fault("Only recognized native complex scalars can be edited");
    const auto real_payload = encode_basic_decimal(real);
    const auto imaginary_payload = encode_basic_decimal(imaginary);
    // Validate both values before touching guest RAM. Preserve all padding and
    // the type flag, and commit a single mapped array write.
    const auto address = vars[std::size_t(name - 'A')].address;
    auto record = debug_read_array(machine, address, 24);
    std::ranges::copy(real_payload, record.begin());
    record[0] |= 0x80u;
    std::ranges::copy(imaginary_payload, record.begin() + 12);
    machine.debug_write_array(address, record);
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

DebugTestResult run_debug_test(Session isolated, const NextTestStep& next,
                               const std::function<bool()>& cancelled) {
    DebugTestResult result;
    try {
        auto& machine = isolated.machine();
        u64 total = 0;
        const auto check_cancelled = [&] {
            if (cancelled && cancelled()) {
                result.cancelled = true;
                throw Fault("Test cancelled");
            }
        };
        const auto advance = [&](u64 cycles) {
            if (cycles > 200'000'000 - total)
                throw Fault("Test cycle budget exceeded (200 million)");
            total += cycles;
            while (cycles) {
                check_cancelled();
                const auto chunk = std::min<u64>(cycles, 100'000);
                isolated.run(chunk);
                cycles -= chunk;
            }
        };
        const auto hex = [](std::span<const u8> bytes) {
            constexpr std::string_view digits = "0123456789ABCDEF";
            std::string value;
            for (const auto byte : bytes) {
                value += digits[byte >> 4];
                value += digits[byte & 15];
            }
            return value;
        };
        for (;;) {
            check_cancelled();
            const auto step = next(machine);
            if (!step)
                break;
            result.line = step->line;
            if (++result.commands > 1024)
                throw Fault("Test command limit exceeded");
            const auto& args = step->operands;
            using Op = TestStep::Op;
            switch (step->op) {
            case Op::run:
                if (!step->amount)
                    throw Fault("Missing test command argument");
                advance(step->amount);
                break;
            case Op::wait:
            case Op::hold:
                if (step->op == Op::hold)
                    for (const auto& key : args)
                        machine.key(key, "down");
                advance(step->amount * (machine.profile.model_ips / 1000));
                if (step->op == Op::hold)
                    for (const auto& key : args)
                        machine.key(key, "up");
                break;
            case Op::tap:
            case Op::up:
            case Op::down:
                machine.key(args.at(0), step->op == Op::tap  ? "tap"
                                        : step->op == Op::up ? "up"
                                                             : "down");
                break;
            case Op::lcd:
                if (const auto actual = sha256(machine.visible_lcd()); actual != args.at(0)) {
                    result.expected = args.at(0);
                    result.actual = actual;
                    throw Fault("LCD SHA-256 assertion failed");
                }
                ++result.assertions;
                break;
            case Op::reg: {
                const auto actual = register_value(machine.cpu, args.at(0));
                if (actual != hex_number(args.at(1))) {
                    result.expected = args.at(1);
                    result.actual = hex(std::array{u8(actual >> 24), u8(actual >> 16),
                                                   u8(actual >> 8), u8(actual)});
                    throw Fault("Register assertion failed: " + args.at(0));
                }
                ++result.assertions;
                break;
            }
            case Op::memory: {
                const auto expected = hex_bytes(args.at(1));
                const auto actual =
                    debug_read_array(machine, hex_number(args.at(0)), expected.size());
                if (actual != expected) {
                    result.expected = hex(expected);
                    result.actual = hex(actual);
                    throw Fault("Memory assertion failed: " + args.at(0));
                }
                ++result.assertions;
                break;
            }
            }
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
