#include "emu98/machine.hpp"
#include "emu98/sd_file.hpp"
#include "emu98/sd_catalog.hpp"
#include "emu98/msc_mount.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <string_view>
#include <cstdio>
#include <limits>
#include <exception>
#include <random>
#include <vector>
#include <sys/stat.h>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <fcntl.h>
#include <io.h>
#include <cstdlib>
#include <share.h>
#include <thread>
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
    return (size <= SdController::max_image_size &&
            SdController::supported_size(std::size_t(size))) ||
           SparseSdImage::supported_size(size);
}
std::string extension(const std::filesystem::path& path) {
    auto ext = path.extension().string();
    std::ranges::transform(ext, ext.begin(),
                           [](char c) { return c >= 'A' && c <= 'Z' ? char(c + ('a' - 'A')) : c; });
    return ext;
}
// RAW is the portable on-disk standard. Other extensions are not a request
// to silently create a RAW file masquerading as an unsupported container.
SdImageFormat requested_format(const std::filesystem::path& path) {
    const auto ext = extension(path);
    if (ext == ".vhd")
        return SdImageFormat::FixedVhd;
    if (ext.empty() || ext == ".img" || ext == ".bin" || ext == ".raw" || ext == ".dd")
        return SdImageFormat::Raw;
    throw Fault("Unsupported SD image format; use RAW IMG or fixed VHD");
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
    struct _stat64 info {};
    if (_fstat64(_fileno(file), &info) || (info.st_mode & _S_IFMT) != _S_IFREG || info.st_size < 0)
        throw Fault("SD image must be a regular file, not a device");
    return {u64(info.st_size), info.st_mtime, 0, info.st_ctime, 0};
#else
    struct stat info {};
    if (fstat(fileno(file), &info) || !S_ISREG(info.st_mode) || info.st_size < 0)
        throw Fault("SD image must be a regular file, not a device");
#ifdef __APPLE__
    return {u64(info.st_size), info.st_mtimespec.tv_sec, info.st_mtimespec.tv_nsec,
            info.st_ctimespec.tv_sec, info.st_ctimespec.tv_nsec};
#else
    return {u64(info.st_size), info.st_mtim.tv_sec, info.st_mtim.tv_nsec, info.st_ctim.tv_sec,
            info.st_ctim.tv_nsec};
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
File open_locked(const std::filesystem::path& path, bool writable, bool after_detach = false) {
    std::FILE* raw = nullptr;
#ifdef _WIN32
    // The Windows virtual disk driver can still hold the backing file
    // briefly after DetachVirtualDisk and CloseHandle return. Retry only
    // transient sharing conflicts. Never relax the exclusive readback.
    for (unsigned attempt = 0;; ++attempt) {
        raw = _wfsopen(path.c_str(), writable ? L"r+b" : L"rb", _SH_DENYRW);
        unsigned long error = 0;
        if (raw || !after_detach || attempt >= 40 || _get_doserrno(&error) != 0 ||
            error != ERROR_SHARING_VIOLATION)
            break;
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
#else
    (void)after_detach;
    // Nonblocking open avoids getting stuck on a named pipe. Reject devices.
    const int fd = ::open(path.c_str(), (writable ? O_RDWR : O_RDONLY) | O_CLOEXEC | O_NONBLOCK);
    if (fd >= 0) {
        struct stat info {};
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
    if (_wsopen_s(&fd, path.c_str(), _O_BINARY | _O_CREAT | _O_EXCL | _O_WRONLY, _SH_DENYRW,
                  _S_IREAD | _S_IWRITE) == 0) {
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
// False means either allocated data or no supported hole-query interface.
// All actual I/O uses explicit seeks and the attached stream is unbuffered.
bool zero_range(std::FILE* file, u64 offset, u64 length) {
#ifdef _WIN32
    FILE_ALLOCATED_RANGE_BUFFER query{}, allocated{};
    query.FileOffset.QuadPart = std::int64_t(offset);
    query.Length.QuadPart = std::int64_t(length);
    DWORD received = 0;
    const auto handle = reinterpret_cast<HANDLE>(_get_osfhandle(_fileno(file)));
    return DeviceIoControl(handle, FSCTL_QUERY_ALLOCATED_RANGES, &query, DWORD(sizeof(query)),
                           &allocated, DWORD(sizeof(allocated)), &received, nullptr) != 0 &&
           received == 0;
#elif defined(SEEK_DATA)
    const auto next = lseek(fileno(file), off_t(offset), SEEK_DATA);
    return (next < 0 && errno == ENXIO) || (next >= 0 && u64(next) >= offset + length);
#else
    (void)file;
    (void)offset;
    (void)length;
    return false;
#endif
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
// A freshly created RAW image may be sparse; fixed VHD is intentionally
// fully allocated for compatibility with host virtual disk drivers.
// The callback writes only logical sectors, before the optional VHD footer.
template <class Writer>
void create_image(const std::filesystem::path& path, u64 size, Writer writer) {
    const bool fixed_vhd = requested_format(path) == SdImageFormat::FixedVhd;
    auto file = create_exclusive(path);
    try {
        if (!fixed_vhd) {
            if (size > SdController::max_image_size)
                make_sparse(file.get());
            const std::array<u8, 1> zero{};
            write_exact(file.get(), size - 1, zero);
        }
        writer(file.get(), fixed_vhd);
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
template <class Reader, class Hole>
void write_image(const std::filesystem::path& path, u64 size, Reader reader, Hole hole,
                 const FileSdImage::Progress& progress) {
    create_image(path, size, [&](std::FILE* file, bool fixed_vhd) {
        std::vector<u8> chunk(std::size_t(chunk_size), 0);
        for (u64 offset = 0; offset < size; offset += chunk_size) {
            if (progress)
                progress(offset, size);
            if (hole(offset, chunk_size)) {
                if (fixed_vhd) {
                    std::ranges::fill(chunk, u8{0});
                    write_exact(file, offset, chunk);
                }
                continue;
            }
            reader(offset, chunk);
            if (fixed_vhd) {
                write_exact(file, offset, chunk);
                continue;
            }
            // Preserve sparse allocation within populated 1 MiB chunks as
            // well. Coalesce adjacent nonzero 4 KiB pages into one write.
            const std::span<const u8> bytes(chunk);
            constexpr auto page_size = SparseSdImage::page_size;
            const auto populated = [&](std::size_t index) {
                return std::ranges::any_of(bytes.subspan(index, page_size),
                                           [](u8 byte) { return byte != 0; });
            };
            for (std::size_t index = 0; index < bytes.size();) {
                if (!populated(index)) {
                    index += page_size;
                    continue;
                }
                const auto start = index;
                do {
                    index += page_size;
                } while (index < bytes.size() && populated(index));
                write_exact(file, offset + start, bytes.subspan(start, index - start));
            }
        }
        if (progress)
            progress(size, size);
    });
}
} // namespace

namespace {
void check_msc_vhd(const std::filesystem::path& path, std::size_t bytes) {
    // The current monochrome MSC profile exposes roughly 3 MiB. Do not
    // admit these small, non-SD geometries through FileSdImage::open().
    if (requested_format(path) != SdImageFormat::FixedVhd || bytes < 3 * chunk_size ||
        bytes > 8 * chunk_size || bytes % 512)
        throw Fault("MSC mount requires a fixed VHD of 3..8 MiB");
}
} // namespace
void stage_sd_mount(const SdController& card, const std::filesystem::path& path) {
    if (!card.present() || card.busy())
        throw Fault("SD card is busy");
    (void)read_sd_volume_usage(card);
    if (card.file_backed()) {
        card.export_file_image(path);
        return;
    }
    write_image(
        path, card.capacity(), [&](u64 offset, std::span<u8> out) { card.read_media(offset, out); },
        [](u64, u64) { return false; }, {});
}
void write_msc_mount_image(const std::filesystem::path& path, std::span<const u8> disk) {
    check_msc_vhd(path, disk.size());
    create_image(path, disk.size(), [&](std::FILE* file, bool) { write_exact(file, 0, disk); });
}
std::vector<u8> read_msc_mount_image(const std::filesystem::path& path, std::size_t bytes) {
    check_msc_vhd(path, bytes);
    auto file = open_locked(path, false, true);
    const auto stamp = file_stamp(file.get());
    if (stamp.size != bytes + 512)
        throw Fault("MSC staging disk size changed");
    Footer footer{};
    read_exact(file.get(), bytes, footer);
    if (!std::equal(footer.begin(), footer.begin() + 8, "conectix") ||
        get_be(footer, 12, 4) != 0x00010000 ||
        get_be(footer, 16, 8) != std::numeric_limits<u64>::max() ||
        get_be(footer, 40, 8) != bytes || get_be(footer, 48, 8) != bytes ||
        get_be(footer, 60, 4) != 2 || get_be(footer, 64, 4) != checksum(footer) || footer[84])
        throw Fault("Invalid fixed VHD staging disk; detach it without resizing or converting");
    std::vector<u8> disk(bytes);
    read_exact(file.get(), 0, disk);
    if (file_stamp(file.get()) != stamp)
        throw Fault("MSC staging disk changed during readback");
    return disk;
}

struct FileSdImage::Impl {
    File file;
    u64 capacity = 0;
    FileStamp stamp{};
    bool writable = false;
    SdImageFormat format = SdImageFormat::Raw;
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
void FileSdImage::check_export_target(const std::filesystem::path& path) {
    if (std::filesystem::exists(path))
        (void)open_locked(path, false);
}
std::shared_ptr<FileSdImage> FileSdImage::open(const std::filesystem::path& path, bool writable) {
    auto impl = std::make_unique<Impl>();
    impl->file = open_locked(path, writable);
    impl->stamp = file_stamp(impl->file.get());
    const auto size = impl->stamp.size;
    const auto requested = requested_format(path);
    if (size < 512 || size > SparseSdImage::max_capacity + 512)
        throw Fault("Unsupported SD image capacity");
    Footer footer{}, first{};
    read_exact(impl->file.get(), 0, first);
    read_exact(impl->file.get(), size - 512, footer);
    const auto has_cookie = [](const Footer& data, std::string_view cookie) {
        return std::equal(cookie.begin(), cookie.end(), data.begin(),
                          [](char a, u8 b) { return u8(a) == b; });
    };
    if (requested == SdImageFormat::FixedVhd || has_cookie(footer, "conectix")) {
        if (!has_cookie(footer, "conectix") || get_be(footer, 12, 4) != 0x00010000 ||
            get_be(footer, 16, 8) != std::numeric_limits<u64>::max() ||
            get_be(footer, 60, 4) != 2 || get_be(footer, 64, 4) != checksum(footer) ||
            footer[84] != 0 || get_be(footer, 48, 8) != size - 512)
            throw Fault("Invalid or unsupported VHD (only unmodified fixed-size VHD supported)");
        impl->capacity = size - 512;
        impl->format = SdImageFormat::FixedVhd;
    } else {
        // Reject recognizable containers even if renamed with a RAW extension.
        // Only these signatures are probed; arbitrary RAW data remains opaque.
        if (has_cookie(first, "vhdxfile") || has_cookie(first, "conectix") ||
            has_cookie(first, "KDMV") || has_cookie(first, "QFI\xfb") ||
            has_cookie(footer, "koly") || get_be(first, 64, 4) == 0x7f10dabe)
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
void FileSdImage::create(const std::filesystem::path& path, u64 capacity,
                         const Progress& progress) {
    if (!supported(capacity))
        throw Fault("Unsupported SD capacity");
    const auto format = requested_format(path);
    const auto no_hole = [](u64, u64) { return false; };
    if (SparseSdImage::supported_size(capacity)) {
        const auto media = SparseSdImage::formatted(capacity);
        if (format == SdImageFormat::Raw) {
            // Only initialized FAT/MBR pages need writes. Keep exclusive creation
            // and syncing on the same handle, rather than reopening a raw file.
            create_image(path, capacity, [&](std::FILE* file, bool) {
                u64 done = 0;
                for (const auto& [index, page] : media.pages()) {
                    if (progress)
                        progress(done++, media.pages().size());
                    write_exact(file, u64(index) * SparseSdImage::page_size, *page);
                }
                if (progress)
                    progress(capacity, capacity);
            });
        } else {
            write_image(
                path, capacity, [&](u64 offset, std::span<u8> out) { media.read(offset, out); },
                no_hole, progress);
        }
    } else {
        const auto media = make_sd_image(std::size_t(capacity));
        write_image(
            path, capacity,
            [&](u64 offset, std::span<u8> out) {
                std::copy_n(media.begin() + std::size_t(offset), out.size(), out.begin());
            },
            no_hole, progress);
    }
}
void FileSdImage::convert(const std::filesystem::path& source,
                          const std::filesystem::path& destination, const Progress& progress) {
    auto input = open(source, false);
    const auto phase = [&](u64 step) -> Progress {
        if (!progress)
            return {};
        return
            [step, &progress](u64 current, u64 size) { progress(step * size + current, 3 * size); };
    };
    const auto identity = input->digest(phase(0));
    input->export_image(destination, phase(1));
    // Only remove an output created by this invocation. In particular the
    // exclusive create above may have refused a pre-existing destination.
    try {
        auto output = open(destination, false);
        if (input->digest() != identity || output->size() != input->size() ||
            output->format() != requested_format(destination) ||
            output->digest(phase(2)) != identity)
            throw Fault("SD image conversion verification failed; do not use the output");
    } catch (...) {
        std::error_code ignored;
        std::filesystem::remove(destination, ignored);
        throw;
    }
}

u64 FileSdImage::size() const noexcept {
    return impl_->capacity;
}
bool FileSdImage::writable() const noexcept {
    return impl_->writable;
}
SdImageFormat FileSdImage::format() const noexcept {
    return impl_->format;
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
void FileSdImage::apply_sector_changes(const SdSectorChanges& changes) {
    if (!writable())
        throw Fault("SD image is read-only");
    impl_->verify();
    SdSectorChanges before;
    for (const auto& [lba, sector] : changes) {
        if (lba >= size() / 512)
            throw Fault("SD edit outside media capacity");
        SdSector old{};
        read(lba * 512, old);
        if (old != sector)
            before.emplace(lba, old);
    }
    if (before.empty())
        return;
    auto* file = impl_->file.get();
    // The exclusive handle stays open; invalidate hashes before the first write.
    for (const auto& [lba, sector] : before) {
        (void)sector;
        impl_->hashes[std::size_t(lba * 512 / chunk_size)].clear();
    }
    auto last = before.begin();
    try {
        for (auto it = before.begin(); it != before.end(); ++it) {
            last = std::next(it); // include a potentially partial failing sector
            write_exact(file, it->first * 512, changes.at(it->first));
        }
        sync_file(file);
        for (const auto& [lba, sector] : before) {
            (void)sector;
            SdSector verify{};
            read_exact(file, lba * 512, verify);
            if (verify != changes.at(lba))
                throw Fault("SD edit readback failed");
        }
        impl_->stamp = file_stamp(file);
    } catch (...) {
        const auto original = std::current_exception();
        try {
            std::clearerr(file);
            for (auto it = before.begin(); it != last; ++it)
                write_exact(file, it->first * 512, it->second);
            sync_file(file);
            for (auto it = before.begin(); it != last; ++it) {
                SdSector verify{};
                read_exact(file, it->first * 512, verify);
                if (verify != it->second)
                    throw Fault("SD rollback readback failed");
            }
            impl_->stamp = file_stamp(file);
        } catch (...) {
            throw Fault("SD image rollback failed; detach the image and check its filesystem");
        }
        std::rethrow_exception(original);
    }
}
void FileSdImage::flush() const {
    if (writable())
        sync_file(impl_->file.get());
}
std::string FileSdImage::digest(const Progress& progress) const {
    flush();
    impl_->verify();
    std::vector<u8> chunk(std::size_t(chunk_size), 0);
    const std::string zero_hash = sha256(chunk);
    std::string manifest = "E98SD-FILE-1:" + std::to_string(size()) + ':';
    manifest.reserve(manifest.size() + impl_->hashes.size() * 64);
    for (std::size_t i = 0; i < impl_->hashes.size(); ++i) {
        if (progress)
            progress(u64(i) * chunk_size, size());
        auto& hash = impl_->hashes[i];
        if (hash.empty()) {
            const u64 offset = u64(i) * chunk_size;
            const bool hole = zero_range(impl_->file.get(), offset, chunk_size);
            if (hole) {
                hash = zero_hash;
            } else {
                read(offset, chunk);
                hash = std::ranges::all_of(chunk, [](u8 byte) { return byte == 0; })
                           ? zero_hash
                           : sha256(chunk);
            }
        }
        manifest += hash;
    }
    impl_->verify();
    if (progress)
        progress(size(), size());
    return sha256({reinterpret_cast<const u8*>(manifest.data()), manifest.size()});
}
void FileSdImage::export_image(const std::filesystem::path& path, const Progress& progress) const {
    flush();
    impl_->verify();
    write_image(
        path, size(), [&](u64 offset, std::span<u8> out) { read(offset, out); },
        [&](u64 offset, u64 length) {
            impl_->verify();
            return zero_range(impl_->file.get(), offset, length);
        },
        progress);
    impl_->verify();
}
} // namespace emu98
