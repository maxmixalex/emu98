#include "emu98/machine.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <string_view>

namespace emu98 {
namespace {
// MicroPython v1.9.4 (py/bc.h, py/vm.c). The calculators use persistent
// bytecode with little-endian qstr operands on a big-endian 32-bit SH CPU.
// Inspect mapped arrays only. A corrupt object must never cause an MMIO read.
struct InvalidFrame {};
class PythonMemory {
  public:
    explicit PythonMemory(const Machine& machine)
        : m_(machine), ram_(machine.profile.ram_base | 0x80000000u) {}
    void ram(u32 p, std::size_t n) const {
        if (p < ram_ || u64(p - ram_) + n > m_.profile.ram_bytes)
            throw InvalidFrame{};
    }
    u32 get(u32 p, unsigned n = 4) const {
        if (p < 0x80000000u || u64(p - 0x80000000u) + n > m_.profile.flash_bytes)
            ram(p, n);
        if ((p & (n - 1)) != 0)
            throw InvalidFrame{};
        return m_.peek(p, n);
    }
    std::string bytes(u32 p, u32 n) const {
        if (n > 255)
            throw InvalidFrame{};
        std::string result;
        for (u32 i = 0; i < n; ++i)
            result.push_back(char(get(p + i, 1)));
        return result;
    }
    u32 varuint(u32& p) const {
        u32 value = 0;
        for (int i = 0; i < 4; ++i) {
            const u32 b = get(p++, 1);
            value = (value << 7) | (b & 127);
            if (!(b & 128))
                return value;
        }
        throw InvalidFrame{};
    }
    std::string qstr(u32 pool, u32 id) const {
        if (!id || id > 65535)
            throw InvalidFrame{};
        for (int i = 0; i < 16 && pool; ++i) {
            const u32 first = get(pool + 4);
            if (id >= first) {
                const auto count = get(pool + 12);
                if (count > 65536 || id - first >= count)
                    throw InvalidFrame{};
                const u32 str = get(pool + 16 + 4 * (id - first));
                const auto len = get(str + 2, 1);
                if (get(str + 3 + len, 1))
                    throw InvalidFrame{};
                return bytes(str + 3, len);
            }
            pool = get(pool);
        }
        throw InvalidFrame{};
    }
    std::string type(u32 pool, u32 obj) const {
        if (obj & 1)
            return "int";
        if (obj & 2)
            return "str";
        return qstr(pool, get(get(obj) + 4) & 65535u);
    }
    u32 cell_object(u32 pool, u32 slot) const {
        const auto obj = get(slot);
        ram(obj, 8);
        // mp_obj_cell_t has the empty qstr as its type name and holds an
        // mp_obj_t immediately after its base. A value may be unbound (0).
        if ((obj & 3) || !type(pool, obj).empty())
            throw InvalidFrame{};
        return obj;
    }
    std::string repr(u32 pool, u32 obj, unsigned depth = 0) const {
        if (obj & 1)
            return std::to_string(std::bit_cast<std::int32_t>(obj) >> 1);
        if (obj & 2)
            return quote(qstr(pool, obj >> 2));
        const auto kind = type(pool, obj);
        if (kind == "NoneType")
            return "None";
        if (kind == "bool")
            return get(obj + 4) ? "True" : "False";
        if (kind == "int") {
            const auto count = get(obj + 8);
            // MPZ uses least-significant 16-bit limbs first. Keep the
            // conversion bounded and avoid losing precision above 64 bits.
            if (count > 32)
                return "<int>";
            const auto digits = get(obj + 12);
            std::string rendered = "0";
            for (u32 i = count; i > 0; --i) {
                u32 carry = get(digits + (i - 1) * 2, 2);
                for (auto& digit : rendered) {
                    carry += u32(digit - '0') << 16;
                    digit = char('0' + carry % 10);
                    carry /= 10;
                }
                while (carry) {
                    rendered += char('0' + carry % 10);
                    carry /= 10;
                }
            }
            std::ranges::reverse(rendered);
            if (get(obj + 4) & 0x80000000u)
                rendered.insert(0, 1, '-');
            return rendered;
        }
        if (kind == "float") {
            const double value = std::bit_cast<double>((u64(get(obj + 4)) << 32) | get(obj + 8));
            std::array<char, 48> digits{};
            auto r = std::to_chars(digits.data(), digits.data() + digits.size(), value);
            if (r.ec == std::errc{})
                return {digits.data(), r.ptr};
        }
        if (kind == "str" || kind == "bytes") {
            const auto length = get(obj + 8);
            return (kind == "bytes" ? "b" : "") +
                   quote(bytes(get(obj + 12), std::min(160u, length))) +
                   (length > 160 ? "..." : "");
        }
        if (depth < 2 && (kind == "tuple" || kind == "list" || kind == "dict")) {
            const bool dict = kind == "dict", tuple = kind == "tuple";
            const u32 size = get(obj + (tuple ? 4 : 8));
            const u32 table = tuple ? obj + 8 : get(obj + 12);
            const u32 length = dict ? (get(obj + 4) & 0x1fffffffu) : size;
            std::string value = dict ? "{" : tuple ? "(" : "[";
            u32 items = 0;
            for (u32 i = 0; i < std::min(1024u, size) && items < 12 && value.size() < 200; ++i) {
                const auto key = get(table + i * (dict ? 8 : 4));
                if (dict && (!key || key == 0xffffffffu))
                    continue;
                if (items++)
                    value += ", ";
                value += repr(pool, key, depth + 1);
                if (dict)
                    value += ": " + repr(pool, get(table + i * 8 + 4), depth + 1);
            }
            if (items < length)
                value += ", ...";
            if (tuple && length == 1)
                value += ",";
            return value + (dict ? "}" : tuple ? ")" : "]");
        }
        return "<" + kind + ">";
    }

  private:
    const Machine& m_;
    u32 ram_;
    static std::string quote(std::string_view s) {
        std::string result = "'";
        for (const char c : s) {
            switch (c) {
            case '\n':
                result += "\\n";
                break;
            case '\r':
                result += "\\r";
                break;
            case '\t':
                result += "\\t";
                break;
            case '\\':
            case '\'':
                result += '\\';
                result += c;
                break;
            default:
                if (u8(c) < 32 || u8(c) == 127) {
                    constexpr char hex[] = "0123456789abcdef";
                    result += "\\x";
                    result += hex[u8(c) >> 4];
                    result += hex[u8(c) & 15];
                } else
                    result += c;
            }
        }
        return result + "'";
    }
};

std::string python_key(std::string_view name) {
    name.remove_prefix(name.find_last_of("/\\") + 1);
    std::string result(name);
    for (auto& c : result)
        if (c >= 'A' && c <= 'Z')
            c = char(c + 32);
    return result;
}
// Document zero is the entry point. Invocation records store indices rather
// than pointers so adding modules, forking a machine or inspecting a frame
// never invalidates the dispatcher's references.
std::optional<std::size_t> script_index(const PythonDebugInspection& state, std::string_view file) {
    const auto key = python_key(file);
    if (key == python_key(state.file))
        return 0;
    for (std::size_t i = 0; i < state.modules.size(); ++i)
        if (python_key(state.modules[i].file) == key)
            return i + 1;
    return {};
}
PythonScript& script(PythonDebugInspection& state, std::size_t index) {
    return index == 0 ? static_cast<PythonScript&>(state) : state.modules.at(index - 1);
}
PythonScript& breakpoint_script(PythonDebugInspection& state, std::string_view file) {
    if (file.empty())
        file = state.frames.empty() ? state.file : state.frames.back().file;
    const auto index = script_index(state, file);
    if (!index)
        throw Fault("Select a Python script.");
    return script(state, *index);
}
PythonScript python_script(std::string_view file, std::string_view source) {
    if ((!file.empty() && !python_key(file).ends_with(".py")) || file.size() > 255 ||
        (file.empty() && !source.empty()))
        throw Fault("Select a Python script.");
    if (source.size() > 1024 * 1024 || std::ranges::count(source, '\n') >= 65536 ||
        std::ranges::count(source, '\r') >= 65536)
        throw Fault("Program file is too large.");
    PythonScript result{std::string(file), std::string(source), {}};
    if (source.find('\n') == source.npos)
        std::ranges::replace(result.source, '\r', '\n');
    return result;
}
u32 dispatch_site(const Machine& m) {
    if (m.profile.id != giii_sh4a_research.id || m.board == BoardVariant::fd10_pro)
        return 0;
    // mov.l @(r0,r15),r6; mov.l r13,@(4,r6); mov.b @r13+,r7; ...
    // Match the dispatch sequence and validate its frame shape. No fixed
    // version number, PC, heap address or address of a particular script.
    if (m.flash_image().size() < giii_firmware_bytes)
        return 0;
    const auto flash = m.flash_image().first(giii_firmware_bytes);
    constexpr std::array<u8, 18> dispatch{0xe0, 0x60, 0xee, 0x5a, 0x06, 0xfe, 0x16, 0xd1, 0x67,
                                          0xd4, 0x66, 0x7c, 0x76, 0xf0, 0x36, 0xe6, 0x8b, 0x01};
    auto found = std::ranges::search(flash, dispatch);
    if (found.empty())
        return 0;
    const auto offset = std::size_t(found.begin() - flash.begin());
    if (offset < 192 || offset + 34 > flash.size() ||
        !std::ranges::search(flash.subspan(offset + 2), dispatch).empty())
        return 0;
    const u32 site = 0x80000000u + u32(offset) + 8;
    if (m.peek(site - 186, 2) != 0x4f22 || m.peek(site - 184, 2) != 0x9366 ||
        m.peek(site + 24, 2) != 0xff74)
        return 0;
    return site;
}
// Bytecode has argument names but omits names for other locals. Match the
// targets of a simple assignment, unpack, loop or nested definition on the
// mapped line. A slot with no reliable name remains explicitly numbered.
std::string stored_identifier(std::string_view source, u32 line, u32 position) {
    while (line > 1) {
        const auto end = source.find('\n');
        if (end == source.npos)
            return {};
        source.remove_prefix(end + 1);
        --line;
    }
    source = source.substr(0, source.find('\n'));
    const auto skip = [&] {
        while (!source.empty() && (source.front() == ' ' || source.front() == '\t'))
            source.remove_prefix(1);
    };
    skip();
    const bool loop = source.starts_with("for ");
    const bool def = source.starts_with("def ");
    if (loop || def)
        source.remove_prefix(4);
    std::string_view label;
    for (u32 i = 0;; ++i) {
        skip();
        const auto name = source.substr(
            0, source.find_first_not_of(
                   "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_"));
        if (name.empty() || (name.front() >= '0' && name.front() <= '9'))
            return {};
        if (i == position)
            label = name;
        source.remove_prefix(name.size());
        skip();
        if (!source.starts_with(','))
            break;
        source.remove_prefix(1);
    }
    if (def    ? source.starts_with('(')
        : loop ? source.starts_with("in ")
               : source.starts_with('=') || source.starts_with(':'))
        return std::string(label);
    return {};
}
} // namespace
void Machine::debug_python_enable(std::string_view file, std::string_view source) {
    auto root = python_script(file, source);
    if (python_ && python_->state.file == file && python_->state.source == root.source)
        return;
    const auto dispatch = dispatch_site(*this);
    if (!dispatch)
        throw Fault("This ROM has no recognized MicroPython interpreter.");
    auto& p = python_.emplace(PythonBinding{});
    p.dispatch = dispatch;
    p.attach = file.empty();
    p.state.enabled = true;
    static_cast<PythonScript&>(p.state) = std::move(root);
    if (cpu.pc == dispatch)
        observe_python_execution();
}
bool Machine::supports_python() const {
    return dispatch_site(*this) != 0;
}
void Machine::debug_python_disable() noexcept {
    python_.reset();
}
void Machine::debug_python_module(std::string_view file, std::string_view source) {
    if (!python_ || file.empty())
        throw Fault("Select a Python script.");
    auto& s = python_->state;
    auto module = python_script(file, source);
    if (const auto current = script_index(s, file)) {
        if (script(s, *current).source != module.source)
            throw Fault("Storage copy source changed; refresh storage");
        return;
    }
    std::size_t total = module.source.size() + s.source.size();
    for (const auto& existing : s.modules)
        total += existing.source.size();
    if (s.modules.size() >= 512 || total > 8 * 1024 * 1024)
        throw Fault("Program file is too large.");
    s.modules.push_back(std::move(module));
}
void Machine::debug_python_break(u32 line, std::string_view file, SourceCondition condition) {
    if (!condition.valid())
        throw Fault("Invalid breakpoint condition.");
    if (!python_ || !line || line > 1048576)
        throw Fault("Select a Python source line.");
    auto& s = breakpoint_script(python_->state, file);
    if (!s.source.empty() && line > u32(std::ranges::count(s.source, '\n')) + 1)
        throw Fault("Select a Python source line.");
    auto& breaks = s.breakpoints;
    auto where = std::ranges::lower_bound(breaks, line);
    if (where == breaks.end() || *where != line) {
        if (breaks.size() >= 256)
            throw Fault("Too many Python breakpoints.");
        breaks.insert(where, line);
    }
    if (condition.expression.empty())
        s.conditions.erase(line);
    else
        s.conditions[line] = std::move(condition);
}
void Machine::debug_python_remove(u32 line, std::string_view file) {
    if (python_) {
        auto& s = breakpoint_script(python_->state, file);
        std::erase(s.breakpoints, line);
        s.conditions.erase(line);
    }
}
void Machine::debug_python_step(BasicStep step) {
    if (!python_)
        throw Fault("Enable Python debugging first.");
    auto& p = *python_;
    auto& s = p.state;
    if ((step == BasicStep::out || step == BasicStep::over) && (s.completed || s.frames.empty()))
        throw Fault("Pause in Python code first.");
    p.step_depth = s.frames.size();
    s.step = step;
    s.stopped = false;
}

void Machine::observe_python_execution() {
    auto& p = *python_;
    auto& s = p.state;
    if (s.stopped && cpu.pc != p.stop_pc)
        s.stopped = false;
    auto pause = [&] {
        p.stop_pc = cpu.pc;
        s.stopped = true;
        s.step = BasicStep::resume;
    };
    PythonMemory view(*this);
    try {
        if (p.return_pc && cpu.pc == p.return_pc && cpu.r[15] == p.caller_sp && !p.calls.empty()) {
            p.return_pc = 0;
            s.completed = true;
            s.variables = python_variables();
            s.error = cpu.r[0] == 2;
            if (s.error || s.step != BasicStep::resume)
                pause();
            if (s.error) {
                const auto& root = p.calls.front();
                s.exception = view.type(root.pool, view.get(root.fast));
            }
            return;
        }
        if (cpu.pc != p.dispatch)
            return;
        const auto sp = cpu.r[15], context = cpu.r[6], ip = cpu.r[13];
        view.ram(sp, 172);
        view.ram(ip, 1);
        view.ram(context, 20);
        const auto function = view.get(context);
        if (view.get(sp + 96) != context || view.get(context + 4) != ip)
            return;
        // Stackful MicroPython calls have a distinct SH stack frame.
        // Unwind resumed callers before testing step-over and step-out.
        if (s.completed) {
            p.calls.clear();
        }
        while (!p.calls.empty() && p.calls.back().sp < sp) {
            if (p.calls.size() == 1) {
                p.return_pc = 0;
                break;
            }
            p.calls.pop_back();
            s.frames.pop_back();
        }
        const bool entered = p.calls.empty() || p.calls.back().sp != sp ||
                             p.calls.back().function != function ||
                             p.calls.back().context != context;
        if (entered) {
            if (p.calls.size() >= 64)
                return;
            const auto thread = view.get(sp + 52);
            view.ram(thread, 36);
            const u32 pool = view.get(thread + 32);
            if (view.type(pool, function) != "function")
                return;
            const auto globals = view.get(function + 4);
            if (view.type(pool, globals) != "dict")
                return;
            const auto code = view.get(function + 8);
            view.ram(code, 12);
            auto cursor = code;
            const auto n = view.varuint(cursor);
            if (!n || n > 4096)
                return;
            const auto fast = context + 16 + 4 * n;
            if (fast + 4 != cpu.r[9])
                return;
            view.ram(fast, 4);
            view.varuint(cursor);
            const auto nargs = view.get(cursor + 1, 1) + view.get(cursor + 2, 1);
            if (nargs > n)
                return;
            cursor += 4;
            const auto info = cursor;
            const auto length = view.varuint(cursor);
            if (length < 6 || length > 65535)
                return;
            view.ram(info, length);
            const auto start = info + length;
            if (ip < start || cursor + 4 >= start)
                return;
            const auto block_id = view.get(cursor, 1) + 256 * view.get(cursor + 1, 1);
            const auto file_id = view.get(cursor + 2, 1) + 256 * view.get(cursor + 3, 1);
            const auto filename = view.qstr(pool, file_id);
            if (!python_key(filename).ends_with(".py"))
                return;
            // Only an entry frame must match the selected script. Nested
            // imports and function calls use the filename in their own
            // MicroPython code info. Never attribute their lines to a caller.
            std::size_t document = 0;
            if (p.calls.empty()) {
                if (!p.attach && python_key(filename) != python_key(s.file))
                    return;
            } else if (const auto index = script_index(s, filename))
                document = *index;
            else {
                if (s.modules.size() >= 512)
                    return;
                s.modules.push_back({filename, {}, {}});
                document = s.modules.size();
            }
            const auto name = view.qstr(pool, block_id);
            PythonBinding::Invocation call{sp,   context, function, code, start, fast,
                                           pool, globals, 0,        {},   {}};
            u32 line = 1, at = start;
            cursor += 4;
            // MicroPython line deltas: 0LLBBBBB or 1LLLBBBB LLLLLLLL.
            while (cursor < start) {
                const auto item = view.get(cursor++, 1);
                if (!item)
                    break;
                if (item & 128) {
                    if (cursor >= start)
                        return;
                    line += ((item << 4) & 0x700) + view.get(cursor++, 1);
                    at += item & 15;
                } else {
                    line += item >> 5;
                    at += item & 31;
                }
                call.lines.emplace_back(at, line);
            }
            // Persistent bytecode prefixes the first instruction with a
            // 0xff-terminated list of local slots boxed by mp_setup_code_state.
            // The first instructions may have run before an attachment.
            auto cells = start;
            while (cells < ip) {
                const auto index = view.get(cells++, 1);
                if (index == 0xff)
                    break;
                if (index >= n || call.locals.contains(index))
                    return;
                call.locals.emplace(index, PythonBinding::Name{"#" + std::to_string(index), name,
                                                               PythonScope::cell});
            }
            if (cells == start || view.get(cells - 1, 1) != 0xff)
                return;
            const auto constants = view.get(function + 12);
            for (u32 i = 0; i < nargs; ++i) {
                const auto arg = view.get(constants + 4 * i);
                if ((arg & 3) != 2)
                    continue;
                auto label = view.qstr(pool, arg >> 2);
                if (label == "*") {
                    // emitbc.c uses "*" for an implicit free variable. Cells
                    // have stable heap identity even after the creator returns.
                    const auto cell = view.cell_object(pool, fast - 4 * i);
                    const auto found = p.cells.find(cell);
                    if (!p.calls.empty() && found != p.cells.end()) {
                        auto captured = found->second;
                        captured.scope = PythonScope::closure;
                        call.locals[i] = std::move(captured);
                    } else
                        call.locals[i] = {"#" + std::to_string(i), {}, PythonScope::closure};
                } else if (call.locals.contains(i))
                    call.locals.at(i).text = std::move(label);
                else
                    call.locals[i] = {std::move(label), name, PythonScope::parameter};
            }
            if (p.calls.empty())
                p.cells.clear();
            for (const auto& [index, local] : call.locals) {
                if (local.scope == PythonScope::cell) {
                    const auto cell = view.cell_object(pool, fast - 4 * index);
                    if (p.cells.size() >= 4096)
                        p.cells.clear();
                    p.cells[cell] = local;
                }
            }
            if (p.calls.empty()) {
                s.frames.clear();
                s.variables.clear();
                s.completed = s.error = false;
                s.exception.clear();
                if (p.attach)
                    s.file = filename;
                p.return_pc = view.get(sp + 140);
                p.caller_sp = sp + 172;
            }
            call.document = document;
            p.calls.push_back(std::move(call));
            s.frames.push_back({name, 0, 0, 0, script(s, document).file});
        }
        auto& call = p.calls.back();
        if (ip < call.start || s.frames.empty())
            return;
        auto& frame = s.frames.back();
        const auto next = std::ranges::upper_bound(call.lines, ip, {}, &std::pair<u32, u32>::first);
        const auto line = next == call.lines.begin() ? 1u : std::prev(next)->second;
        const bool boundary = entered || line != frame.line || ip <= call.last_ip;
        call.last_ip = ip;
        frame.line = s.line = line;
        frame.offset = ip - call.start;
        frame.opcode = u8(view.get(ip, 1));
        // STORE_DEREF modifies the contents of a cell. STORE_FAST, including
        // its compact form, writes an ordinary stack slot.
        if (boundary)
            call.stores = 0;
        if ((frame.opcode >= 0xc0 && frame.opcode <= 0xcf) || frame.opcode == 0x22 ||
            frame.opcode == 0x23) {
            u32 pos = ip + 1;
            const auto index = frame.opcode < 0xc0 ? view.varuint(pos) : u32(frame.opcode - 0xc0);
            const auto position = call.stores++;
            const auto found = call.locals.find(index);
            const bool boxed =
                found != call.locals.end() && found->second.scope == PythonScope::cell;
            if (index < (call.fast - context - 16) / 4 &&
                ((frame.opcode != 0x23 && found == call.locals.end()) ||
                 (frame.opcode == 0x23 && boxed && found->second.text.starts_with('#')))) {
                auto label = stored_identifier(script(s, call.document).source, line, position);
                if (label.empty() || std::ranges::any_of(call.locals, [&](const auto& entry) {
                        return entry.second.text == label;
                    }))
                    label = "#" + std::to_string(index);
                if (boxed) {
                    const auto cell = view.cell_object(call.pool, call.fast - 4 * index);
                    found->second.text = std::move(label);
                    p.cells[cell] = found->second;
                } else
                    call.locals[index] = {std::move(label), frame.function, PythonScope::local};
            }
        }
        if (!boundary)
            return;
        const auto& doc = script(s, call.document);
        const bool hit =
            std::ranges::binary_search(doc.breakpoints, line) &&
            (!doc.conditions.contains(line) || doc.conditions.at(line).matches(*this, true));
        if (hit || s.step == BasicStep::into ||
            (s.step == BasicStep::over && p.calls.size() <= p.step_depth) ||
            (s.step == BasicStep::out && p.calls.size() < p.step_depth))
            pause();
    } catch (const InvalidFrame&) {
        // Unknown or partially initialized runtime. Never stop on a guess.
    }
}
std::vector<PythonVariable> Machine::python_variables(std::vector<u32>* addresses,
                                                      std::size_t depth) const {
    std::vector<PythonVariable> out;
    if (!python_ || depth >= python_->calls.size())
        return out;
    const PythonMemory view(*this);
    const auto& frame = python_->calls[python_->calls.size() - 1 - depth];
    const u32 pool = frame.pool;
    const auto add = [&](const PythonBinding::Name& binding, u32 address) {
        try {
            view.ram(address, 4);
            if (binding.scope == PythonScope::cell || binding.scope == PythonScope::closure)
                address = view.cell_object(pool, address) + 4;
            const auto object = view.get(address);
            if (!object)
                return;
            const bool editable = depth == 0 && python_->state.stopped &&
                                  !python_->state.completed && (object & 1) != 0;
            out.push_back({binding.text, view.type(pool, object), view.repr(pool, object),
                           binding.scope, binding.owner, editable});
            if (addresses)
                addresses->push_back(address);
        } catch (const InvalidFrame&) {
        }
    };
    try {
        if (!python_->state.completed) {
            if (view.get(frame.context) != frame.function)
                return {};
            for (const auto& [index, name] : frame.locals)
                add(name, frame.fast - 4 * index);
        }
        if (view.type(pool, frame.globals) != "dict")
            return out;
        const auto count = view.get(frame.globals + 8), table = view.get(frame.globals + 12);
        if (count > 4096)
            return out;
        view.ram(table, count * 8);
        for (u32 i = 0; i < count; ++i) {
            const auto id = view.get(table + 8 * i);
            if ((id & 3) == 2)
                add({view.qstr(pool, id >> 2), {}, PythonScope::global}, table + 8 * i + 4);
        }
    } catch (const InvalidFrame&) {
    }
    return out;
}
PythonDebugInspection Machine::debug_python_inspection(std::size_t depth) const {
    if (!python_)
        return {};
    auto info = python_->state;
    if (depth >= python_->calls.size())
        depth = 0;
    if (!python_->calls.empty()) {
        const auto at = python_->calls.size() - 1 - depth;
        const auto index = python_->calls[at].document;
        if (index)
            std::swap(static_cast<PythonScript&>(info), script(info, index));
        info.line = info.frames[at].line;
    }
    if (!info.completed)
        info.variables = python_variables(nullptr, depth);
    else if (depth)
        info.variables.clear();
    // Hash bucket order changes when the guest resizes its variables dict.
    // Preserve parameter order, then sort only the global bindings.
    const auto globals =
        std::ranges::find(info.variables, PythonScope::global, &PythonVariable::scope);
    std::ranges::sort(globals, info.variables.end(), {}, &PythonVariable::name);
    return info;
}
void Machine::debug_python_assign(bool local, std::string_view name, std::int32_t value) {
    if (!python_ || !python_->state.stopped || python_->state.completed ||
        cpu.pc != python_->stop_pc || !at_breakpoint() || value < -1073741824 || value > 1073741823)
        throw Fault("Only small integers at a Python breakpoint are editable.");
    std::vector<u32> addresses;
    const auto variables = python_variables(&addresses);
    for (std::size_t i = 0; i < variables.size(); ++i) {
        const auto& var = variables[i];
        if (var.name == name && local == var.local() && var.editable) {
            const auto encoded = u32(value) * 2 + 1;
            const std::array<u8, 4> bytes{u8(encoded >> 24), u8(encoded >> 16), u8(encoded >> 8),
                                          u8(encoded)};
            debug_write_array(addresses[i], bytes);
            return;
        }
    }
    throw Fault("Only small integers at a Python breakpoint are editable.");
}
} // namespace emu98
