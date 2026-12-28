#include "emu98/program_font.hpp"
#include "basic_tokens.hpp"
#include <algorithm>
#include <array>

namespace emu98 {
namespace {
constexpr std::size_t cell_width = 6;
constexpr std::size_t page_size = 256 * 8;
// Normalized page order. The original G lacks E7, and the FD10 has an
// extra standalone character between E7 and E6.
constexpr std::array<unsigned, 5> prefixes = {0, 0xe7, 0xe6, 0xe5, 0x7f};
constexpr std::size_t bytes = prefixes.size() * page_size;

std::uint32_t be32(std::span<const std::uint8_t> image, std::size_t at) {
    return (std::uint32_t(image[at]) << 24) | (std::uint32_t(image[at + 1]) << 16) |
           (std::uint32_t(image[at + 2]) << 8) | image[at + 3];
}
} // namespace

ProgramFont::ProgramFont(std::span<const std::uint8_t> image) {
    // Match the OS font dispatcher by relationships between pointers. G and
    // FD10 use two isolated cells before E6. GII firmware has two possible
    // distances to the common single-byte page literal.
    for (std::size_t i = 60; i + 32 <= image.size(); i += 4) {
        if (image[i] != 0x80)
            continue;
        const auto first = be32(image, i);
        if (first < 0x80000000u + page_size)
            continue;
        const auto next = be32(image, i + 4);
        const bool early = next == first + 8;
        if (!early && next != first + page_size)
            continue;
        const auto base = first - 0x80000000u - page_size;
        const bool fd = !early && be32(image, i + 12) == next + 16;
        if (fd && i + 36 > image.size())
            continue;
        const auto origin = first - page_size;
        if (fd ? (i < 72 || be32(image, i - 72) != origin)
               : (be32(image, i - 60) != origin && (i < 68 || be32(image, i - 68) != origin)))
            continue;
        const auto e6 = next + 8 + (fd ? 8u : 0u);
        const auto dispatch = i + (fd ? 4 : 0);
        if (be32(image, i + 8) != next + 8 || be32(image, dispatch + 12) != e6 + page_size ||
            be32(image, dispatch + 16) != e6 + 2 * page_size ||
            be32(image, dispatch + 28) != e6 + 3 * page_size)
            continue;
        const auto symbols = e6 - origin;
        const auto end = symbols + 3 * page_size;
        if (base + end + 8 > image.size())
            continue;
        const auto rows = image.subspan(base, end + 8);
        const auto blank = [&](std::size_t at) {
            return std::ranges::all_of(rows.subspan(at, 8), [](auto c) { return c == 0; });
        };
        if (!blank(8 * ' ') || !blank(next - origin) || !blank(end) || blank(8 * 'A') ||
            blank(8 * '0') || std::ranges::any_of(rows, [](auto c) { return (c & 3) != 0; }))
            continue;
        if (!rows_.empty()) {
            rows_.clear();
            return;
        }
        rows_.resize(bytes);
        std::copy_n(rows.begin(), early ? page_size : 2 * page_size, rows_.begin());
        std::copy_n(rows.begin() + symbols, 3 * page_size, rows_.begin() + 2 * page_size);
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
    const auto start = page * page_size + (code & 255u) * 8;
    std::vector<std::uint8_t> result(cell_width);
    bool ink = false;
    for (unsigned y = 0; y < 8; ++y) {
        const auto row = rows_[start + y];
        ink |= row != 0;
        for (unsigned x = 0; x < cell_width; ++x)
            if (row & (0x80u >> x))
                result[x] |= std::uint8_t(1u << y);
    }
    // Early G ROMs have no short left tack. Its stem and upper tick
    // are the native vertical bar and the head of the native digit one.
    if (!ink && code == 0xe6ab) {
        auto stem = columns('|');
        const auto one = columns('1');
        if (stem.size() == cell_width && one.size() == cell_width) {
            for (std::size_t x = 0; x < cell_width; ++x)
                stem[x] |= one[x] & 3;
            return stem;
        }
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
