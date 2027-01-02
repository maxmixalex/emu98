#include "emu98/program_source.hpp"
#include "emu98/program_archive.hpp"
#include "basic_tokens.hpp"
#include "usb_msc.hpp"
#include <algorithm>
#include <charconv>
#include <limits>

namespace emu98 {
namespace {
bool pair_prefix(u16 byte) {
    return byte == 0x7f || byte == 0xe5 || byte == 0xe6 || byte == 0xe7 || byte == 0xf7 ||
           byte == 0xf9;
}
std::string_view token_word(u16 code) {
    const auto& table = basic_tokens::entries;
    const auto it = std::ranges::lower_bound(table, code, {}, &basic_tokens::Entry::code);
    return it == table.end() || it->code != code ? std::string_view{} : it->text;
}
struct Context {
    bool literal = false, comment = false, escaped = false, unary = true, subscript = false;
    void consume(u16 token) {
        // The PRGM comment delimiter runs to the next statement boundary,
        // not necessarily to the end of the physical line (User's Guide 8-10).
        if (token == 13 || (!literal && (token == ':' || token == 0x0c))) {
            *this = {};
            return;
        }
        const bool escape = escaped;
        escaped = literal && token == '\\' && !escaped;
        if (token == '"' && !comment && !escape)
            literal = !literal;
        if (token == '\'' && !literal)
            comment = true;
        if (token == ' ')
            return;
        // A List or Mat subscript like List 25[J] must not turn into the
        // atomic conversion unit [J] (joules). Other contexts still accept it.
        subscript =
            token == 0x7f51 || token == 0x7f40 ||
            (subscript && ((token >= '0' && token <= '9') || (token >= 'A' && token <= 'Z')));
        // The calculator has distinct unary and subtraction keys. Commands
        // such as sin, Pol( and Step end in a space or opening parenthesis
        // within the command token, before the first operand is read.
        unary = token == '(' || token == '[' || token == '{' || token == ',' || token == ':' ||
                token == '=' || token == '<' || token == '>' || token == 0x0c ||
                (0x0e <= token && token <= 0x13) || token == 0x86 || token == 0x87 ||
                token == 0x89 || token == 0x96 || token == 0x99 || token == 0xa5 || token == 0xa8 ||
                token == 0xa9 || token == 0xb5 || token == 0xb9;
        if (!unary && token >= 0x7f) {
            const auto word = token_word(token);
            unary = word.ends_with('(') || word.ends_with(' ');
        }
    }
};
struct Match {
    u16 code;
    std::size_t length;
};
// U+002D is an ASCII hyphen in strings, the negation key at the start of
// an expression and subtraction after an operand. These explicit spellings
// also distinguish native operator tokens in comments and quoted Prog names.
constexpr basic_tokens::Entry aliases[] = {
    {0x87, "﹣"},
    {0x89, "＋"},
    {0x99, "−"},
    {0xa8, "＾"},
    {0xab, "！"},
    // Old archives use the legacy CAT sequence for list minimum. Modern
    // 9860 programs use 7F99 for the ordinary spelling "Min(".
    {0x7f2d, "\\Min("},
    // Printable spellings for conversion arrows, permutation and combination
    // symbols and recurrence subscripts used in linear PRGM examples.
    {0x7f4a, "List->Mat("},
    {0x7f4b, "Mat->List("},
    {0xf937, "Exp>Str("},
    {0x88, "nPr"},
    {0x98, "nCr"},
    {0x7fa1, "an+1"},
    {0x7fa8, "bn+1"},
    {0xa7, "\\ Not "},
};
using Dictionary = std::array<std::vector<basic_tokens::Entry>, 256>;
const Dictionary& dictionary() {
    static const auto table = [] {
        Dictionary values;
        auto add = [&](u16 code, std::string_view word) {
            values[u8(word.front())].push_back({code, word});
        };
        // Bitwise Not (A7) and logical Not (7FB3) display alike. Prefer
        // the latter for arithmetic and preserve CAT's explicit bitwise spelling.
        add(0x7fb3, "Not ");
        for (const auto& [code, word] : basic_tokens::entries) {
            // 0xb5 displays as 10 but denotes the ten-to-a-power key.
            // Ordinary decimal input must always retain both digits.
            if (code == 0xb5)
                continue;
            // Prefixes, ASCII characters and SI modifiers can share spellings.
            if (word.empty() || word.find_first_of("\r\n") != std::string_view::npos ||
                (word.size() == 1 && u8(word.front()) < 128) || (code < 256 && pair_prefix(code)))
                continue;
            add(code, word);
        }
        // Operator aliases participate in longest-match selection: *Row
        // and *Row+ must win over * just as != must win over !.
        add(0x89, "+");
        add(0xa9, "*");
        add(0xb9, "/");
        add(0xa8, "^");
        add(0xab, "!");
        add(0x0e, "->");
        add(0x10, "<=");
        add(0x11, "!=");
        add(0x11, "<>");
        add(0x12, ">=");
        add(0x13, "=>");
        for (const auto& [code, word] : aliases)
            add(code, word);
        add(0xf701, "Then");
        add(0xf702, "Else");
        for (auto& words : values)
            std::stable_sort(words.begin(), words.end(), [](const auto& a, const auto& b) {
                return a.text.size() > b.text.size();
            });
        return values;
    }();
    return table;
}
Match lex(std::string_view text, Context state) {
    const auto c = u8(text.front());
    if (text.starts_with("\\x{")) {
        const auto end = text.find('}', 3);
        if (end == 5 || end == 7) {
            u16 token = 0;
            const auto* last = text.data() + end;
            const auto result = std::from_chars(text.data() + 3, last, token, 16);
            if (result.ec == std::errc{} && result.ptr == last && token &&
                (end == 7 ? pair_prefix(token >> 8) : !pair_prefix(token)))
                return {token, end + 1};
        }
        return {};
    }
    if (c == '\n' || c == '\r')
        return {13, text.starts_with("\r\n") ? 2u : 1u};
    if (c == '\t')
        return {' ', 1};
    const bool expression = !state.comment && !state.literal;
    if (expression && c == '[' && state.subscript)
        return {'[', 1};
    if (expression || c >= 128)
        for (const auto& [token, word] : dictionary()[c])
            if (text.starts_with(word))
                return {token, word.size()};
    if (expression && c == '-')
        return {u16(state.unary ? 0x87 : 0x99), 1};
    if (c >= 32 && c < 127)
        return {c, 1};
    return {};
}
std::string escape(u16 code) {
    constexpr std::string_view hex = "0123456789ABCDEF";
    std::string out = "\\x{";
    for (int shift = code > 255 ? 12 : 4; shift >= 0; shift -= 4)
        out.push_back(hex[(code >> shift) & 15]);
    return out + "}";
}
std::string spelling(u16 code) {
    if (code == 13)
        return "\n";
    if (code >= 32 && code < 127)
        return std::string(1, char(code));
    const auto word = token_word(code);
    if (!word.empty())
        return std::string(word);
    const auto alt = std::ranges::find(aliases, code, &basic_tokens::Entry::code);
    return alt == std::end(aliases) ? escape(code) : std::string(alt->text);
}
} // namespace
std::vector<BasicToken> basic_tokens_in(std::string_view text) {
    std::vector<BasicToken> tokens;
    Context state;
    int offset = 0;
    while (!text.empty()) {
        auto [code, len] = lex(text, state);
        if (!len) {
            len = 1;
            while (len < text.size() && (u8(text[len]) & 0xc0) == 0x80)
                ++len;
        } else
            state.consume(code);
        const int start = offset;
        for (const auto c : text.substr(0, len))
            if ((u8(c) & 0xc0) != 0x80)
                offset += u8(c) >= 0xf0 ? 2 : 1;
        tokens.push_back({start, offset, code});
        text.remove_prefix(len);
    }
    return tokens;
}
std::vector<u8> basic_code(std::string_view text) {
    std::vector<u8> code;
    Context state;
    unsigned line = 1, col = 1;
    while (!text.empty()) {
        const auto [token, len] = lex(text, state);
        if (!len)
            throw SourceError(line, col,
                              "This character or token cannot be stored in Casio BASIC.");
        if (token > 255)
            code.push_back(u8(token >> 8));
        code.push_back(u8(token));
        if (code.size() > 65532 - 11)
            throw SourceError(line, col, "The BASIC program is too large.");
        state.consume(token);
        for (auto ch : text.substr(0, len))
            if ((u8(ch) & 0xc0) != 0x80)
                ++col;
        if (token == 13) {
            ++line;
            col = 1;
        }
        text.remove_prefix(len);
    }
    return code;
}
std::string basic_source(std::span<const u8> code) {
    struct Item {
        u16 token;
        Context before;
        std::string word;
    };
    std::vector<Item> items;
    Context state;
    for (std::size_t i = 0; i < code.size() && code[i]; ++i) {
        u16 token = code[i];
        if (pair_prefix(token)) {
            if (++i >= code.size())
                throw Fault("Invalid G1M program record");
            token = u16(token * 256 + code[i]);
        }
        items.push_back({token, state, spelling(token)});
        state.consume(token);
    }
    // A longer spelling may straddle two tokens. Work backwards so that
    // editing one line never retokenizes an unrelated part of an archive.
    std::string look;
    for (auto it = items.rbegin(); it != items.rend(); ++it) {
        auto candidate = it->word + look;
        const auto match = candidate.empty() ? Match{} : lex(candidate, it->before);
        if (match.code != it->token || match.length != it->word.size()) {
            const auto alt = std::ranges::find(aliases, it->token, &basic_tokens::Entry::code);
            it->word = escape(it->token);
            if (alt != std::end(aliases)) {
                const auto other = lex(std::string(alt->text) + look, it->before);
                if (other.code == it->token && other.length == alt->text.size())
                    it->word = alt->text;
            }
        }
        look.insert(0, it->word);
        if (look.size() > 64)
            look.resize(64);
    }
    std::string text;
    for (const auto& item : items)
        text += item.word;
    return text;
}
std::vector<BasicSource> open_basic_archive(std::span<const u8> archive) {
    const auto records = detail::editor_records(archive);
    std::vector<BasicSource> result;
    std::size_t cursor = 32;
    u32 remaining = 0;
    for (const auto& p : records) {
        if (!remaining) {
            for (auto b : archive.subspan(cursor + 16, 4))
                remaining = (remaining << 8) | b;
            cursor += 20;
        }
        // Other records stay in the original buffer. Advance over them even
        // when the following program belongs to a different PROGRAM group.
        if (p.type == 1)
            result.push_back({p.name, basic_source(archive.subspan(cursor + 34, p.size - 10)),
                              cursor, p.size + 24});
        cursor += p.size + 24;
        --remaining;
    }
    if (result.empty())
        throw Fault(
            "This archive contains non-program data. Import it into storage memory instead.");
    return result;
}
StorageFile make_basic_program(std::string_view name, std::string_view source) {
    const auto code = basic_code(source);
    std::vector<u8> payload((code.size() + 14) & ~std::size_t(3));
    std::ranges::copy(code, payload.begin() + 10);
    auto file = detail::program_archive(detail::native_program_name(name), payload);
    file.name = std::string(name) + ".g1m";
    return file;
}
StorageFile edit_basic_archive(const StorageFile& archive, std::size_t index,
                               std::string_view source, std::string_view name) {
    const auto programs = open_basic_archive(archive.data);
    if (index >= programs.size())
        throw Fault("Invalid G1M program record");
    const auto& p = programs[index];
    if (name.empty())
        name = p.name;
    if (name != p.name)
        for (const auto& other : programs)
            if (other.name == name)
                throw Fault("A program with this name already exists");
    auto result = archive;
    auto& b = result.data;
    if (p.source == source) {
        // A rename changes just the name field, including when the original
        // program has noncanonical padding or tokens.
        if (name != p.name) {
            const auto native = detail::native_program_name(name);
            auto field = b.begin() + std::ptrdiff_t(p.record + 8);
            std::fill_n(field, 8, u8{});
            std::ranges::copy(native, field);
            (void)detail::editor_records(b);
        }
        return result;
    }
    const auto replacement = make_basic_program(name, source);
    auto first = b.begin() + std::ptrdiff_t(p.record);
    first = b.erase(first, first + std::ptrdiff_t(p.size));
    b.insert(first, replacement.data.begin() + 52, replacement.data.end());
    if (b.size() > std::numeric_limits<u32>::max())
        throw Fault("Main memory archive batch is too large");
    const auto size = u32(b.size());
    b[14] = u8(~(size + 0x41u));
    for (unsigned j = 0; j < 4; ++j)
        b[16 + j] = u8(~size >> (24 - 8 * j));
    b[20] = u8(~(size + 0xb8u));
    (void)detail::editor_records(b);
    return result;
}
} // namespace emu98
