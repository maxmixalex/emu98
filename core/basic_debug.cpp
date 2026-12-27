#include "emu98/session.hpp"
#include "emu98/bfile.hpp"
#include "usb_msc.hpp"
#include "basic_decimal.hpp"
#include "basic_tokens.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <limits>

namespace emu98 {
namespace {
constexpr u32 ram_alias = 0x80000000u;
constexpr std::size_t descriptor_size = 16, file_header_size = 20, program_prefix = 10;
constexpr std::size_t max_programs = 512;
constexpr std::string_view runmat_name{"@RUNMAT\0", 8}, main_name{"main\0\0\0\0", 8},
    work_name{"@APLWORK", 8};

u32 word(std::span<const u8> bytes, std::size_t offset) {
    return (u32(bytes[offset]) << 24) | (u32(bytes[offset + 1]) << 16) |
           (u32(bytes[offset + 2]) << 8) | u32(bytes[offset + 3]);
}
u16 half(std::span<const u8> bytes, std::size_t offset) {
    return u16((u16(bytes[offset]) << 8) | bytes[offset + 1]);
}
bool name_at(std::span<const u8> ram, std::size_t pos, std::string_view name) {
    return pos <= ram.size() && name.size() <= ram.size() - pos &&
           std::equal(name.begin(), name.end(), ram.begin() + std::ptrdiff_t(pos));
}
// The last three entries of the native folder descriptor array are adjacent
// to the main-memory object groups. Verify independent pointer ordering too.
bool directory_at(std::span<const u8> ram, u32 base, std::size_t root) {
    if (root < 3 * descriptor_size || root > ram.size())
        return false;
    const auto first = root - 3 * descriptor_size;
    if (!name_at(ram, first, runmat_name) || !name_at(ram, first + 16, main_name) ||
        !name_at(ram, first + 32, work_name))
        return false;
    const auto a = word(ram, first + 8), b = word(ram, first + 24), c = word(ram, first + 40);
    return a >= u64(base) + root && a <= b && b <= c && c <= u64(base) + ram.size() && !(a & 3u) &&
           !(b & 3u) && !(c & 3u);
}
std::optional<std::size_t> directory(std::span<const u8> ram, u32 base) {
    std::optional<std::size_t> result;
    for (std::size_t i = 3 * descriptor_size; i <= ram.size(); i += 4) {
        if (!directory_at(ram, base, i))
            continue;
        if (result)
            return std::nullopt;
        result = i;
    }
    return result;
}
// Preserve extended tokens as atomic byte pairs even when their spelling is
// not known. Never interpret a second token byte as a statement delimiter.
bool extended(u8 c) {
    return c == 0x7f || c == 0xf7 || c == 0xf9 || c == 0xe5 || c == 0xe6 || c == 0xe7;
}
struct ProgramView {
    std::string name;                // UTF-8 display and breakpoint identity
    std::span<const u8> native_name; // exact eight-byte frame name
    u32 address;
    std::span<const u8> code; // includes native NUL terminator
};
std::vector<ProgramView> programs(std::span<const u8> ram, u32 base, std::size_t root) {
    if (!directory_at(ram, base, root) || ram.size() - root < file_header_size)
        return {};
    const auto group = ram.subspan(root);
    // Program object headers precede the payloads, with offsets relative to
    // the beginning of their group. The first offset is the header-table size.
    if (word(group, 16) != 0xc7000093u)
        return {};
    const auto headers = std::size_t(word(group, 8));
    if (!headers || headers % file_header_size || headers > group.size() ||
        headers / file_header_size > max_programs)
        return {};
    std::vector<ProgramView> result;
    std::size_t expected = headers;
    const auto limit = std::size_t(word(ram, root - 40) - base) - root;
    if (headers > limit)
        return {};
    for (std::size_t i = 0; i < headers; i += file_header_size) {
        const auto offset = std::size_t(word(group, i + 8));
        const auto size = std::size_t(word(group, i + 12));
        if (word(group, i + 16) != 0xc7000093u || offset != expected || size < program_prefix + 1 ||
            size % 4 || offset > limit || size > limit - offset)
            return {};
        expected += size;
        // Only expose unprotected, normal BASIC programs with a valid name.
        // BASE programs and unrecognized name encodings are left untouched.
        const auto name = group.subspan(i, 8);
        const auto stop = std::ranges::find(name, u8(0));
        if (stop == name.begin() ||
            !std::all_of(name.begin(), stop,
                         [](u8 c) { return (c >= 32 && c <= 126) || c == 0x99; }) ||
            !std::all_of(stop, name.end(), [](u8 c) { return c == 0; }))
            continue;
        const auto payload = group.subspan(offset, size);
        if (std::ranges::any_of(payload.first(program_prefix), [](u8 c) { return c != 0; }))
            continue;
        const auto source = payload.subspan(program_prefix);
        std::size_t end = 0;
        while (end < source.size() && source[end]) {
            if (extended(source[end]) && end + 1 < source.size())
                ++end;
            ++end;
        }
        if (end == source.size())
            continue;
        std::string id;
        for (auto it = name.begin(); it != stop; ++it) {
            if (*it == 0x99)
                id += "\342\210\222"; // Native subtraction glyph U+2212, distinct from ASCII '-'.
            else
                id += char(*it);
        }
        if (std::ranges::any_of(result, [&](const auto& p) { return p.name == id; }))
            return {};
        result.push_back({std::move(id), name, base + u32(root + offset + program_prefix),
                          source.first(end + 1)});
    }
    return result;
}
// Native main-memory records share one independently bounded object table.
struct MainObjectView {
    std::string id;
    u32 tag, address;
    std::span<const u8> payload;
};
std::vector<MainObjectView> main_objects(std::span<const u8> ram, u32 base, std::size_t root,
                                         std::size_t index = 2) {
    if (!directory_at(ram, base, root) || index < 2 || index > root / descriptor_size)
        return {};
    const auto descriptor = root - index * descriptor_size;
    const auto start = std::size_t(word(ram, descriptor + 8) - base);
    const auto end = std::size_t(word(ram, descriptor + 24) - base);
    if (start < root || start > end || end > ram.size() || ((start | end) & 3))
        return {};
    const auto count = std::size_t(half(ram, descriptor + 12));
    const auto group = ram.subspan(start, end - start);
    if (count > 512 || count * file_header_size > group.size())
        return {};
    std::vector<MainObjectView> result;
    std::size_t expected = count * file_header_size;
    for (std::size_t i = 0; i < count; ++i) {
        const auto h = i * file_header_size;
        const auto offset = std::size_t(word(group, h + 8));
        const auto size = std::size_t(word(group, h + 12));
        const auto tag = word(group, h + 16);
        if (offset != expected || offset > group.size() || size > group.size() - offset || size % 4)
            return {};
        expected += size;
        const auto name = group.subspan(h, 8);
        const auto nul = std::ranges::find(name, u8(0));
        if (!std::all_of(nul, name.end(), [](u8 c) { return c == 0; }))
            continue;
        result.push_back({std::string(name.begin(), nul), tag, base + u32(start + offset),
                          group.subspan(offset, size)});
    }
    if (expected != group.size())
        return {};
    return result;
}
struct ArrayView {
    BasicArrayInfo info;
    u32 data_address;
    std::span<const u8> data;
};
std::vector<ArrayView> arrays(std::span<const u8> ram, u32 base, std::size_t root) {
    std::vector<ArrayView> result;
    for (const auto& object : main_objects(ram, base, root)) {
        const auto& id = object.id;
        const auto tag = object.tag;
        const auto payload = object.payload;
        if ((tag != 0x8a000002u && tag != 0x8c000002u) || payload.size() < 16)
            continue;
        const u32 rows = half(payload, 8);
        u32 file = 0, columns = 1;
        if (tag == 0x8a000002u) {
            // List files 1..6, list numbers 1..26. Do not infer an identity
            // for Ans, custom/internal objects or unrecognized names.
            if (id.size() < 6 || id.size() > 7 || id.front() < '1' || id.front() > '6' ||
                id.substr(1, 4) != "LIST" || id[5] == '0' || !rows || rows > 999)
                continue;
            unsigned number = 0;
            const auto parsed = std::from_chars(id.data() + 5, id.data() + id.size(), number);
            if (parsed.ec != std::errc{} || parsed.ptr != id.data() + id.size() || number < 1 ||
                number > 26)
                continue;
            file = u32(id.front() - '0');
        } else {
            if (id.size() != 5 || !id.starts_with("MAT_") || id.back() < 'A' || id.back() > 'Z' ||
                !rows || rows > 255)
                continue;
            columns = half(payload, 10);
            if (!columns || columns > 255)
                continue;
        }
        const auto plane = std::size_t(rows) * columns * 12;
        const auto data = payload.subspan(16);
        if (data.size() != plane && data.size() != 2 * plane)
            continue;
        const bool complex = data.size() == 2 * plane;
        if (std::ranges::any_of(result, [&](const auto& item) { return item.info.id == id; }))
            return {};
        result.push_back({{id, file, rows, columns, complex}, object.address + 16, data});
    }
    return result;
}
BasicArrayCell array_cell(const ArrayView& view, std::size_t index) {
    const auto record = view.data.subspan(index * 12, 12);
    const bool flagged = (record[0] & 0x80u) != 0;
    if (flagged && !view.info.complex_storage)
        return {};
    const auto real = basic_decimal::decode_basic_decimal(record, flagged);
    if (!real)
        return {};
    if (!flagged)
        return {real, std::nullopt};
    const auto plane = std::size_t(view.info.rows) * view.info.columns * 12;
    const auto imaginary =
        basic_decimal::decode_basic_decimal(view.data.subspan(plane + index * 12, 12), false);
    return imaginary ? BasicArrayCell{real, imaginary} : BasicArrayCell{};
}
// Match the native statement classifier and the independently observed caller.
// The branch displacement is decoded; versions need not share absolute PCs.
struct Dispatch {
    u32 pc, return_pc;
};
// CG passes the address of the source cursor in R4. Its first MOV.L
// dereferences that pointer into R5, before the classifier reads a token.
// Check both ends of the BSR, not an OS-version-specific PC.
std::optional<Dispatch> resolve_cg_dispatch(std::span<const u8> flash, u32 boot) {
    constexpr std::array<u16, 9> caller{0x0009, 0x6203, 0x6e2c, 0x60e3, 0x8802,
                                        0x8902, 0x60e3, 0x8837, 0x8b06};
    constexpr std::array<u16, 14> classifier{0x6542, 0x6250, 0x602c, 0x887f, 0x8d42,
                                             0x6603, 0xe4f7, 0x644c, 0x3640, 0x8909,
                                             0xe4f9, 0x644c, 0x3640, 0x8913};
    const auto end = std::min<std::size_t>(flash.size(), 0xb60000);
    const auto match = [&](std::size_t pos, const auto& ops) {
        for (auto op : ops) {
            if (half(flash, pos) != op)
                return false;
            pos += 2;
        }
        return true;
    };
    std::optional<Dispatch> result;
    for (std::size_t call = boot; call + 2 + caller.size() * 2 <= end; call += 2) {
        const auto op = half(flash, call);
        if ((op & 0xf000u) != 0xb000u || !match(call + 2, caller))
            continue;
        const int disp = (op & 0x800u) ? int(op & 0xfffu) - 4096 : int(op & 0xfffu);
        const auto entry = std::int64_t(call) + 4 + 2 * disp;
        if (entry < boot || u64(entry) + classifier.size() * 2 > end ||
            !match(std::size_t(entry), classifier))
            continue;
        if (result)
            return std::nullopt;
        result = Dispatch{ram_alias + u32(entry + 2), ram_alias + u32(call + 4)};
    }
    return result;
}
std::optional<Dispatch> resolve_dispatch(std::span<const u8> flash, u32 boot, bool sh3) {
    const auto end = std::min<std::size_t>(flash.size(), 0x250000);
    constexpr std::array<u16, 5> prefix{0x6442, 0x6240, 0x622c, 0x6023, 0x887f};
    constexpr std::array<u16, 9> suffix{0x6623, 0x8441, 0x8834, 0x8905, 0x8441,
                                        0x8835, 0x8902, 0x8441, 0x8836};
    std::optional<Dispatch> result;
    const auto match = [&](std::size_t i, auto words) {
        for (auto op : words) {
            if (half(flash, i) != op)
                return false;
            i += 2;
        }
        return true;
    };
    for (std::size_t i = std::size_t(boot) + 8; i + 32 <= end; i += 2) {
        if (sh3) {
            // SH3 loads the cursor from the interpreter context into R0.
            constexpr std::array<u16, 12> classifier{0x2fe6, 0x4f22, 0x6e43, 0x7ffc,
                                                     0x60e2, 0x6000, 0x600c, 0x887f,
                                                     0x8b0f, 0x62e2, 0x8421, 0x600c};
            if (!match(i, classifier) || half(flash, i + 24) != 0x8834)
                continue;
            const auto low = std::max<std::size_t>(boot, i > 4100 ? i - 4100 : 0);
            const auto high = std::min(end - 20, i + 4096);
            for (std::size_t call = low; call <= high; call += 2) {
                const auto op = half(flash, call);
                if ((op & 0xf000u) != 0xb000u)
                    continue;
                const int disp = (op & 0x800u) ? int(op & 0xfffu) - 4096 : int(op & 0xfffu);
                if (std::int64_t(call) + 4 + 2 * disp != std::int64_t(i) ||
                    !match(call + 2, std::array<u16, 7>{0x64c3, 0x6403, 0x604c, 0x8802, 0x1f02,
                                                        0x8929, 0x8837}))
                    continue;
                if (result)
                    return std::nullopt;
                result = Dispatch{ram_alias + u32(i + 10), ram_alias + u32(call + 4)};
            }
            continue;
        }
        if (!match(i, prefix) || (half(flash, i + 10) & 0xff00u) != 0x8f00u ||
            !match(i + 12, suffix))
            continue;
        const bool first = match(i - 8, std::array<u16, 4>{0x2fe6, 0x4f22, 0x7ffc, 0x6e43});
        const bool second = match(i - 6, std::array<u16, 3>{0x4f22, 0x7ff8, 0x1f41});
        if (!first && !second)
            continue;
        const auto entry = i - (first ? 8 : 6);
        // Only nearby direct BSRs can reach this helper. The caller consumes
        // the classifier result using its particular two-code test.
        const auto low = std::max<std::size_t>(boot, entry > 4100 ? entry - 4100 : 0);
        const auto high = std::min(end - 16, entry + 4096);
        for (std::size_t call = low; call <= high; call += 2) {
            const auto op = half(flash, call);
            if ((op & 0xf000u) != 0xb000u)
                continue;
            const int disp = (op & 0x800u) ? int(op & 0xfffu) - 4096 : int(op & 0xfffu);
            if (std::int64_t(call) + 4 + 2 * disp != std::int64_t(entry) ||
                !match(call + 4, std::array<u16, 5>{0x6e0c, 0x60e3, 0x8802, 0x8901, 0x8837}))
                continue;
            if (result)
                return std::nullopt;
            result = Dispatch{ram_alias + u32(i + 2), ram_alias + u32(call + 4)};
        }
    }
    return result;
}
// The PRGM application's native call site receives the result of the entire
// interpreter invocation (not the inner dispatcher, which returns between
// statements). Match the caller's result handling, including the error branch
// and its final code test. Do not assume a firmware version or absolute PC.
struct Lifecycle {
    u32 return_pc, error_pc;
};
// Locate the outer PRGM call separately from the per-statement dispatcher.
// R9 identifies the native result record relative to the caller's SP. The
// caller uses the same offset again when inspecting its error marker.
std::optional<Lifecycle> resolve_cg_lifecycle(std::span<const u8> flash, u32 boot) {
    const auto end = std::min<std::size_t>(flash.size(), 0xb60000);
    std::optional<Lifecycle> result;
    const auto op = [&](std::size_t pos) { return half(flash, pos); };
    for (std::size_t i = std::size_t(boot) + 38; i + 54 <= end; i += 2) {
        if (op(i - 4) != 0x4e0b || op(i - 2) != 0x349c || op(i) != 0x6e03 || op(i + 2) != 0x6103 ||
            op(i + 24) != 0x60e3 || op(i + 26) != 0x8801 || op(i + 28) != 0x8b01 ||
            op(i + 34) != 0x2ee8 || op(i + 36) != 0x8901 || (op(i - 38) & 0xff00u) != 0x9900 ||
            (op(i + 42) & 0xff00u) != 0x9000 || op(i + 44) != 0xe5f0 || op(i + 46) != 0x655c ||
            op(i + 48) != 0x06fc || op(i + 50) != 0x6063 || op(i + 52) != 0xc9f0)
            continue;
        const auto offset = i - 38 + 4 + 2 * (op(i - 38) & 255u);
        const auto check = i + 42 + 4 + 2 * (op(i + 42) & 255u);
        if (offset + 2 > end || check + 2 > end || offset != check || op(offset) >= 0x8000)
            continue;
        if (result)
            return std::nullopt;
        result = Lifecycle{ram_alias + u32(i), ram_alias + u32(i + 48)};
    }
    return result;
}
std::optional<Lifecycle> resolve_lifecycle(std::span<const u8> flash, u32 boot, bool sh3,
                                           bool giii) {
    const auto end = std::min<std::size_t>(flash.size(), 0x250000);
    const auto op = [&](std::size_t pos) { return half(flash, pos); };
    std::optional<Lifecycle> result;
    for (std::size_t i = std::size_t(boot) + 4; i + 40 <= end; i += 2) {
        if ((op(i - 4) & 0xf0ffu) != 0x400bu)
            continue;
        std::size_t branch = 0;
        if (sh3) {
            if (op(i) != 0x6403 || (op(i + 2) & 0xff00u) != 0xd800u ||
                (op(i + 4) & 0xff00u) != 0x9000u || (op(i + 6) & 0xff00u) != 0xd900u ||
                op(i + 8) != 0x02fe || (op(i + 10) & 0xff00u) != 0xda00u || op(i + 12) != 0x6043 ||
                op(i + 14) != 0x1f29 || op(i + 16) != 0x8801 || (op(i + 18) & 0xff00u) != 0x9b00u ||
                op(i + 20) != 0x3bfc || (op(i + 22) & 0xff00u) != 0x9d00u || op(i + 24) != 0x8d06 ||
                op(i + 26) != 0x3dfc || op(i + 28) != 0x8800 || op(i + 30) != 0x8b01)
                continue;
            branch = i + 32;
        } else {
            // Match both stack references as a pair. In 03.71 the SH7305
            // interpreter changed both the source displacement (shll2)
            // and the destination word in the PC-relative literal pool.
            const auto source = op(i + 2);
            const auto load = op(i + 8);
            const auto literal = i + 12 + 2 * (load & 0xffu);
            bool stack_slot = source == 0xe062 && load == 0x900a;
            if (giii) {
                if ((load & 0xff00u) != 0x9000u || literal + 2 > end)
                    continue;
                const auto dest_slot = op(literal);
                stack_slot = (source == 0xe062 && dest_slot == 0x0384) ||
                             (source == 0xe05c && dest_slot == 0x03a0);
            }
            if (op(i) != 0x6203 || op(i + 4) != 0x4008 || op(i + 6) != 0x01fe || !stack_slot ||
                op(i + 10) != 0x0f16 || op(i + 12) != 0x6023 || op(i + 14) != 0x8801 ||
                (op(i + 16) & 0xff00u) != 0x8900u || op(i + 18) != 0x2228 || op(i + 20) != 0x8b01)
                continue;
            branch = i + 22;
        }
        const auto bra = op(branch);
        if ((bra & 0xf000u) != 0xa000u || op(branch + 2) != 0x0009)
            continue;
        const int displacement = (bra & 0x800u) ? int(bra & 0xfffu) - 4096 : int(bra & 0xfffu);
        const auto dest = std::int64_t(branch) + 4 + 2 * displacement;
        if (dest < boot || u64(dest) + 160 > end)
            continue;
        std::optional<std::size_t> error;
        // SH3 already has the native error code in R4; SH4A loads it from
        // the application's stack before the same test. Both then branch
        // on zero and test a second status value on the no-error path.
        for (std::size_t j = std::size_t(dest); j < std::size_t(dest) + 128; j += 2) {
            if (op(j) != 0x2448 || (op(j + 2) & 0xff00u) != 0x8b00u)
                continue;
            const bool tail =
                sh3 ? (op(j + 4) & 0xff00u) == 0x9000u && op(j + 6) == 0x00fe && op(j + 8) == 0x8801
                    : op(j + 4) == 0x6013 && op(j + 6) == 0x8801 &&
                          (op(j - 4) & 0xff00u) == 0x9000u && op(j - 2) == 0x04fe;
            if (!tail)
                continue;
            if (error)
                return std::nullopt;
            error = j;
        }
        if (!error)
            continue;
        if (result)
            return std::nullopt;
        result = Lifecycle{ram_alias + u32(i), ram_alias + u32(*error)};
    }
    return result;
}
bool append_spelling(std::string& text, u16 code) {
    const auto entry =
        std::ranges::lower_bound(basic_tokens::entries, code, {}, &basic_tokens::Entry::code);
    if (entry == basic_tokens::entries.end() || entry->code != code)
        return false;
    text += entry->text;
    return true;
}
void append_token(std::string& text, u8 c) {
    constexpr char digits[] = "0123456789ABCDEF";
    if (c >= 32 && c < 127)
        text += char(c);
    else if (c == 0xed)
        text += "Prog ";
    else if (c == 0x0e)
        text += "->";
    else if (c == 0x89)
        text += '+';
    else if (c == 0x99 || c == 0x87)
        text += '-';
    else if (c == 0xa9)
        text += '*';
    else if (c == 0xb9)
        text += '/';
    else if (!append_spelling(text, c)) {
        text += "\\x";
        text += digits[c >> 4];
        text += digits[c & 15];
    }
}
std::vector<BasicStatement> statements(std::span<const u8> code) {
    std::vector<BasicStatement> result;
    std::string text;
    u32 offset = 0, line = 1;
    bool quoted = false, comment = false;
    const auto add = [&] {
        // Then is a structural token consumed by the native If handler,
        // not a separate statement-entry event.
        const bool breakable =
            offset + 1 >= code.size() || code[offset] != 0xf7 || code[offset + 1] != 0x01;
        if (!text.empty())
            result.push_back({offset, line, std::move(text), breakable});
        text.clear();
    };
    for (std::size_t i = 0; i + 1 < code.size(); ++i) {
        const auto c = code[i];
        if (extended(c) && i + 2 < code.size()) {
            if (c == 0xf7 && code[i + 1] <= 0x0e) {
                constexpr std::array<std::string_view, 15> controls{
                    "If ",    "Then",     "Else", "IfEnd",    "For ",   " To ",  " Step ", "Next",
                    "While ", "WhileEnd", "Do",   "LpWhile ", "Return", "Break", "Stop"};
                text += controls[code[++i]];
                continue;
            }
            if (c == 0x7f) {
                const auto token = code[i + 1];
                const std::string_view spelling = token == 0x40   ? "Mat "
                                                  : token == 0x46 ? "Dim "
                                                  : token == 0x50 ? "i"
                                                  : token == 0x51 ? "List "
                                                                  : std::string_view{};
                if (!spelling.empty()) {
                    text += spelling;
                    ++i;
                    continue;
                }
            }
            if (append_spelling(text, u16((u16(c) << 8) | code[i + 1]))) {
                ++i;
                continue;
            }
            // Unknown paired tokens are emitted as hex, including ASCII-valued
            // trailing bytes, to retain their unambiguous original encoding.
            constexpr char digits[] = "0123456789ABCDEF";
            for (u8 b : {c, code[++i]}) {
                text += "\\x";
                text += digits[b >> 4];
                text += digits[b & 15];
            }
            continue;
        }
        if (c == '"' && !comment)
            quoted = !quoted;
        if (c == '\'' && !quoted)
            comment = true;
        if (c == 0x0d || (!quoted && !comment && (c == ':' || c == 0x0c))) {
            if (c == 0x0c)
                append_token(text, c);
            add();
            offset = u32(i + 1);
            if (c == 0x0d) {
                ++line;
                quoted = false;
                comment = false;
            }
        } else
            append_token(text, c);
    }
    add();
    return result;
}
u32 source_line(std::span<const u8> code, u32 offset) {
    u32 line = 1;
    for (std::size_t i = 0; i < offset; ++i) {
        if (extended(code[i]) && i + 1 < offset)
            ++i;
        else if (code[i] == 0x0d)
            ++line;
    }
    return line;
}
} // namespace

namespace {
StorageFile main_archive(std::string name, std::string_view group, std::string_view folder,
                         std::span<const u8> native_name, u8 type, std::span<const u8> payload) {
    // Standard inverted container header, one 20-byte group header and
    // one 24-byte file header. The native payload includes its own padding.
    const u32 size = u32(payload.size()) + 76u;
    std::vector<u8> data(size);
    // A type-1 archive receives the internal program name, which may itself
    // happen to end in .g2m. It always uses a PROGRAM (G1M) header.
    const bool g2m = type != 1 && name.ends_with(".g2m");
    const std::array<u8, 14> signature{
        'U', 'S', 'B', 'P', 'o', 'w', 'e', 'r', u8(g2m ? 0x62 : 0x31), 0, 16, 0, 16, 0};
    for (std::size_t i = 0; i < signature.size(); ++i)
        data[i] = u8(~signature[i]);
    const auto be32 = [&](std::size_t offset, u32 value) {
        for (int i = 3; i >= 0; --i)
            data[offset++] = u8(value >> (i * 8));
    };
    data[14] = u8(~(size + 0x41u));
    data[15] = 0xfe;
    be32(16, ~size);
    data[20] = u8(~(size + 0xb8u));
    if (g2m)
        data[21] = 1;
    data[30] = 0xff;
    data[31] = 0xfe;
    std::ranges::copy(group, data.begin() + 32);
    be32(48, 1);
    std::ranges::copy(folder, data.begin() + 52);
    std::ranges::copy(native_name, data.begin() + 60);
    data[68] = type;
    be32(69, u32(payload.size()));
    std::ranges::copy(payload, data.begin() + 76);
    return {std::move(name), std::move(data)};
}
} // namespace
StorageFile detail::program_archive(const std::string& name, std::span<const u8> payload) {
    if (name.empty() || name.size() > 8)
        throw Fault("Invalid G1M program record");
    const auto* bytes = reinterpret_cast<const u8*>(name.data());
    return main_archive(name, "PROGRAM", "system", {bytes, name.size()}, 1, payload);
}
std::vector<StorageFile> Machine::main_memory_files() const {
    if (is_cg100_family(profile.id))
        return {};
    std::vector<StorageFile> result;
    const auto ram = std::span<const u8>(memory_.ram_);
    const auto base = profile.ram_base | ram_alias;
    const auto root = directory(ram, base);
    if (!root)
        return result;
    // CG keeps scalars in ILRAM, outside the monochrome ALPHAMEM layout.
    if (!profile.color_lcd) {
        const auto vars = inspect_basic_scalars(*this);
        if (vars.size() == 26) {
            const auto start = std::size_t(vars.front().address - base);
            constexpr std::array<u8, 8> alpha{'A', 'L', 'P', 'H', 'A', 'M', 'E', 'M'};
            if (start <= ram.size() && ram.size() - start >= 696)
                result.push_back(main_archive("ALPHAMEM.g1m", "ALPHA MEM", "$GLOBAL", alpha, 0,
                                              ram.subspan(start, 696)));
        }
    }
    for (const auto& program : programs(ram, base, *root)) {
        const auto start = std::size_t(program.address - base) - program_prefix;
        // The validated name is the first field of the native record.
        const auto header = std::size_t(program.native_name.data() - ram.data());
        const auto length = word(ram, header + 12);
        result.push_back(main_archive(program.name + ".g1m", "PROGRAM", "system",
                                      program.native_name, 1, ram.subspan(start, length)));
    }
    // Only BASIC program records have a validated interchange layout on CG.
    if (profile.color_lcd)
        return result;
    // The native application directories immediately precede "main".
    // GII Memory Manager exports their binary files as type FE. RUN-MAT
    // replay and input buffers are grouped under SYSTEM on the calculator.
    for (std::size_t index = 3; index <= *root / descriptor_size; ++index) {
        const auto bytes = ram.subspan(*root - index * descriptor_size, 8);
        if (bytes.front() != '@')
            break;
        const auto stop = std::ranges::find(bytes, u8(0));
        const auto printable = [](unsigned char c) {
            return c >= 32 && c < 127 && c != '/' && c != '\\';
        };
        if (!std::all_of(bytes.begin(), stop, printable) ||
            !std::all_of(stop, bytes.end(), [](u8 c) { return c == 0; }))
            break;
        const std::string folder(bytes.begin(), stop);
        for (const auto& object : main_objects(ram, base, *root, index)) {
            if ((object.tag >> 24) != 0xd4 || object.id.empty() ||
                !std::ranges::all_of(object.id, printable))
                continue;
            const auto* native_name = reinterpret_cast<const u8*>(object.id.data());
            result.push_back(main_archive(object.id + ".g2m",
                                          folder == "@RUNMAT" ? "SYSTEM" : folder, folder,
                                          {native_name, object.id.size()}, 0xfe, object.payload));
        }
    }
    for (const auto& object : main_objects(ram, base, *root)) {
        if (object.id.empty() ||
            !std::ranges::all_of(object.id, [](unsigned char c) { return c >= 32 && c < 127; }))
            continue;
        // Unknown record types are useful for inspection. Do not pass
        // their native RAM representation off as an interchange archive.
        result.push_back({object.id + ".bin", {object.payload.begin(), object.payload.end()}});
    }
    return result;
}

std::vector<StorageFile> Session::main_memory_files() const {
    const auto& source = machine();
    if (source.examination_mode())
        throw Fault("Storage is unavailable during examination mode.");
    auto result = source.main_memory_files();
    if (source.profile.color_lcd || source.uses_usb_mass_storage() ||
        !(source.storage_transfer_idle() || source.sh3_storage_idle()) ||
        source.serial_attached() || (source.usb() && source.usb()->attached()))
        return result;

    // SETUP is a fixed-size system area, outside the ordinary directories.
    // Get its location from the native setup-info call on a disposable
    // machine. The address differs across SH3, SH4A and OS builds.
    try {
        auto fork = storage_fork();
        auto& guest = fork.machine();
        const auto entry = inspect_bfile_abi(guest.flash_image()).dispatcher;
        const auto base = guest.profile.ram_base | ram_alias;
        const auto in_ram = [&](u32 address, u32 length) {
            return address >= base && u64(address) + length <= u64(base) + guest.profile.ram_bytes;
        };
        const auto scratch = guest.call_storage_os(entry, 0x0acd, {256}, {});
        if (!in_ram(scratch, 256) || (scratch & 3) ||
            guest.call_storage_os(entry, 0x03dc, {0, 0, scratch}, {}) != 0)
            return result;
        const auto info = fork.read_array(scratch, 42);
        const auto address = word(info, 32), length = word(info, 36);
        if (!name_at(info, 0, std::string_view{"SETUP.g1m\0", 10}) ||
            !name_at(info, 13, std::string_view{"$GLOBAL\0", 8}) ||
            !name_at(info, 22, std::string_view{"SETUP\0\0\0", 8}) || info[40] != 0x80 ||
            length != 100 || !in_ram(address, length))
            return result;
        result.push_back(main_archive("SETUP.g2m", "SETUP", "$GLOBAL",
                                      std::span(info).subspan(22, 8), 0x14,
                                      read_array(address, length)));
    } catch (const Fault&) {
        // A ROM with an incompatible dispatcher can still expose its RAM
        // directory. Never infer a SETUP address from a different ROM.
    }
    return result;
}

std::vector<BasicProgram> Machine::debug_basic_programs() const {
    if (is_cg100_family(profile.id))
        return {};
    const auto ram = std::span<const u8>(memory_.ram_);
    const auto base = profile.ram_base | ram_alias;
    const auto root = directory(ram, base);
    if (!root)
        return {};
    std::vector<BasicProgram> result;
    for (const auto& program : programs(ram, base, *root))
        result.push_back({program.name, sha256(program.code), program.address,
                          u32(program.code.size() - 1), statements(program.code)});
    return result;
}
namespace {
struct StringView {
    BasicString info;
    u32 address;
    std::span<const u8> bytes;
};
std::vector<StringView> string_views(std::span<const u8> ram, u32 base, std::size_t root) {
    constexpr char digits[] = "0123456789ABCDEF";
    std::vector<StringView> result;
    for (const auto& object : main_objects(ram, base, root)) {
        const auto& id = object.id;
        const auto bytes = object.payload;
        if (object.tag != 0x85000002u || !id.starts_with("STR") || id.size() < 4 || id.size() > 5 ||
            id[3] == '0' || bytes.empty() || bytes.size() > 4096)
            continue;
        u32 number = 0;
        const auto parsed = std::from_chars(id.data() + 3, id.data() + id.size(), number);
        if (parsed.ec != std::errc{} || parsed.ptr != id.data() + id.size() || number < 1 ||
            number > 20)
            continue;
        // Native string bytes are NUL-terminated and padded to four bytes.
        // Preserve paired characters, including an embedded zero second byte.
        std::size_t end = 0;
        while (end < bytes.size() && bytes[end]) {
            if (extended(bytes[end]) && end + 1 < bytes.size())
                ++end;
            ++end;
        }
        if (end == bytes.size() || !std::all_of(bytes.begin() + std::ptrdiff_t(end), bytes.end(),
                                                [](u8 c) { return c == 0; }))
            continue;
        if (std::ranges::any_of(result,
                                [number](const auto& item) { return item.info.number == number; }))
            return {};
        BasicString entry{number, u32(end), {}, {}};
        for (u8 c : bytes.first(end)) {
            entry.hex += digits[c >> 4];
            entry.hex += digits[c & 15];
            if (c == '\\')
                entry.value += "\\\\";
            else if (c >= 32 && c <= 126)
                entry.value += char(c);
            else {
                entry.value += "\\x";
                entry.value += digits[c >> 4];
                entry.value += digits[c & 15];
            }
        }
        result.push_back({std::move(entry), object.address, bytes.first(end)});
    }
    std::ranges::sort(result, {}, [](const auto& entry) { return entry.info.number; });
    return result;
}
bool printable_ascii(std::span<const u8> bytes) {
    return std::ranges::all_of(bytes, [](u8 c) { return c >= 32 && c <= 126; });
}
} // namespace
std::vector<BasicString> Machine::debug_basic_strings() const {
    const auto ram = std::span<const u8>(memory_.ram_);
    const auto base = profile.ram_base | ram_alias;
    const auto root = directory(ram, base);
    std::vector<BasicString> result;
    if (root)
        for (auto& view : string_views(ram, base, *root))
            result.push_back(std::move(view.info));
    return result;
}
void Machine::debug_basic_string_edit(u32 number, std::string_view expected_hex,
                                      std::string_view value) {
    if (serial_attached() || (usb() && usb()->attached()))
        throw Fault("Disconnect links before editing native strings");
    if (basic_execution_ && !basic_location())
        throw Fault("Pause at a native statement boundary before editing strings");
    const auto ram = std::span<const u8>(memory_.ram_);
    const auto base = profile.ram_base | ram_alias;
    const auto root = directory(ram, base);
    const auto views = root ? string_views(ram, base, *root) : std::vector<StringView>{};
    const auto found = std::ranges::find_if(
        views, [number](const auto& entry) { return entry.info.number == number; });
    if (found == views.end() || found->info.hex != expected_hex)
        throw Fault("Native string changed or is no longer recognized");
    const auto replacement = std::span(reinterpret_cast<const u8*>(value.data()), value.size());
    if (replacement.size() != found->bytes.size() || !printable_ascii(found->bytes) ||
        !printable_ascii(replacement))
        throw Fault("Only same-length printable ASCII strings can be edited");
    if (replacement.empty())
        return;
    const auto physical = found->address & 0x1fffffffu;
    if (std::ranges::any_of(debug_freezes(), [&](const auto& freeze) {
            const auto f = freeze.address & 0x1fffffffu;
            return freeze.memory_width && u64(f) < u64(physical) + replacement.size() &&
                   u64(physical) < u64(f) + freeze.memory_width;
        }))
        throw Fault("Remove overlapping memory freezes before editing");
    // Preserve the original object header, allocation, terminator and padding.
    debug_write_array(found->address, replacement);
}
std::vector<BasicArrayInfo> Machine::debug_basic_arrays() const {
    const auto ram = std::span<const u8>(memory_.ram_);
    const auto base = profile.ram_base | ram_alias;
    const auto root = directory(ram, base);
    std::vector<BasicArrayInfo> result;
    if (root)
        for (auto& view : arrays(ram, base, *root))
            result.push_back(std::move(view.info));
    return result;
}
BasicArray Machine::debug_basic_array(std::string_view id) const {
    const auto ram = std::span<const u8>(memory_.ram_);
    const auto base = profile.ram_base | ram_alias;
    const auto root = directory(ram, base);
    const auto views = root ? arrays(ram, base, *root) : std::vector<ArrayView>{};
    const auto found = std::ranges::find_if(views, [&](const auto& v) { return v.info.id == id; });
    if (found == views.end())
        throw Fault("Native list or matrix not recognized");
    BasicArray result{found->info, {}};
    const auto count = std::size_t(result.info.rows) * result.info.columns;
    result.cells.reserve(count);
    for (std::size_t i = 0; i < count; ++i)
        result.cells.push_back(array_cell(*found, i));
    return result;
}
void Machine::debug_basic_array_edit(std::string_view id, u32 row, u32 column,
                                     std::string_view real,
                                     std::optional<std::string_view> imaginary) {
    if (serial_attached() || (usb() && usb()->attached()))
        throw Fault("Disconnect links before editing native arrays");
    const auto ram = std::span<const u8>(memory_.ram_);
    const auto base = profile.ram_base | ram_alias;
    const auto root = directory(ram, base);
    const auto views = root ? arrays(ram, base, *root) : std::vector<ArrayView>{};
    const auto found = std::ranges::find_if(views, [&](const auto& v) { return v.info.id == id; });
    if (found == views.end() || !row || !column || row > found->info.rows ||
        column > found->info.columns)
        throw Fault("Native array cell not recognized");
    const auto index = std::size_t(row - 1) * found->info.columns + column - 1;
    const auto current = array_cell(*found, index);
    if (!current.real || current.imaginary.has_value() != imaginary.has_value())
        throw Fault("Only recognized array cells of the same numeric type can be edited");
    auto real_payload = basic_decimal::encode_basic_decimal(real);
    const auto imag_payload =
        imaginary ? basic_decimal::encode_basic_decimal(*imaginary) : std::array<u8, 9>{};
    const auto address = found->data_address + u32(index * 12);
    const auto plane = found->info.rows * found->info.columns * 12;
    // Validate both components first. Both addresses are in the validated RAM
    // payload. Do not allow an active memory freeze to overwrite an edit.
    const auto frozen = [&](u32 target) {
        const auto physical = target & 0x1fffffffu;
        return std::ranges::any_of(debug_freezes(), [&](const auto& freeze) {
            const auto f = freeze.address & 0x1fffffffu;
            return freeze.memory_width && u64(f) < u64(physical) + 9 &&
                   u64(physical) < u64(f) + freeze.memory_width;
        });
    };
    if (frozen(address) || (imaginary && frozen(address + plane)))
        throw Fault("Remove overlapping memory freezes before editing");
    if (imaginary)
        real_payload[0] |= 0x80u;
    debug_write_array(address, real_payload);
    if (imaginary)
        debug_write_array(address + plane, imag_payload);
}
void Machine::debug_basic_enable() {
    if (is_cg100_family(profile.id))
        throw Fault("Native BASIC dispatcher or program directory not recognized");
    if (serial_attached() || (usb() && usb()->attached()))
        throw Fault("Disconnect links before enabling BASIC debugging");
    if (basic_binding_)
        return;
    const auto dispatch = profile.color_lcd
                              ? resolve_cg_dispatch(flash_image(), profile.boot_bytes)
                              : resolve_dispatch(flash_image(), profile.boot_bytes,
                                                 profile.architecture == CpuArchitecture::sh3);
    const auto root = directory(memory_.ram_, profile.ram_base | ram_alias);
    if (!dispatch || !root)
        throw Fault("Native BASIC dispatcher or program directory not recognized");
    const auto lifecycle = profile.color_lcd
                               ? resolve_cg_lifecycle(flash_image(), profile.boot_bytes)
                               : resolve_lifecycle(flash_image(), profile.boot_bytes,
                                                   profile.architecture == CpuArchitecture::sh3,
                                                   profile.id == giii_sh4a_research.id);
    basic_binding_ =
        BasicBinding{dispatch->pc, dispatch->return_pc, *root, lifecycle ? lifecycle->return_pc : 0,
                     lifecycle ? lifecycle->error_pc : 0};
    observe_basic_execution();
}
void Machine::debug_basic_disable() noexcept {
    basic_binding_.reset();
    debug_basic_clear();
}
void Machine::debug_basic_clear() noexcept {
    basic_breakpoints_.clear();
    basic_step_ = BasicStep::resume;
    basic_step_depth_ = 0;
    basic_skip_cycle_.reset();
    basic_execution_.reset();
    basic_completion_.reset();
    basic_completion_stop_.reset();
}
void Machine::debug_basic_break(std::string_view name, u32 offset) {
    const auto catalog = debug_basic_programs();
    const auto program = std::ranges::find(catalog, name, &BasicProgram::name);
    if (program == catalog.end() ||
        !std::ranges::any_of(program->statements, [offset](const auto& statement) {
            return statement.offset == offset && statement.breakable;
        }))
        throw Fault("Select a recognized BASIC statement offset");
    const BasicBreakpoint point{program->name, program->digest, offset};
    const auto existing = std::ranges::find_if(
        basic_breakpoints_, [&](const auto& p) { return p.program == name && p.offset == offset; });
    if (existing != basic_breakpoints_.end()) {
        *existing = point;
        return;
    }
    if (basic_breakpoints_.size() >= 256)
        throw Fault("BASIC breakpoint limit reached (256)");
    debug_basic_enable();
    basic_breakpoints_.push_back(point);
}
void Machine::debug_basic_remove(std::string_view name, u32 offset) {
    std::erase_if(basic_breakpoints_,
                  [&](const auto& p) { return p.program == name && p.offset == offset; });
}
std::string_view basic_step_name(BasicStep step) noexcept {
    switch (step) {
    case BasicStep::into:
        return "into";
    case BasicStep::over:
        return "over";
    case BasicStep::out:
        return "out";
    case BasicStep::resume:
        return "resume";
    }
    return "resume";
}
void Machine::debug_basic_resume(bool next) {
    debug_basic_step(next ? BasicStep::into : BasicStep::resume);
}
void Machine::debug_basic_step(BasicStep step) {
    if (step == BasicStep::into)
        debug_basic_enable();
    const auto location = basic_location();
    std::size_t depth = 0;
    if (step == BasicStep::over || step == BasicStep::out) {
        if (!location || !(depth = basic_frames(*location).size()))
            throw Fault("Pause at a recognized BASIC call frame first");
        if (depth == 1 && (step == BasicStep::out || location->end))
            throw Fault("No caller or following statement at this BASIC location");
    }
    basic_completion_stop_.reset();
    basic_skip_cycle_ = location ? std::optional<u64>(cpu.cycles) : std::nullopt;
    basic_step_ = step;
    basic_step_depth_ = depth;
}
std::optional<BasicLocation> Machine::basic_location() const {
    if (!basic_binding_ || cpu.pc != basic_binding_->pc || cpu.pr != basic_binding_->return_pc)
        return std::nullopt;
    const auto cursor = cpu.r[profile.color_lcd                              ? 5
                              : profile.architecture == CpuArchitecture::sh3 ? 0
                                                                             : 4];
    for (const auto& program :
         programs(memory_.ram_, profile.ram_base | ram_alias, basic_binding_->directory)) {
        if (cursor >= program.address && u64(cursor - program.address) < program.code.size()) {
            const auto offset = cursor - program.address;
            return BasicLocation{program.name, offset, source_line(program.code, offset),
                                 offset + 1 == program.code.size()};
        }
    }
    return std::nullopt;
}
std::vector<BasicFrame> Machine::basic_frames(const BasicLocation& location) const {
    if (!basic_binding_)
        return {};
    constexpr u32 stride = 0x3c;
    const bool sh3 = profile.architecture == CpuArchitecture::sh3;
    const auto depth = cpu.r[profile.color_lcd ? 14 : sh3 ? 10 : 2];
    const auto current = cpu.r[sh3 ? 8 : 12];
    const auto ram_base = profile.ram_base | ram_alias;
    const auto ram = std::span<const u8>(memory_.ram_);
    // Validate all frame names and source pointers against the live catalog.
    if (!depth || depth > 64 || current < ram_base || (current & 3u) ||
        u64(current - ram_base) < u64(depth - 1) * stride ||
        u64(current - ram_base) + stride > ram.size())
        return {};
    const auto root = current - (depth - 1) * stride;
    if (profile.color_lcd) {
        const auto context = cpu.r[3];
        if (context < ram_base || u64(context - ram_base) + 8 > ram.size() ||
            word(ram, context - ram_base) != cpu.r[4] ||
            u64(word(ram, context - ram_base + 4)) + 4 != root)
            return {};
    } else if (!sh3 && u64(cpu.r[5]) + 4 != root)
        return {};
    if (sh3) {
        const auto context = cpu.r[4];
        if (context < ram_base || u64(context - ram_base) + 4 > ram.size() ||
            word(ram, context - ram_base) != cpu.r[0])
            return {};
    }
    const auto catalog = programs(ram, ram_base, basic_binding_->directory);
    std::vector<BasicFrame> frames;
    for (u32 index = 0; index < depth; ++index) {
        const auto pos = std::size_t(root - ram_base + index * stride);
        const auto source = word(ram, pos);
        const auto found = std::ranges::find(catalog, source, &ProgramView::address);
        if (found == catalog.end())
            return {};
        if (!std::ranges::equal(found->native_name, ram.subspan(pos + 8, 8)))
            return {};
        const bool top = index + 1 == depth;
        if (top && found->name != location.program)
            return {};
        const auto cursor = top ? u64(source) + location.offset : word(ram, pos + 4);
        if (cursor < source || cursor - source >= found->code.size())
            return {};
        const auto offset = u32(cursor - source);
        frames.push_back({found->name, offset, source_line(found->code, offset)});
    }
    return frames;
}
bool Machine::basic_breakpoint_hit() const {
    if (basic_completion_stop_ == cpu.cycles)
        return true;
    if ((basic_step_ == BasicStep::resume && basic_breakpoints_.empty()) || !basic_binding_ ||
        cpu.pc != basic_binding_->pc || cpu.pr != basic_binding_->return_pc ||
        basic_skip_cycle_ == cpu.cycles)
        return false;
    const auto location = basic_location();
    if (!location)
        return false;
    if (basic_step_ == BasicStep::into)
        return true;
    if (basic_step_ == BasicStep::over || basic_step_ == BasicStep::out) {
        const auto depth = basic_frames(*location).size();
        // Stop conservatively when the frame layout cannot be verified.
        if (!depth || (basic_step_ == BasicStep::over ? depth <= basic_step_depth_
                                                      : depth < basic_step_depth_))
            return true;
    }
    if (basic_breakpoints_.empty())
        return false;
    for (const auto& program :
         programs(memory_.ram_, profile.ram_base | ram_alias, basic_binding_->directory)) {
        if (program.name == location->program)
            return std::ranges::any_of(basic_breakpoints_, [&](const auto& p) {
                return p.program == program.name && p.offset == location->offset &&
                       p.digest == sha256(program.code);
            });
    }
    return false;
}
std::string_view basic_end_reason_name(BasicEndReason reason) noexcept {
    switch (reason) {
    case BasicEndReason::completed:
        return "completed";
    case BasicEndReason::stopped:
        return "stopped";
    case BasicEndReason::interrupted:
        return "interrupted";
    case BasicEndReason::error:
        return "error";
    case BasicEndReason::unknown:
        return "unknown";
    }
    return "unknown";
}
void Machine::finish_basic_execution(BasicEndReason reason, u32 return_code,
                                     std::optional<u32> error_code) {
    if (basic_execution_ && basic_execution_->last) {
        basic_completion_ =
            BasicCompletion{reason, std::move(basic_execution_->program),
                            std::move(*basic_execution_->last), return_code, error_code};
        if (basic_step_ != BasicStep::resume)
            basic_completion_stop_ = cpu.cycles;
        basic_step_ = BasicStep::resume;
        basic_step_depth_ = 0;
        basic_skip_cycle_.reset();
    }
    basic_execution_.reset();
}
void Machine::observe_basic_execution() {
    if (!basic_binding_ || !basic_binding_->application_return)
        return;
    const auto ret = basic_binding_->application_return;
    if (cpu.pc == ret - 4) {
        // The caller is observed before its JSR. Bind this invocation to its
        // stack pointer, and only report a result after a validated program
        // frame is observed inside it. Idle/menu execution is not a run.
        basic_execution_ = BasicExecution{cpu.r[15], {}, std::nullopt};
        basic_completion_.reset();
        basic_completion_stop_.reset();
        return;
    }
    if (!basic_execution_)
        return;
    auto& execution = *basic_execution_;
    if (cpu.pc == ret && cpu.pr == ret && cpu.r[15] == execution.caller_sp) {
        if (cpu.r[0] == 0 && execution.last) {
            execution.awaiting_error = true;
        } else {
            const auto reason = cpu.r[0] != 1             ? BasicEndReason::unknown
                                : execution.explicit_stop ? BasicEndReason::stopped
                                                          : BasicEndReason::completed;
            finish_basic_execution(reason, cpu.r[0]);
        }
        return;
    }
    if (execution.awaiting_error) {
        if (cpu.pc == basic_binding_->application_error && cpu.r[15] == execution.caller_sp &&
            (profile.color_lcd || cpu.pr == ret)) {
            // CG calls a display helper after the validated return, then reads
            // the result record with MOV.B @(R0,R15),R6. Observe the same bytes.
            auto code = cpu.r[4];
            if (profile.color_lcd) {
                const auto base = profile.ram_base | ram_alias;
                const auto pos = u64(execution.caller_sp) + cpu.r[0];
                code = pos >= base && pos + 2 <= u64(base) + memory_.ram_.size() &&
                               (memory_.ram_[pos - base] & 0xf0) == 0xf0
                           ? memory_.ram_[pos - base + 1]
                           : 0;
            }
            finish_basic_execution(code == 1 ? BasicEndReason::interrupted
                                   : code    ? BasicEndReason::error
                                             : BasicEndReason::unknown,
                                   0, code);
        }
        return;
    }
    if (cpu.pc != basic_binding_->pc || cpu.pr != basic_binding_->return_pc ||
        cpu.r[15] >= execution.caller_sp)
        return;
    const auto location = basic_location();
    if (!location)
        return;
    const auto frames = basic_frames(*location);
    if (frames.empty())
        return;
    if (execution.program.empty())
        execution.program = frames.front().program;
    if (execution.program != frames.front().program)
        return;
    // The last entry can be a callee or end marker. Recognize explicit Stop
    // only at its actual native statement entry, not in skipped source text.
    const auto cursor = cpu.r[profile.color_lcd                              ? 5
                              : profile.architecture == CpuArchitecture::sh3 ? 0
                                                                             : 4];
    const auto base = profile.ram_base | ram_alias;
    const auto offset = std::size_t(cursor - base);
    execution.explicit_stop = !location->end && offset < memory_.ram_.size() &&
                              memory_.ram_.size() - offset >= 2 && memory_.ram_[offset] == 0xf7 &&
                              memory_.ram_[offset + 1] == 0x0e;
    execution.last = location;
}
std::optional<BasicLocation> Machine::debug_basic_pending_statement() const {
    return debug_basic_step_pending() && basic_execution_ ? basic_execution_->last : std::nullopt;
}
BasicDebugInspection Machine::debug_basic_inspection() const {
    const auto location = basic_location();
    return {basic_binding_.has_value(),
            basic_step_ != BasicStep::resume,
            location,
            basic_breakpoints_,
            basic_step_,
            location ? basic_frames(*location) : std::vector<BasicFrame>{},
            basic_binding_ && basic_binding_->application_return != 0,
            basic_completion_,
            debug_basic_pending_statement()};
}
} // namespace emu98
