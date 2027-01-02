#include "main_archive.hpp"
#include "emu98/program_source.hpp"
#include "emu98/program_font.hpp"
#include "emu98/program_archive.hpp"
#include "../core/basic_tokens.hpp"
#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>

using namespace emu98;
namespace {
void check(bool valid, const char* message) {
    if (!valid)
        throw Fault(message);
}
template <class Action> void invalid(Action action) {
    try {
        action();
    } catch (const Fault&) {
        return;
    }
    throw Fault("Invalid BASIC data was accepted");
}
void expect_bytes(std::string_view text, std::initializer_list<u8> bytes) {
    const auto code = basic_code(text);
    if (!std::ranges::equal(code, bytes)) {
        std::cerr << text << '\n';
        throw Fault("Unexpected native token encoding");
    }
    check(basic_code(basic_source(code)) == code, "BASIC canonical source does not round-trip");
}
void tokens() {
    constexpr unsigned base = 0x200, e7 = base + 2048, pool = 64;
    std::vector<u8> rom(base + 5 * 2048 + 24);
    auto pointer = [&](unsigned at, unsigned offset) {
        for (unsigned i = 0; i < 4; ++i)
            rom[at + i] = u8((0x80000000u + offset) >> (24 - 8 * i));
    };
    pointer(pool - 60, base);
    pointer(pool, e7);
    pointer(pool + 4, e7 + 2048);
    pointer(pool + 8, e7 + 2056);
    pointer(pool + 12, e7 + 4104);
    pointer(pool + 16, e7 + 6152);
    pointer(pool + 28, e7 + 8200);
    rom[base + 'A' * 8] = rom[base + '0' * 8] = 128;
    for (const auto& cell : basic_tokens::cells) {
        auto page = cell.character >> 8;
        auto off = page == 0 ? base : (page == 0xe6 ? e7 + 2056 : e7 + 4104);
        rom[off + (cell.character & 255) * 8] = 0x84;
    }
    const ProgramFont font(rom);
    for (const auto& cell : basic_tokens::cells)
        check(!font.columns(cell.token).empty() &&
                  font.columns(cell.token) == font.columns(cell.character),
              "Display token must follow the ROM glyph page");
    expect_bytes("θπ→A", {0xce, 0xd0, 0x0e, 'A'});
    expect_bytes("▷▹", {0xe6, 0xae, 0xe6, 0x9f});
    constexpr unsigned page_e6 = e7 + 2056;
    rom[page_e6 + 0x9f * 8] = 0x40;
    const ProgramFont shared_triangle(rom);
    check(!shared_triangle.columns(0xe6ae).empty() &&
              shared_triangle.columns(0xe6ae) == shared_triangle.columns(0xe69f),
          "Use the ROM triangle for a missing right triangle");
    rom[page_e6 + 0xae * 8] = 0x80;
    const ProgramFont distinct_triangle(rom);
    check(distinct_triangle.columns(0xe6ae).size() == 6 &&
              distinct_triangle.columns(0xe6ae).front() == 1 &&
              distinct_triangle.columns(0xe6ae) != distinct_triangle.columns(0xe69f),
          "Prefer a dedicated right triangle when present");

    // Older G and FD10 dispatchers differ in page count and literal spacing.
    for (const bool fd : {false, true}) {
        std::ranges::fill(rom, u8{});
        constexpr unsigned table = 96;
        const auto next = fd ? e7 + 2048 : e7 + 8;
        const auto symbols = next + (fd ? 16 : 8);
        const auto slot = fd ? table + 4 : table;
        pointer(table - (fd ? 72 : 60), base);
        pointer(table, e7);
        pointer(table + 4, next);
        pointer(table + 8, next + 8);
        if (fd)
            pointer(table + 12, symbols);
        pointer(slot + 12, symbols + 2048);
        pointer(slot + 16, symbols + 4096);
        pointer(slot + 28, symbols + 6144);
        rom[base + 'A' * 8] = rom[base + '0' * 8] = 128;
        rom[symbols + 0x47 * 8] = 0x80;
        const ProgramFont other(rom);
        check(other.available() && other.columns(0xce) == std::vector<u8>({1, 0, 0, 0, 0, 0}),
              "G and FD10 font page dispatch");
        rom[symbols + 6144] = 1;
        check(!ProgramFont(rom).available(), "Reject corrupt alternate page layout");
    }
    // Check the native bytes, not the spelling. Several pairs share a glyph,
    // and some text becomes a longer token if followed by another command.
    std::vector<u8> joined;
    for (const auto& entry : basic_tokens::entries) {
        std::vector<u8> one;
        if (entry.code > 255)
            one.push_back(u8(entry.code >> 8));
        one.push_back(u8(entry.code));
        if (basic_code(basic_source(one)) != one) {
            std::cerr << "Token " << entry.code << '\n';
            throw Fault("BASIC token round-trip");
        }
        joined.insert(joined.end(), one.begin(), one.end());
    }
    check(basic_code(basic_source(joined)) == joined, "Adjacent BASIC tokens");
    for (const u8 opener : {u8('"'), u8('\'')}) {
        auto quoted = joined;
        quoted.insert(quoted.begin(), opener);
        check(basic_code(basic_source(quoted)) == quoted, "Tokens in strings and comments");
    }
    for (const auto prefix : {0x7f, 0xe5, 0xe6, 0xe7, 0xf7, 0xf9}) {
        std::vector<u8> all_pairs;
        for (unsigned i = 0; i < 256; ++i) {
            all_pairs.push_back(u8(prefix));
            all_pairs.push_back(u8(i));
        }
        check(basic_code(basic_source(all_pairs)) == all_pairs, "Unknown and zero-suffixed tokens");
        invalid([&] { (void)basic_source(std::array{u8(prefix)}); });
    }
    const std::vector<u8> overlapping{'I', 'f', ' ',  '1', '0', '0', '-', '>',
                                      'A', 13,  '\\', 'x', '{', '3', '1', '}'};
    check(basic_code(basic_source(overlapping)) == overlapping, "Accidental command or escape");
    expect_bytes("π×2→A\r\nA²◢\r√9÷3",
                 {0xd0, 0xa9, '2', 0x0e, 'A', 13, 'A', 0x8b, 0x0c, 13, 0x86, '9', 0xb9, '3'});
    expect_bytes("'A-B:2->C", {'\'', 'A', '-', 'B', ':', '2', 0x0e, 'C'});
    expect_bytes("'A◢-2->C", {'\'', 'A', 0x0c, 0x87, '2', 0x0e, 'C'});
    expect_bytes(R"("A\"B:-C":2->D)",
                 {'"', 'A', '\\', '"', 'B', ':', '-', 'C', '"', ':', '2', 0x0e, 'D'});
    expect_bytes("Not (A=3)", {0x7f, 0xb3, '(', 'A', '=', '3', ')'});
    expect_bytes("\\ Not 1", {0xa7, '1'});
    expect_bytes("5nPr2:5nCr2", {'5', 0x88, '2', ':', '5', 0x98, '2'});
    expect_bytes("List->Mat(Mat->List(Exp>Str(", {0x7f, 0x4a, 0x7f, 0x4b, 0xf9, 0x37});
    expect_bytes("an+1:bn+1", {0x7f, 0xa1, ':', 0x7f, 0xa8});
    expect_bytes("If A<=2=>3->B", {0xf7, 0, 'A', 0x10, '2', 0x13, '3', 0x0e, 'B'});
    expect_bytes("A!=B:A≥B:A≤B:A≠B",
                 {'A', 0x11, 'B', ':', 'A', 0x12, 'B', ':', 'A', 0x10, 'B', ':', 'A', 0x11, 'B'});
    // A literal program-name minus uses the subtraction key even in a
    // quoted name. Neither ASCII '-' nor unary 0x87 may replace it.
    const std::array<u8, 9> subroutine{0xed, '"', 0x99, 0x99, 'I', 'T', 'O', 'S', '"'};
    check(basic_source(subroutine) == "Prog \"−−ITOS\"", "Subroutine name uses native minus");
    expect_bytes("Prog \"−−ITOS\"", {0xed, '"', 0x99, 0x99, 'I', 'T', 'O', 'S', '"'});
    expect_bytes("\"-−﹣!！+＋\"", {'"', '-', 0x99, 0x87, '!', 0xab, '+', 0x89, '"'});
    expect_bytes("List 25[J]", {0x7f, 0x51, '2', '5', '[', 'J', ']'});
    expect_bytes("5[J]", {'5', 0xe7, 0xf2});
    expect_bytes("\\Min(Min(", {0x7f, 0x2d, 0x7f, 0x99});
    expect_bytes("A<>B", {'A', 0x11, 'B'});
    expect_bytes("*Row 2,A,1", {0x7f, 0x42, '2', ',', 'A', ',', '1'});
    expect_bytes("*Row+ 3,B,2,4", {0x7f, 0x43, '3', ',', 'B', ',', '2', ',', '4'});
    expect_bytes(R"("*Row ")", {'"', '*', 'R', 'o', 'w', ' ', '"'});
    expect_bytes("A^2+3*4/2!", {'A', 0xa8, '2', 0x89, '3', 0xa9, '4', 0xb9, '2', 0xab});
    expect_bytes("\"If 1+2->A\"\n'1+2->A\n\t1+2",
                 {'"',  'I', 'f', ' ', '1', '+', '2', '-', '>', 'A', '"',  13,
                  '\'', '1', '+', '2', '-', '>', 'A', 13,  ' ', '1', 0x89, '2'});
    expect_bytes(R"(\x{01}\x{7f00}\x{F700}\x{E5ff})", {0x01, 0x7f, 0, 0xf7, 0, 0xe5, 0xff});
    expect_bytes("10→A:100", {'1', '0', 0x0e, 'A', ':', '1', '0', '0'});
    expect_bytes("{-1, -2}→A:[-3]-4", {'{', 0x87, '1', ',', ' ', 0x87, '2', '}', 0x0e, 'A', ':',
                                       '[', 0x87, '3', ']', 0x99, '4'});
    expect_bytes("For -1→I To -3 Step -1",
                 {0xf7, 4, 0x87, '1', 0x0e, 'I', 0xf7, 5, 0x87, '3', 0xf7, 6, 0x87, '1'});
    expect_bytes("A>=-2:sin -3", {'A', 0x12, 0x87, '2', ':', 0x81, 0x87, '3'});
}
void errors() {
    for (const auto* text : {R"(\x{00})", R"(\x{7f})", R"(\x{1234})", R"(\x{ZZ})", R"(\x{01)",
                             R"(\x{e5000})", "\xff", "\x1b"}) {
        invalid([&] { (void)basic_code(text); });
    }
    try {
        (void)basic_code("π\r\nθ²🙂");
        throw Fault("Unrepresentable character accepted");
    } catch (const SourceError& e) {
        check(e.line == 2 && e.column == 3, "Source coordinates must count Unicode characters");
    }
    for (const auto* name : {"", "123456789", "A\nB", "🙂"})
        invalid([&] { (void)make_basic_program(name, "1"); });
    const std::string limit(65532 - 11, '1');
    const auto largest = make_basic_program("LIMIT", limit);
    check(open_basic_archive(largest.data).front().source == limit, "Largest aligned G1M program");
    invalid([&] { (void)make_basic_program("LIMIT", limit + "1"); });
    const auto suffix = make_basic_program("A.g2m", "10");
    check(open_basic_archive(suffix.data).front().name == "A.g2m",
          "Native name is independent of archive type");
    auto file = make_basic_program("EMPTY", "");
    check(open_basic_archive(file.data).front().source.empty(), "Empty program");
    invalid([&] { (void)edit_basic_archive(file, 1, "1"); });
    file.data[76] = 1;
    invalid([&] { (void)open_basic_archive(file.data); });
    file.data.pop_back();
    invalid([&] { (void)open_basic_archive(file.data); });
}
std::span<const u8> record(const StorageFile& file, const BasicSource& item) {
    return std::span<const u8>(file.data).subspan(item.record, item.size);
}
std::size_t archive_roundtrip(const StorageFile& file) {
    const auto before = open_basic_archive(file.data);
    check(!before.empty(), "No programs found");
    for (std::size_t index = 0; index < before.size(); ++index) {
        const auto& item = before[index];
        const auto code = basic_code(item.source);
        const auto native = record(file, item).subspan(34);
        check(code.size() < native.size() && std::ranges::equal(code, native.first(code.size())) &&
                  native[code.size()] == 0,
              "Original program bytes");
        check(edit_basic_archive(file, index, item.source).data == file.data,
              "Unchanged archive must stay byte-identical");
        const auto changed = edit_basic_archive(file, index, "If A<2\nThen 9→A\nIfEnd\nA◢");
        const auto after = open_basic_archive(changed.data);
        check(changed.name == file.name && after.size() == before.size(),
              "Edited archive identity and count");
        for (std::size_t i = 0; i < before.size(); ++i) {
            check(after[i].name == before[i].name, "Program order and names");
            if (i == index)
                check(after[i].source == "If A<2\nThen 9→A\nIfEnd\nA◢",
                      "Selected program was not saved");
            else
                check(std::ranges::equal(record(file, before[i]), record(changed, after[i])),
                      "Unselected program changed");
        }
    }
    return before.size();
}
void mixed_archives() {
    auto g2 = main_archive_tests::extended();
    const auto extra = inspect_g1m_records(g2.data);
    check(extra.size() == 2 && extra[0].folder == "main" && extra[0].group == "VCT A" &&
              extra[0].type == 6 && extra[1].type == 4 && extra[1].name == "STR12" &&
              extra[1].group == "STRING 12",
          "G2M vector/string slots and archive groups");
    invalid([&] { (void)open_basic_archive(g2.data); });
    g2.data[60] = 'M';
    invalid([&] { (void)inspect_g1m_records(g2.data); });
    std::vector<StorageFile> batch;
    std::vector<ProgramSelection> selections;
    for (std::size_t i = 0; i < 65; ++i) {
        auto name = "Q" + std::to_string(i);
        batch.push_back(make_basic_program(name, "1"));
        selections.push_back({i, 0, name});
    }
    const auto many = select_program_archive(batch, selections);
    check(inspect_g1m_records(many.data).size() == 65,
          "Archive picker truncated a multi-file batch");
    const auto bundle = main_archive_tests::mixed();
    const auto records = inspect_g1m_records(bundle.data);
    check(records.size() == 6 && records[0].type == 1 && records[1].name == "1LIST1" &&
              records[2].type == 5 && records[2].name == "1LIST2" && records[3].name == "2LIST1" &&
              records[4].type == 6 && records[4].size == 28 && records[5].type == 7 &&
              records[5].name == "PICT1" && records[5].size == 2048,
          "Mixed G1M group and native record identities");
    // A BASIC editor must not silently discard other records on save.
    const auto programs = open_basic_archive(bundle.data);
    check(programs.size() == 1 && programs.front().name == "MIX", "Locate programs in mixed G1M");
    invalid([&] { (void)inspect_g1m_programs(bundle.data); });
    const auto updated = edit_basic_archive(bundle, 0, "10→X\nX◢", "RENAMED");
    const auto tail = [](const StorageFile& f) {
        const auto p = open_basic_archive(f.data).front();
        return std::span(f.data).subspan(p.record + p.size);
    };
    check(std::ranges::equal(tail(bundle), tail(updated)), "Keep G1M lists, matrices and pictures");
    const std::array inputs{main_archive_tests::extended(), bundle, make_basic_program("END", "1")};
    const std::array order{ProgramSelection{0, 0, "VCT_A"}, ProgramSelection{1, 0, "MIX"},
                           ProgramSelection{0, 1, "STR12"}, ProgramSelection{2, 0, "END"}};
    const auto data = select_program_archive(inputs, order);
    const auto middle = edit_basic_archive(data, 0, "2", "FIRST");
    const auto last = edit_basic_archive(middle, 1, "3→A", "LAST");
    const auto result = open_basic_archive(last.data);
    check(result.size() == 2 && result[0].name == "FIRST" && result[0].source == "2" &&
              result[1].name == "LAST" && result[1].source == "3→A" && last.data[8] == u8(~0x62) &&
              last.data[21] == 1,
          "Edit programs in separate G2M groups");
    const std::array only_data{ProgramSelection{0, 0, "VCT_A"}, ProgramSelection{0, 2, "STR12"}};
    check(select_program_archive(std::span(&last, 1), only_data).data == inputs[0].data,
          "Preserve G2M vector and string payloads");
    auto locked = data;
    locked.data[open_basic_archive(locked.data).back().record + 24] = 1;
    invalid([&] { (void)open_basic_archive(locked.data); });
    const auto choose = [&](const std::array<ProgramSelection, 2>& items) {
        return select_program_archive(std::span(&bundle, 1), items);
    };
    const auto subset = choose({{{0, 4, "MAT_A"}, {0, 0, "MAT_A"}}});
    const auto names = inspect_g1m_records(subset.data);
    check(names.size() == 2 && names[0].type == 6 && names[1].type == 1 &&
              names[0].name == names[1].name,
          "Independent program and matrix namespaces");
    invalid([&] { choose({{{0, 4, "MAT_B"}, {0, 1, "1LIST1"}}}); });
    invalid([&] { choose({{{0, 1, "1LIST1"}, {0, 1, "1LIST1"}}}); });
    auto bad = subset.data;
    bad[76 + 11] = 2;
    invalid([&] { inspect_g1m_records(bad); });
    bad = subset.data;
    bad[36] = 'B';
    invalid([&] { inspect_g1m_records(bad); });
    bad = bundle.data;
    bad.back() = 42;
    check(inspect_g1m_records(bad).size() == 6, "Preserve opaque picture bytes");
    bad.pop_back();
    invalid([&] { inspect_g1m_records(bad); });
}
void bundles() {
    auto first = make_basic_program("A−1", "12");
    first.data.back() = 0xde; // A nonzero OS alignment byte after the terminator.
    const std::array files{first, make_basic_program("B", "1+2"),
                           make_basic_program("C", "For 1→I To 10\nNext")};
    const std::array choices{ProgramSelection{0, 0, "A−1"}, ProgramSelection{1, 0, "B"},
                             ProgramSelection{2, 0, "C"}};
    auto bundle = select_program_archive(files, choices);
    check(archive_roundtrip(bundle) == 3, "Multi-program bundle");
    const auto original = open_basic_archive(bundle.data);
    invalid([&] { (void)edit_basic_archive(bundle, 1, original[1].source, original[0].name); });
    const auto renamed = edit_basic_archive(bundle, 1, original[1].source, "TEST−2");
    const auto records = open_basic_archive(renamed.data);
    check(records.size() == 3 && records[1].name == "TEST−2" &&
              records[1].source == original[1].source &&
              edit_basic_archive(renamed, 1, records[1].source, original[1].name).data ==
                  bundle.data,
          "Rename only the selected program without re-encoding its source");
    const auto revised = edit_basic_archive(bundle, 1, "3→A", "CHANGED");
    const auto edited = open_basic_archive(revised.data);
    check(edited[1].name == "CHANGED" && edited[1].source == "3→A" &&
              edited[2].source == original[2].source,
          "Save a new name and source together");
    // A group has its own count and 20-byte header. Preserve a second
    // group even when a changed record shifts its absolute file offset.
    bundle.data[51] = 2;
    const auto last = open_basic_archive(files.back().data).front();
    check(last.record == 52, "Single program group");
    bundle.data.insert(bundle.data.end() - std::ptrdiff_t(last.size), first.data.begin() + 32,
                       first.data.begin() + 52);
    auto& b = bundle.data;
    b[14] = u8(~(b.size() + 0x41u));
    b[20] = u8(~(b.size() + 0xb8u));
    for (unsigned i = 0; i < 4; ++i)
        b[16 + i] = u8(~u32(b.size()) >> (24 - i * 8));
    check(archive_roundtrip(bundle) == 3, "Multiple PROGRAM groups");
}
} // namespace
// Exercise opening an example in the editor, saving it as G1M and reopening
// it. The Qt asset test verifies that the translations embed the same code.
static void manual_examples(const std::filesystem::path& directory) {
    std::size_t examples = 0;
    for (const auto& entry : std::filesystem::directory_iterator(directory)) {
        const auto& path = entry.path();
        const auto name = path.filename().string();
        if (!name.starts_with("basic") ||
            !(name.ends_with(".en.md") || name.ends_with(".zh_CN.md")))
            continue;
        std::ifstream in(path);
        check(bool(in), "Cannot open Casio BASIC manual page");
        std::string source, line;
        bool in_example = false;
        unsigned number = 0;
        while (std::getline(in, line)) {
            ++number;
            if (line.ends_with('\r'))
                line.pop_back();
            if (!in_example) {
                in_example = line == "```basic";
                continue;
            }
            if (line != "```") {
                if (!source.empty())
                    source += '\n';
                source += line;
                continue;
            }
            try {
                check(!source.empty(), "Empty example");
                const auto bytes = basic_code(source);
                const auto file = make_basic_program("EXAMPLE", source);
                const auto programs = open_basic_archive(file.data);
                check(programs.size() == 1 && basic_code(programs.front().source) == bytes,
                      "Example changed on reopening the archive");
            } catch (const std::exception&) {
                std::cerr << name << ':' << number << '\n' << source << '\n';
                throw;
            }
            ++examples;
            source.clear();
            in_example = false;
        }
        check(!in_example, "Unclosed BASIC example");
    }
    check(examples > 0, "No BASIC examples found");
    std::cout << "PASS " << examples << " Casio BASIC manual examples\n";
}

int main(int argc, char** argv) try {
    if (argc == 3 && std::string_view(argv[1]) == "--manual") {
        manual_examples(argv[2]);
        return 0;
    }
    const auto atoms = basic_tokens_in("If A→B😀Then");
    check(atoms.size() == 6 && atoms[0].code == 0xf700 && atoms[0].end == 3 &&
              atoms[2].code == 0x0e && !atoms[4].code && atoms[5].start == 8 &&
              atoms[5].code == 0xf701,
          "Atomic keywords, recovery and UTF-16 positions");
    tokens();
    errors();
    bundles();
    mixed_archives();
    if (argc > 2 && std::string_view(argv[1]) == "--fonts") {
        for (int i = 2; i < argc; ++i) {
            std::ifstream f(argv[i], std::ios::binary);
            const std::vector<u8> image(std::istreambuf_iterator<char>(f), {});
            const ProgramFont font(image);
            std::cout << argv[i] << " ";
            check(font.available(), "No unique native font");
            check(font.columns(0xce) == font.columns(0xe647), "Incorrect native theta");
            unsigned count = 0;
            for (const auto& token : basic_tokens::entries) {
                const auto text = token.text;
                if (text.empty() || text == "\n" || text == "\r" ||
                    std::ranges::count_if(text,
                                          [](unsigned char c) { return (c & 0xc0) != 0x80; }) != 1)
                    continue;
                const auto cell = font.columns(token.code);
                check(cell.size() == (token.code == 0x96 ? 12u : 6u) &&
                          (text == " " ||
                           std::ranges::any_of(cell, [](u8 bits) { return bits != 0; })),
                      "Missing native BASIC glyph");
                ++count;
            }
            std::cout << count << " native cells checked\n";
        }
        return 0;
    }
    std::size_t programs = 0;
    for (int i = 1; i < argc; ++i) {
        std::ifstream f(argv[i], std::ios::binary);
        check(bool(f), "Cannot open G1M fixture");
        const StorageFile file{argv[i], {std::istreambuf_iterator<char>(f), {}}};
        programs += archive_roundtrip(file);
    }
    std::cout << "PASS " << basic_tokens::entries.size() << " BASIC tokens and " << programs
              << " external programs\n";
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
