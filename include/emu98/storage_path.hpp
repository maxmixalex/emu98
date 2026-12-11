#pragma once
#include <string_view>
#include <optional>
#include <string>
#include <utility>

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
} // namespace emu98
