#pragma once
#include <string_view>
#include <optional>
#include <string>
#include <utility>
#include <filesystem>
#include <vector>

namespace emu98 {
// Canonical escaped catalog names are not host paths. Decode exactly once;
// reject separators, wildcards and controls before a native Bfile call.
inline std::optional<std::string> decode_storage_component(std::string_view encoded,
                                                           std::size_t limit) {
    constexpr std::string_view hex = "0123456789ABCDEF";
    std::string result;
    for (std::size_t i = 0; i < encoded.size(); ++i) {
        auto c = static_cast<unsigned char>(encoded[i]);
        if (c == '%') {
            if (i + 2 >= encoded.size())
                return std::nullopt;
            const auto hi = hex.find(encoded[++i]);
            const auto lo = hex.find(encoded[++i]);
            if (hi == hex.npos || lo == hex.npos)
                return std::nullopt;
            c = static_cast<unsigned char>(16 * hi + lo);
            if (c <= 126 && c >= 32 && c != '%')
                return std::nullopt;
        } else if (c > 126) {
            return std::nullopt;
        }
        if (c < 32 || c == 127 || c == '/' || c == '\\' || c == ':' || c == '*' || c == '?')
            return std::nullopt;
        result.push_back(static_cast<char>(c));
        if (result.size() > limit)
            return std::nullopt;
    }
    if (result.empty() || result == "." || result == "..")
        return std::nullopt;
    return result;
}
inline std::optional<std::pair<std::string, std::string>> catalog_file_path(std::string_view path) {
    const auto slash = path.find('/');
    std::string dir, name;
    if (slash != path.npos) {
        const auto raw = decode_storage_component(path.substr(0, slash), 8);
        if (!raw)
            return std::nullopt;
        dir = path.substr(0, slash);
        path.remove_prefix(slash + 1);
    }
    if (!decode_storage_component(path, 12))
        return std::nullopt;
    name = path;
    return std::pair{dir, name};
}
// FAT storage paths are exact UTF-8 names, not legacy Protocol 7 byte escapes.
// Parse the guest separator ourselves; never resolve these against a host directory.
inline std::optional<std::vector<std::u16string>> fat_storage_path(std::string_view path) {
    std::vector<std::u16string> result;
    if (path.empty() || path.size() > 4096)
        return std::nullopt;
    for (;;) {
        const auto slash = path.find('/');
        const auto part = path.substr(0, slash);
        if (part.empty() || part == "." || part == ".." || part.back() == ' ' ||
            part.back() == '.' || part.find_first_of("\\:\"*?<>|") != part.npos)
            return std::nullopt;
        for (unsigned char c : part)
            if (c < 32 || c == 127)
                return std::nullopt;
        try {
            auto name = std::filesystem::path(std::u8string(part.begin(), part.end())).u16string();
            if (name.empty() || name.size() > 255)
                return std::nullopt;
            result.push_back(std::move(name));
        } catch (const std::filesystem::filesystem_error&) {
            return std::nullopt;
        }
        if (result.size() > 64)
            return std::nullopt;
        if (slash == path.npos)
            break;
        path.remove_prefix(slash + 1);
    }
    return result;
}
inline bool fat_mainmem_path(std::string_view path) {
    auto first = std::string(path.substr(0, path.find('/')));
    for (auto& c : first)
        if (c >= 'A' && c <= 'Z')
            c = char(c + ('a' - 'A'));
    return first == "@mainmem";
}
inline std::string fat_storage_name(const std::u16string& name) {
    const auto utf8 = std::filesystem::path(name).u8string();
    return {utf8.begin(), utf8.end()};
}
} // namespace emu98
