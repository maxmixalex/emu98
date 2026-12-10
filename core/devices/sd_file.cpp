#include "emu98/machine.hpp"
#include "emu98/sd_file.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <string_view>
#include <cstdio>
#include <limits>
#include <random>
#include <vector>
#include <sys/stat.h>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <fcntl.h>
#include <io.h>
#include <share.h>
#include <windows.h>
#include <winioctl.h>
#else
#include <cerrno>
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
#endif

namespace emu98 {
namespace {
constexpr u64 chunk_size = 1024 * 1024;
constexpr u64 epoch_2000 = 946684800;
using Footer = std::array<u8, 512>;
struct CloseFile {
    void operator()(std::FILE* file) const noexcept {
        if (file)
            std::fclose(file);
    }
};
using File = std::unique_ptr<std::FILE, CloseFile>;
bool supported(u64 size) {
    return (size <= SdController::max_image_size && SdController::supported_size(std::size_t(size))) ||
           SparseSdImage::supported_size(size);
}
std::string extension(const std::filesystem::path& path) {
    auto ext = path.extension().string();
    std::ranges::transform(ext, ext.begin(), [](char c) {
        return c >= 'A' && c <= 'Z' ? char(c + ('a' - 'A')) : c;
    });
    return ext;
}
void seek(std::FILE* file, u64 offset) {
#ifdef _WIN32
    const auto result = _fseeki64(file, std::int64_t(offset), SEEK_SET);
#else
    const auto result = fseeko(file, off_t(offset), SEEK_SET);
#endif
    if (result != 0)
        throw Fault("SD image seek failed");
}
struct FileStamp {
    u64 size;
    std::int64_t modified, modified_ns, changed, changed_ns;
    bool operator==(const FileStamp&) const = default;
};
FileStamp file_stamp(std::FILE* file) {
#ifdef _WIN32
    struct _stat64 info{};
    if (_fstat64(_fileno(file), &info) || (info.st_mode & _S_IFMT) != _S_IFREG || info.st_size < 0)
        throw Fault("SD image must be a regular file, not a device");
    return {u64(info.st_size), info.st_mtime, 0, info.st_ctime, 0};
#else
    struct stat info{};
    if (fstat(fileno(file), &info) || !S_ISREG(info.st_mode) || info.st_size < 0)
        throw Fault("SD image must be a regular file, not a device");
#ifdef __APPLE__
    return {u64(info.st_size), info.st_mtimespec.tv_sec, info.st_mtimespec.tv_nsec,
            info.st_ctimespec.tv_sec, info.st_ctimespec.tv_nsec};
#else
    return {u64(info.st_size), info.st_mtim.tv_sec, info.st_mtim.tv_nsec,
            info.st_ctim.tv_sec, info.st_ctim.tv_nsec};
#endif
#endif
}
void read_exact(std::FILE* file, u64 offset, std::span<u8> out) {
    seek(file, offset);
    if (!out.empty() && std::fread(out.data(), 1, out.size(), file) != out.size())
        throw Fault("SD image read failed or image was truncated");
}
void write_exact(std::FILE* file, u64 offset, std::span<const u8> bytes) {
    seek(file, offset);
    if (!bytes.empty() && std::fwrite(bytes.data(), 1, bytes.size(), file) != bytes.size())
        throw Fault("SD image write failed (check disk space and access)");
    if (std::fflush(file) != 0)
        throw Fault("SD image flush failed");
}
void sync_file(std::FILE* file) {
    if (std::fflush(file) != 0)
        throw Fault("SD image flush failed");
#ifdef _WIN32
    if (_commit(_fileno(file)) != 0)
#else
    if (fsync(fileno(file)) != 0)
#endif
        throw Fault("SD image synchronization failed");
}
u64 get_be(const Footer& footer, std::size_t offset, unsigned count) {
    u64 value = 0;
    for (unsigned i = 0; i < count; ++i)
        value = (value << 8) | footer[offset + i];
    return value;
}
void put_be(Footer& footer, std::size_t offset, unsigned count, u64 value) {
    for (unsigned i = 0; i < count; ++i)
        footer[offset + count - i - 1] = u8(value >> (8 * i));
}
u32 checksum(const Footer& footer) {
    u32 sum = 0;
    for (std::size_t i = 0; i < footer.size(); ++i)
        if (i < 64 || i >= 68)
            sum += footer[i];
    return ~sum;
}
Footer make_footer(u64 capacity) {
    Footer footer{};
    std::copy_n("conectix", 8, footer.begin());
    put_be(footer, 8, 4, 2);
    put_be(footer, 12, 4, 0x00010000);
    put_be(footer, 16, 8, std::numeric_limits<u64>::max());
    const auto now = std::chrono::system_clock::now().time_since_epoch();
    const auto seconds = std::chrono::duration_cast<std::chrono::seconds>(now).count();
    if (seconds > std::int64_t(epoch_2000))
        put_be(footer, 24, 4, u64(seconds) - epoch_2000);
    std::copy_n("E98 ", 4, footer.begin() + 28);
    put_be(footer, 32, 4, 0x00010000);
    std::copy_n("Wi2k", 4, footer.begin() + 36);
    put_be(footer, 40, 8, capacity);
    put_be(footer, 48, 8, capacity);
    // Microsoft VHD CHS geometry (LBA capacity remains exact).
    const u64 sectors = std::min(capacity / 512, u64{65535} * 16 * 255);
    u64 spt = 17, heads = 4, cylinders_times_heads = sectors / spt;
    if (sectors >= u64{65535} * 16 * 63) {
        spt = 255;
        heads = 16;
        cylinders_times_heads = sectors / spt;
    } else {
        heads = std::max(u64{4}, (cylinders_times_heads + 1023) / 1024);
        if (cylinders_times_heads >= heads * 1024 || heads > 16) {
            spt = 31;
            heads = 16;
            cylinders_times_heads = sectors / spt;
        }
        if (cylinders_times_heads >= heads * 1024) {
            spt = 63;
            heads = 16;
            cylinders_times_heads = sectors / spt;
        }
    }
    put_be(footer, 56, 2, cylinders_times_heads / heads);
    footer[58] = u8(heads);
    footer[59] = u8(spt);
    put_be(footer, 60, 4, 2);
    std::random_device random;
    for (std::size_t i = 68; i < 84; ++i)
        footer[i] = u8(random());
    footer[74] = u8((footer[74] & 15) | 0x40);
    footer[76] = u8((footer[76] & 63) | 0x80);
    put_be(footer, 64, 4, checksum(footer));
    return footer;
}
File open_locked(const std::filesystem::path& path, bool writable) {
    std::FILE* raw = nullptr;
#ifdef _WIN32
    raw = _wfsopen(path.c_str(), writable ? L"r+b" : L"rb", _SH_DENYRW);
#else
    // Nonblocking open avoids getting stuck on a named pipe. Reject devices.
    const int fd = ::open(path.c_str(), (writable ? O_RDWR : O_RDONLY) | O_CLOEXEC | O_NONBLOCK);
    if (fd >= 0) {
        struct stat info{};
        if (fstat(fd, &info) == 0 && S_ISREG(info.st_mode) && flock(fd, LOCK_EX | LOCK_NB) == 0)
            raw = fdopen(fd, writable ? "r+b" : "rb");
        if (!raw)
            ::close(fd);
    }
#endif
    if (!raw)
        throw Fault("Cannot open/lock SD image. Detach it from the PC or other emulator first");
    File file(raw);
    if (std::setvbuf(file.get(), nullptr, _IONBF, 0) != 0)
        throw Fault("Cannot configure SD image I/O");
    return file;
}
File create_exclusive(const std::filesystem::path& path) {
    std::FILE* raw = nullptr;
#ifdef _WIN32
    // Exclusive creation, including a deny-write handle during initialization.
    int fd = -1;
    if (_wsopen_s(&fd, path.c_str(), _O_BINARY | _O_CREAT | _O_EXCL | _O_WRONLY,
                  _SH_DENYRW, _S_IREAD | _S_IWRITE) == 0) {
        raw = _fdopen(fd, "wb");
        if (!raw) {
            _close(fd);
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
        }
    }
#else
    const int fd = ::open(path.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
    if (fd >= 0) {
        if (flock(fd, LOCK_EX | LOCK_NB) == 0)
            raw = fdopen(fd, "wb");
        if (!raw) {
            ::close(fd);
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
        }
    }
#endif
    if (!raw)
        throw Fault("Cannot create SD image (existing files are never overwritten)");
    return File(raw);
}
void make_sparse(std::FILE* file) {
#ifdef _WIN32
    DWORD result = 0;
    const auto handle = reinterpret_cast<HANDLE>(_get_osfhandle(_fileno(file)));
    if (!DeviceIoControl(handle, FSCTL_SET_SPARSE, nullptr, 0, nullptr, 0, &result, nullptr))
        throw Fault("Large RAW image creation requires a sparse-capable filesystem");
#else
    (void)file;
#endif
}
template <class Reader>
void write_image(const std::filesystem::path& path, u64 size, Reader reader) {
    const auto ext = extension(path);
    if (ext == ".vhdx")
        throw Fault("VHDX is not supported; use RAW IMG or fixed VHD");
    const bool fixed_vhd = ext == ".vhd";
    auto file = create_exclusive(path);
    try {
        if (!fixed_vhd) {
            if (size > SdController::max_image_size)
                make_sparse(file.get());
            const std::array<u8, 1> zero{};
            write_exact(file.get(), size - 1, zero);
        }
        std::vector<u8> chunk(std::size_t(chunk_size), 0);
        for (u64 offset = 0; offset < size; offset += chunk_size) {
            reader(offset, chunk);
            if (fixed_vhd || std::ranges::any_of(chunk, [](u8 byte) { return byte != 0; }))
                write_exact(file.get(), offset, chunk);
        }
        if (fixed_vhd) {
            const auto footer = make_footer(size);
            write_exact(file.get(), size, footer);
        }
        sync_file(file.get());
        if (std::fclose(file.release()) != 0)
            throw Fault("SD image close failed");
    } catch (...) {
        file.reset();
        std::error_code ignored;
        std::filesystem::remove(path, ignored);
        throw;
    }
}
} // namespace

struct FileSdImage::Impl {
    File file;
    u64 capacity = 0;
    FileStamp stamp{};
    bool writable = false;
    void verify() const {
        if (file_stamp(file.get()) != stamp)
            throw Fault("External SD image changed while attached; eject and reinsert it");
    }
    // Cache the complete identity by 1 MiB chunk while holding the exclusive
    // handle. A write invalidates its chunk; reopening always starts afresh.
    mutable std::vector<std::string> hashes;
};
FileSdImage::FileSdImage(std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {}
FileSdImage::~FileSdImage() = default;
std::shared_ptr<FileSdImage> FileSdImage::open(const std::filesystem::path& path, bool writable) {
    auto impl = std::make_unique<Impl>();
    impl->file = open_locked(path, writable);
    impl->stamp = file_stamp(impl->file.get());
    const auto size = impl->stamp.size;
    const auto ext = extension(path);
    if (ext == ".vhdx")
        throw Fault("VHDX is not supported; use RAW IMG or fixed VHD");
    if (size < 512 || size > SparseSdImage::max_capacity + 512)
        throw Fault("Unsupported SD image capacity");
    Footer footer{}, first{};
    read_exact(impl->file.get(), 0, first);
    read_exact(impl->file.get(), size - 512, footer);
    const auto has_cookie = [](const Footer& data, std::string_view cookie) {
        return std::equal(cookie.begin(), cookie.end(), data.begin());
    };
    if (ext == ".vhd" || has_cookie(footer, "conectix")) {
        if (!has_cookie(footer, "conectix") || get_be(footer, 12, 4) != 0x00010000 ||
            get_be(footer, 16, 8) != std::numeric_limits<u64>::max() ||
            get_be(footer, 60, 4) != 2 || get_be(footer, 64, 4) != checksum(footer) ||
            footer[84] != 0 || get_be(footer, 48, 8) != size - 512)
            throw Fault("Invalid or unsupported VHD (only unmodified fixed-size VHD supported)");
        impl->capacity = size - 512;
    } else {
        if (has_cookie(first, "vhdxfile") || has_cookie(first, "conectix"))
            throw Fault("Unsupported virtual disk container");
        impl->capacity = size;
    }
    if (!supported(impl->capacity))
        throw Fault("Unsupported SD capacity (power of two, 16 MiB through 32 GiB)");
    impl->verify();
    impl->writable = writable;
    impl->hashes.resize(std::size_t(impl->capacity / chunk_size));
    return std::shared_ptr<FileSdImage>(new FileSdImage(std::move(impl)));
}
void FileSdImage::create(const std::filesystem::path& path, u64 capacity) {
    if (!supported(capacity))
        throw Fault("Unsupported SD capacity");
    if (SparseSdImage::supported_size(capacity)) {
        const auto media = SparseSdImage::formatted(capacity);
        if (extension(path) == ".vhd" || extension(path) == ".vhdx")
            write_image(path, capacity, [&](u64 offset, std::span<u8> out) { media.read(offset, out); });
        else {
            media.save_raw(path);
            open(path, true)->flush();
        }
    } else {
        const auto media = make_sd_image(std::size_t(capacity));
        write_image(path, capacity, [&](u64 offset, std::span<u8> out) {
            std::copy_n(media.begin() + std::size_t(offset), out.size(), out.begin());
        });
    }
}
u64 FileSdImage::size() const noexcept {
    return impl_->capacity;
}
bool FileSdImage::writable() const noexcept {
    return impl_->writable;
}
void FileSdImage::read(u64 offset, std::span<u8> out) const {
    if (offset > size() || out.size() > size() - offset)
        throw Fault("SD image read outside logical media");
    impl_->verify();
    read_exact(impl_->file.get(), offset, out);
}
void FileSdImage::write(u64 offset, std::span<const u8> bytes) {
    if (!writable() || offset > size() || bytes.size() > size() - offset || offset % 512 ||
        bytes.size() != 512)
        throw Fault("SD image write requires a complete in-range writable sector");
    impl_->verify();
    // Invalidate before performing I/O, including on failure.
    impl_->hashes[std::size_t(offset / chunk_size)].clear();
    write_exact(impl_->file.get(), offset, bytes);
    impl_->stamp = file_stamp(impl_->file.get());
}
void FileSdImage::flush() const {
    if (writable())
        sync_file(impl_->file.get());
}
std::string FileSdImage::digest() const {
    flush();
    impl_->verify();
    std::vector<u8> chunk(std::size_t(chunk_size), 0);
    const std::string zero_hash = sha256(chunk);
    std::string manifest = "E98SD-FILE-1:" + std::to_string(size()) + ':';
    manifest.reserve(manifest.size() + impl_->hashes.size() * 64);
    for (std::size_t i = 0; i < impl_->hashes.size(); ++i) {
        auto& hash = impl_->hashes[i];
        if (hash.empty()) {
            const u64 offset = u64(i) * chunk_size;
            bool hole = false;
#if !defined(_WIN32) && defined(SEEK_DATA)
            // A completely sparse chunk is known to read as zeros. The stream
            // is unbuffered and every actual I/O performs an explicit seek.
            const auto next = lseek(fileno(impl_->file.get()), off_t(offset), SEEK_DATA);
            hole = (next < 0 && errno == ENXIO) || (next >= 0 && u64(next) >= offset + chunk_size);
#endif
            if (hole) {
                hash = zero_hash;
            } else {
                read(offset, chunk);
                hash = std::ranges::all_of(chunk, [](u8 byte) { return byte == 0; }) ? zero_hash
                                                                                   : sha256(chunk);
            }
        }
        manifest += hash;
    }
    impl_->verify();
    return sha256({reinterpret_cast<const u8*>(manifest.data()), manifest.size()});
}
void FileSdImage::export_image(const std::filesystem::path& path) const {
    flush();
    write_image(path, size(), [&](u64 offset, std::span<u8> out) { read(offset, out); });
}
} // namespace emu98
