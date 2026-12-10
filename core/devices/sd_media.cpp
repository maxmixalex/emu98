#include "emu98/machine.hpp"
#include "emu98/sd_media.hpp"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <vector>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <io.h>
#include <windows.h>
#include <winioctl.h>
#endif

namespace emu98 {
namespace {
constexpr u64 mib = 1024 * 1024;
constexpr u64 gib = 1024 * mib;
bool nonzero(std::span<const u8> bytes) {
    return std::ranges::any_of(bytes, [](u8 v) { return v != 0; });
}
void put16(std::span<u8> bytes, std::size_t offset, u16 value) {
    bytes[offset] = u8(value);
    bytes[offset + 1] = u8(value >> 8);
}
void put32(std::span<u8> bytes, std::size_t offset, u32 value) {
    put16(bytes, offset, u16(value));
    put16(bytes, offset + 2, u16(value >> 16));
}
void signature(std::span<u8> bytes) {
    bytes[510] = 0x55;
    bytes[511] = 0xaa;
}
} // namespace
bool SparseSdImage::supported_size(u64 bytes) noexcept {
    return bytes >= 256 * mib && bytes <= max_capacity && (bytes & (bytes - 1)) == 0;
}
SparseSdImage::SparseSdImage(u64 size) : size_(size) {
    if (!supported_size(size))
        throw Fault("Unsupported sparse SD capacity");
}
void SparseSdImage::read(u64 offset, std::span<u8> out) const {
    if (offset > size_ || out.size() > size_ - offset)
        throw Fault("SD media read outside capacity");
    while (!out.empty()) {
        const auto index = u32(offset / page_size);
        const auto start = std::size_t(offset % page_size);
        const auto length = std::min(out.size(), page_size - start);
        if (const auto it = pages_.find(index); it != pages_.end())
            std::copy_n(it->second->begin() + start, length, out.begin());
        else
            std::fill_n(out.begin(), length, u8{0});
        out = out.subspan(length);
        offset += length;
    }
}
bool SparseSdImage::write(u64 offset, std::span<const u8> bytes) {
    if (offset > size_ || bytes.size() > size_ - offset ||
        bytes.size() > page_size - offset % page_size)
        throw Fault("SD media write outside a single page");
    if (bytes.empty())
        return true;
    const auto index = u32(offset / page_size);
    const auto start = std::size_t(offset % page_size);
    const auto it = pages_.find(index);
    Page page{};
    if (it != pages_.end())
        page = *it->second;
    std::copy(bytes.begin(), bytes.end(), page.begin() + start);
    if (!nonzero(page)) {
        if (it != pages_.end())
            pages_.erase(it);
    } else if (it == pages_.end()) {
        if (pages_.size() >= max_pages)
            return false;
        pages_.emplace(index, std::make_shared<const Page>(page));
    } else if (page != *it->second) {
        it->second = std::make_shared<const Page>(page);
    }
    return true;
}
std::string SparseSdImage::digest() const {
    // Canonical content identity: domain, logical size and sorted page hashes.
    // Not the raw image SHA-256; legacy dense cards retain their raw digest.
    std::string manifest = "E98SD-PAGES-1:" + std::to_string(size_) + ':';
    for (const auto& [index, page] : pages_)
        manifest += std::to_string(index) + ':' + sha256(*page) + ':';
    return sha256({reinterpret_cast<const u8*>(manifest.data()), manifest.size()});
}
SparseSdImage SparseSdImage::load_raw(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary | std::ios::ate);
    if (!input || input.tellg() <= 0)
        throw Fault("Invalid or unreadable SD image");
    SparseSdImage media(u64(input.tellg()));
    input.seekg(0);
    // Read in bounded batches; never allocate the logical capacity.
    std::vector<u8> chunk(1024 * 1024);
    for (u64 offset = 0; offset < media.size(); offset += chunk.size()) {
        if (!input.read(reinterpret_cast<char*>(chunk.data()), std::streamsize(chunk.size())))
            throw Fault("SD image read failed");
        for (std::size_t i = 0; i < chunk.size(); i += page_size) {
            const auto page = std::span<const u8>(chunk).subspan(i, page_size);
            if (nonzero(page) && !media.write(offset + i, page))
                throw Fault("SD image exceeds 128 MiB of resident nonzero pages");
        }
    }
    if (input.peek() != std::char_traits<char>::eof() || input.bad())
        throw Fault("SD image changed or could not be read completely");
    return media;
}
void SparseSdImage::save_raw(const std::filesystem::path& path) const {
    std::FILE* file = nullptr;
#ifdef _WIN32
    if (_wfopen_s(&file, path.c_str(), L"wbx") != 0)
        file = nullptr;
#else
    file = std::fopen(path.c_str(), "wbx");
#endif
    if (!file)
        throw Fault("Cannot create SD output (existing files are never overwritten)");
#ifdef _WIN32
    // Avoid allocating 32 GiB of physical disk space on Windows/NTFS.
    DWORD result = 0;
    const auto handle = reinterpret_cast<HANDLE>(_get_osfhandle(_fileno(file)));
    bool ok =
        DeviceIoControl(handle, FSCTL_SET_SPARSE, nullptr, 0, nullptr, 0, &result, nullptr) != 0;
    const auto seek = [&](u64 position) {
        return _fseeki64(file, std::int64_t(position), SEEK_SET) == 0;
    };
#else
    bool ok = true;
    const auto seek = [&](u64 position) { return fseeko(file, off_t(position), SEEK_SET) == 0; };
#endif
    // Extend first, then copy resident pages (including a populated final page).
    ok = ok && seek(size_ - 1) && std::fputc(0, file) != EOF;
    for (const auto& [index, page] : pages_) {
        if (!ok)
            break;
        ok = seek(u64(index) * page_size) &&
             std::fwrite(page->data(), 1, page->size(), file) == page->size();
    }
    if (std::fclose(file) != 0)
        ok = false;
    if (!ok) {
        std::error_code ignored;
        std::filesystem::remove(path, ignored);
        throw Fault("SD export failed (sparse output requires filesystem support)");
    }
}
SparseSdImage SparseSdImage::formatted(u64 size) {
    SparseSdImage image(size);
    constexpr u32 start = 2048;
    const u32 sectors = u32(size / 512) - start;
    const bool high = size > 2 * gib;
    // Use FAT16 for SDSC and FAT32 for SDHC. All capacities are powers of two.
    const u32 cluster = high ? (size <= 8 * gib    ? 8
                                : size <= 16 * gib ? 16
                                                   : 32)
                             : (size <= 256 * mib   ? 8
                                : size <= 512 * mib ? 16
                                : size <= gib       ? 32
                                                    : 64);
    const u32 reserved = high ? 32 : 1, root_sectors = high ? 0 : 32;
    const u32 entries_per_sector = high ? 128 : 256;
    const u32 fat = (sectors / cluster + 2 + entries_per_sector - 1) / entries_per_sector;
    const u32 clusters = (sectors - reserved - 2 * fat - root_sectors) / cluster;
    if (fat * entries_per_sector < clusters + 2 ||
        (high ? clusters < 65525 || clusters >= 0x0ffffff5u : clusters < 4085 || clusters >= 65525))
        throw Fault("Invalid sparse SD filesystem geometry");
    auto sector = [&](u32 index, const std::array<u8, 512>& bytes) {
        if (!image.write(u64(index) * 512, bytes))
            throw Fault("SD media resident limit exceeded");
    };
    std::array<u8, 512> mbr{}, boot{}, info{}, table{};
    mbr[447] = 0xfe;
    mbr[448] = 0xff;
    mbr[449] = 0xff;
    mbr[450] = high ? 0x0c : 0x0e;
    mbr[451] = 0xfe;
    mbr[452] = 0xff;
    mbr[453] = 0xff;
    put32(mbr, 454, start);
    put32(mbr, 458, sectors);
    signature(mbr);
    sector(0, mbr);
    boot[0] = 0xeb;
    boot[1] = high ? 0x58 : 0x3c;
    boot[2] = 0x90;
    std::copy_n("MSDOS5.0", 8, boot.begin() + 3);
    put16(boot, 11, 512);
    boot[13] = u8(cluster);
    put16(boot, 14, u16(reserved));
    boot[16] = 2;
    put16(boot, 17, high ? 0 : 512);
    boot[21] = 0xf8;
    put16(boot, 22, high ? 0 : u16(fat));
    put16(boot, 24, 63);
    put16(boot, 26, 255);
    put32(boot, 28, start);
    put32(boot, 32, sectors);
    if (high) {
        put32(boot, 36, fat);
        put32(boot, 44, 2);
        put16(boot, 48, 1);
        put16(boot, 50, 6);
        boot[64] = 0x80;
        boot[66] = 0x29;
        put32(boot, 67, 0x45393802);
        std::copy_n("NO NAME    ", 11, boot.begin() + 71);
        std::copy_n("FAT32   ", 8, boot.begin() + 82);
        put32(info, 0, 0x41615252);
        put32(info, 484, 0x61417272);
        put32(info, 488, clusters - 1);
        put32(info, 492, 3);
        put32(info, 508, 0xaa550000);
        put32(table, 0, 0x0ffffff8);
        put32(table, 4, 0xffffffff);
        put32(table, 8, 0x0fffffff);
    } else {
        boot[36] = 0x80;
        boot[38] = 0x29;
        put32(boot, 39, 0x45393801);
        std::copy_n("NO NAME    ", 11, boot.begin() + 43);
        std::copy_n("FAT16   ", 8, boot.begin() + 54);
        put16(table, 0, 0xfff8);
        put16(table, 2, 0xffff);
    }
    signature(boot);
    sector(start, boot);
    if (high) {
        sector(start + 1, info);
        sector(start + 6, boot);
        sector(start + 7, info);
    }
    sector(start + reserved, table);
    sector(start + reserved + fat, table);
    return image;
}
} // namespace emu98
