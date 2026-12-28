#include "emu98/program_font.hpp"
#include "basic_tokens.hpp"
#include <algorithm>
#include <array>

namespace emu98 {
namespace {
constexpr std::size_t cell_width = 6;
constexpr std::size_t page_size = 256 * 8;
// The standard-font reader maps E7 first. A shared empty glyph (F9)
// separates it from E6, E5 and 7F. F7 uses a second empty glyph.
constexpr std::array<unsigned, 5> prefixes = {0, 0xe7, 0xe6, 0xe5, 0x7f};
constexpr std::size_t bytes = prefixes.size() * page_size + 8;

std::uint32_t be32(std::span<const std::uint8_t> image, std::size_t at) {
    return (std::uint32_t(image[at]) << 24) | (std::uint32_t(image[at + 1]) << 16) |
           (std::uint32_t(image[at + 2]) << 8) | image[at + 3];
}
} // namespace

ProgramFont::ProgramFont(std::span<const std::uint8_t> image) {
    // Find the literal pool used by the native SH character-page dispatch.
    // Check all five page relationships and both shared blanks, avoiding any
    // fixed ROM address or bundled glyphs. Reject ambiguous or truncated data.
    for (std::size_t i = 0x3c; i + 32 <= image.size(); i += 4) {
        if (image[i] != 0x80)
            continue;
        const auto e7 = be32(image, i);
        if (e7 < 0x80000000u + page_size || be32(image, i + 4) != e7 + page_size ||
            be32(image, i + 8) != e7 + page_size + 8 ||
            be32(image, i + 12) != e7 + 2 * page_size + 8 ||
            be32(image, i + 16) != e7 + 3 * page_size + 8 ||
            be32(image, i + 28) != e7 + 4 * page_size + 8 ||
            be32(image, i - 0x3c) != e7 - page_size)
            continue;
        const auto base = e7 - 0x80000000u - page_size;
        if (base + bytes + 8 > image.size())
            continue;
        auto rows = image.subspan(base, bytes + 8);
        const auto blank = [&](std::size_t at) {
            return std::ranges::all_of(rows.subspan(at, 8), [](auto c) { return c == 0; });
        };
        if (!blank(8 * ' ') || !blank(2 * page_size) || !blank(bytes) || blank(8 * 'A') ||
            blank(8 * '0') || std::ranges::any_of(rows, [](auto c) { return (c & 3) != 0; }))
            continue;
        if (!rows_.empty()) {
            rows_.clear();
            return;
        }
        rows_.assign(rows.begin(), rows.begin() + bytes);
    }
}

std::vector<std::uint8_t> ProgramFont::columns(std::uint16_t code) const {
    const auto& cells = basic_tokens::cells;
    const auto cell = std::ranges::lower_bound(cells, code, {}, &basic_tokens::Cell::token);
    if (cell != cells.end() && cell->token == code)
        code = cell->character;
    // The cube root is stored as a single token but printed in two cells.
    if (code == 0x96) {
        const auto degree = columns(0xe5df);
        const auto root = columns(0x86);
        if (degree.size() != cell_width || root.size() != cell_width)
            return {};
        std::vector<std::uint8_t> combined(2 * cell_width);
        for (std::size_t x = 0; x < cell_width; ++x) {
            combined[x] = degree[x];
            combined[cell_width + x] = root[x];
        }
        return combined;
    }
    const auto it = std::ranges::find(prefixes, unsigned(code >> 8));
    if (rows_.empty() || it == prefixes.end())
        return {};
    const auto page = std::size_t(it - prefixes.begin());
    const auto start = page * page_size + (page >= 2 ? 8 : 0) + (code & 255u) * 8;
    std::vector<std::uint8_t> result(cell_width);
    bool ink = false;
    for (unsigned y = 0; y < 8; ++y) {
        const auto row = rows_[start + y];
        ink |= row != 0;
        for (unsigned x = 0; x < cell_width; ++x)
            if (row & (0x80u >> x))
                result[x] |= std::uint8_t(1u << y);
    }
    // RDSTAR 02.05 leaves the large right triangle blank. Its small right
    // triangle has the same 4x7 outline as the mirrored left triangle. Use
    // that native glyph only when this ROM lacks the dedicated bitmap.
    if (!ink && code == 0xe6ae)
        return columns(0xe69f);
    if (!ink && code != ' ')
        return {};
    return result;
}
} // namespace emu98
