#pragma once
#include "emu98/types.hpp"

#include <QByteArray>
#include <QMap>
#include <QString>
#include <QStringList>

#include <algorithm>
#include <utility>
#include <vector>

namespace emu98::desktop {
inline constexpr qsizetype max_bundle_bytes = 8 * 1024 * 1024;
// Strict ZIP32 STORE reader. No extraction, descriptors, compression or encryption.
inline QMap<QString, QByteArray> read_skin_zip(const QByteArray& zip) {
    const auto check = [](bool valid) {
        if (!valid)
            throw Fault("Invalid skin ZIP (use STORE compression and pack_skin.py)");
    };
    const auto size = zip.size();
    check(size >= 22 && size <= max_bundle_bytes);
    const auto word = [&](qsizetype at, int n) -> u32 {
        check(at >= 0 && at <= size - n);
        u32 result = 0;
        for (int i = 0; i < n; ++i)
            result |= u32(u8(zip.at(at + i))) << (8 * i);
        return result;
    };
    const auto crc = [](const QByteArray& bytes) {
        u32 value = 0xffffffffu;
        for (const char byte : bytes) {
            value ^= u8(byte);
            for (int bit = 0; bit < 8; ++bit)
                value = (value >> 1) ^ ((value & 1u) ? 0xedb88320u : 0u);
        }
        return ~value;
    };
    const auto eocd = size - 22;
    check(word(eocd, 4) == 0x06054b50 && word(eocd + 4, 4) == 0 &&
          word(eocd + 20, 2) == 0);
    const auto count = word(eocd + 10, 2);
    const auto directory = qsizetype(word(eocd + 16, 4));
    check(count > 0 && count <= 32 && word(eocd + 8, 2) == count && directory <= eocd &&
          qsizetype(word(eocd + 12, 4)) == eocd - directory);
    QMap<QString, QByteArray> files;
    std::vector<std::pair<qsizetype, qsizetype>> used;
    qsizetype entry = directory;
    for (u32 i = 0; i < count; ++i) {
        check(entry <= eocd - 46 && word(entry, 4) == 0x02014b50);
        const auto flags = word(entry + 8, 2);
        const auto expected_crc = word(entry + 16, 4);
        const auto length = qsizetype(word(entry + 20, 4));
        const auto name_size = qsizetype(word(entry + 28, 2));
        const auto extra = qsizetype(word(entry + 30, 2));
        const auto comment = qsizetype(word(entry + 32, 2));
        const auto local = qsizetype(word(entry + 42, 4));
        check((flags & ~0x800u) == 0 && word(entry + 10, 2) == 0 &&
              qsizetype(word(entry + 24, 4)) == length && word(entry + 34, 2) == 0 &&
              ((word(entry + 38, 4) >> 16) & 0170000u) != 0120000u && length > 0 &&
              length <= max_bundle_bytes && name_size > 0 && name_size <= 120 &&
              entry + 46 + name_size + extra + comment <= eocd);
        const auto name_bytes = zip.mid(entry + 46, name_size);
        for (const char ch : name_bytes)
            check((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
                  (ch >= '0' && ch <= '9') || ch == '_' || ch == '-' || ch == '.' || ch == '/');
        const auto name = QString::fromLatin1(name_bytes);
        for (const auto& segment : name.split(QLatin1Char('/')))
            check(!segment.isEmpty() && segment != QStringLiteral(".") &&
                  segment != QStringLiteral(".."));
        check(!files.contains(name) && local <= directory - 30 && word(local, 4) == 0x04034b50 &&
              word(local + 6, 2) == flags && word(local + 8, 2) == 0 &&
              word(local + 14, 4) == expected_crc && word(local + 18, 4) == u32(length) &&
              word(local + 22, 4) == u32(length) && word(local + 26, 2) == u32(name_size));
        const auto start = local + 30 + name_size + qsizetype(word(local + 28, 2));
        check(start <= directory && length <= directory - start &&
              zip.mid(local + 30, name_size) == name_bytes);
        for (const auto& [begin, end] : used)
            check(start + length <= begin || local >= end);
        used.emplace_back(local, start + length);
        auto content = zip.mid(start, length);
        check(crc(content) == expected_crc);
        files.insert(name, std::move(content));
        entry += 46 + name_size + extra + comment;
    }
    check(entry == eocd);
    return files;
}
} // namespace emu98::desktop
