#pragma once
#include "emu98/types.hpp"
#include "emu98/storage.hpp"
#include <span>
#include <string_view>

namespace emu98 {
struct BasicSource {
    std::string name, source;
    std::size_t record, size;
};
struct SourceError : Fault {
    unsigned line, column;
    SourceError(unsigned row, unsigned col, const char* message)
        : Fault(message), line(row), column(col) {}
};
// Source is UTF-8. Escapes retain ambiguous and unknown native tokens.
// A recoverable lexer for interactive editing. Offsets count UTF-16 code
// units. Invalid input remains editable as one scalar with code zero.
struct BasicToken {
    int start, end;
    u16 code;
};
std::vector<BasicToken> basic_tokens_in(std::string_view text);
std::string basic_source(std::span<const u8> code);
std::vector<u8> basic_code(std::string_view text);
std::vector<BasicSource> open_basic_archive(std::span<const u8> archive);
StorageFile make_basic_program(std::string_view name, std::string_view source);
StorageFile edit_basic_archive(const StorageFile& archive, std::size_t index,
                               std::string_view source, std::string_view name = {});
} // namespace emu98
