#include "msc_mount.hpp"
#include "emu98/msc_mount.hpp"
#include "emu98/sd_catalog.hpp"
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <iostream>
#include <thread>
#include <random>
#include <string>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <virtdisk.h>
#include <winioctl.h>
#endif

namespace emu98 {
// FAT reserves 11 bytes, including the entire parenthesized instance ID.
// Use native OEM double-byte characters only when they fit without splitting.
std::array<u8, 11> msc_mount_label(std::u16string_view rom, unsigned instance) {
    std::string suffix = std::to_string(instance);
    if (suffix.size() > 8) {
        // Prefix base-36 with a letter to disambiguate decimal IDs.
        suffix.clear();
        do {
            suffix += "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ"[instance % 36];
            instance /= 36;
        } while (instance);
        suffix += 'X';
        std::ranges::reverse(suffix);
    }
    const auto room = 9 - suffix.size();
    if (rom.size() > room && (rom.starts_with(u"FX-") || rom.starts_with(u"fx-")))
        rom.remove_prefix(3);
    std::string stem;
    for (const char16_t c : rom) {
        if (stem.size() == room)
            break;
        if (c >= 'a' && c <= 'z')
            stem += char(c - 'a' + 'A');
        else if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_' ||
                 (c == ' ' && !stem.empty()))
            stem += char(c);
#ifdef _WIN32
        else if (c >= 0x80 && (c < 0xd800 || c > 0xdfff)) {
            const auto wide = wchar_t(c);
            char bytes[2]{};
            BOOL fallback = FALSE;
            if (WideCharToMultiByte(CP_OEMCP, WC_NO_BEST_FIT_CHARS, &wide, 1, bytes, 2, nullptr,
                                    &fallback) == 2 &&
                !fallback && IsDBCSLeadByteEx(CP_OEMCP, BYTE(bytes[0]))) {
                if (stem.size() + 2 > room)
                    break;
                stem.append(bytes, 2);
            }
        }
#endif
    }
    if (stem.empty())
        stem = std::string("EMU98").substr(0, room);
    stem += '(';
    stem += suffix;
    stem += ')';
    std::array<u8, 11> label;
    label.fill(' ');
    std::ranges::copy(stem, label.begin());
    return label;
}
namespace {
#ifdef _WIN32
class Handle {
  public:
    explicit Handle(HANDLE handle = INVALID_HANDLE_VALUE) : handle_(handle) {}
    ~Handle() {
        if (valid())
            CloseHandle(handle_);
    }
    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;
    bool valid() const {
        return handle_ != INVALID_HANDLE_VALUE && handle_ != nullptr;
    }
    HANDLE get() const {
        return handle_;
    }
    HANDLE* out() {
        return &handle_;
    }

  private:
    HANDLE handle_;
};
void require_win(DWORD error, const char* operation) {
    if (error != ERROR_SUCCESS)
        throw Fault(std::string(operation) + " failed (Windows error " + std::to_string(error) +
                    "); run with administrator permissions and close open disk files");
}
bool device_number(HANDLE handle, DWORD& number) {
    STORAGE_DEVICE_NUMBER device{};
    DWORD bytes = 0;
    if (!DeviceIoControl(handle, IOCTL_STORAGE_GET_DEVICE_NUMBER, nullptr, 0, &device,
                         DWORD(sizeof(device)), &bytes, nullptr) ||
        device.DeviceType != FILE_DEVICE_DISK)
        return false;
    number = device.DeviceNumber;
    return true;
}
class NativeMount {
  public:
    explicit NativeMount(const std::filesystem::path& path, bool readonly) : readonly_(readonly) {
        // Microsoft VHD provider GUID (virtdisk.h). Defining it locally avoids
        // relying on an SDK-specific external GUID definition at link time.
        constexpr GUID microsoft{
            0xec984aec, 0xa0f9, 0x47e9, {0x90, 0x1f, 0x71, 0x41, 0x5a, 0x66, 0x34, 0x5b}};
        VIRTUAL_STORAGE_TYPE type{VIRTUAL_STORAGE_TYPE_DEVICE_VHD, microsoft};
        OPEN_VIRTUAL_DISK_PARAMETERS open{};
        open.Version = OPEN_VIRTUAL_DISK_VERSION_1;
        open.Version1.RWDepth = 1;
        const auto access = VIRTUAL_DISK_ACCESS_MASK(
            (readonly ? VIRTUAL_DISK_ACCESS_ATTACH_RO : VIRTUAL_DISK_ACCESS_ATTACH_RW) |
            VIRTUAL_DISK_ACCESS_DETACH | VIRTUAL_DISK_ACCESS_GET_INFO);
        require_win(OpenVirtualDisk(&type, path.c_str(), access, OPEN_VIRTUAL_DISK_FLAG_NONE, &open,
                                    disk_.out()),
                    "OpenVirtualDisk");
        ATTACH_VIRTUAL_DISK_PARAMETERS attach{};
        attach.Version = ATTACH_VIRTUAL_DISK_VERSION_1;
        // No permanent lifetime: closing our last handle also detaches on
        // cancellation or an exception. The staging file itself is retained.
        require_win(AttachVirtualDisk(disk_.get(), nullptr,
                                      readonly ? ATTACH_VIRTUAL_DISK_FLAG_READ_ONLY
                                               : ATTACH_VIRTUAL_DISK_FLAG_NONE,
                                      0, &attach, nullptr),
                    "AttachVirtualDisk");
    }

    std::wstring volume_name() const {
        // Only match a letter whose device number belongs to this VHD.
        wchar_t physical[1024]{};
        ULONG bytes = ULONG(sizeof(physical));
        require_win(GetVirtualDiskPhysicalPath(disk_.get(), &bytes, physical),
                    "GetVirtualDiskPhysicalPath");
        DWORD wanted = 0;
        {
            Handle device(CreateFileW(physical, 0, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                                      OPEN_EXISTING, 0, nullptr));
            if (!device.valid() || !device_number(device.get(), wanted))
                throw Fault("Cannot identify the attached MSC staging disk");
        }
        std::wstring volume;
        const auto drives = GetLogicalDrives();
        for (unsigned i = 0; i < 26; ++i) {
            if (!(drives & (1u << i)))
                continue;
            auto name = std::wstring(L"\\\\.\\X:");
            name[4] = wchar_t(L'A' + i);
            Handle candidate(CreateFileW(name.c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                         nullptr, OPEN_EXISTING, 0, nullptr));
            DWORD number = 0;
            if (candidate.valid() && device_number(candidate.get(), number) && number == wanted) {
                if (!volume.empty())
                    throw Fault("MSC staging disk has multiple mounted volumes");
                volume = std::move(name);
            }
        }
        return volume;
    }

    std::filesystem::path drive_root() const {
        for (unsigned i = 0; i < 100; ++i) {
            const auto volume = volume_name();
            if (!volume.empty()) {
                // A drive letter can appear before the FAT driver is ready.
                const auto root = volume.substr(4, 2) + L"\\";
                wchar_t kind[32]{};
                if (GetVolumeInformationW(root.c_str(), nullptr, 0, nullptr, nullptr, nullptr, kind,
                                          32) &&
                    (std::wstring_view(kind) == L"FAT" || std::wstring_view(kind) == L"FAT32"))
                    return std::filesystem::path(root);
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
        throw Fault("Windows did not expose the staging FAT volume; the VHD has been retained");
    }

    void detach() {
        const auto volume = volume_name();
        if (volume.empty())
            throw Fault("MSC staging volume has no drive letter; detach it manually");
        // Re-identify the exact disk immediately before locking the volume.
        wchar_t physical[1024]{};
        ULONG bytes = ULONG(sizeof(physical));
        require_win(GetVirtualDiskPhysicalPath(disk_.get(), &bytes, physical),
                    "GetVirtualDiskPhysicalPath");
        DWORD wanted = 0;
        {
            Handle device(CreateFileW(physical, 0, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                                      OPEN_EXISTING, 0, nullptr));
            if (!device.valid() || !device_number(device.get(), wanted))
                throw Fault("Cannot identify the attached MSC staging disk");
        }
        {
            Handle mounted(CreateFileW(
                volume.c_str(), readonly_ ? GENERIC_READ : (GENERIC_READ | GENERIC_WRITE),
                FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr));
            DWORD number = 0;
            if (!mounted.valid() || !device_number(mounted.get(), number) || number != wanted)
                throw Fault("MSC staging volume changed before dismount");
            DWORD returned = 0;
            // Explorer can keep its directory handle for a short time after
            // the window closes. Retry on this verified volume handle only.
            for (unsigned attempt = 0;; ++attempt) {
                if (DeviceIoControl(mounted.get(), FSCTL_LOCK_VOLUME, nullptr, 0, nullptr, 0,
                                    &returned, nullptr))
                    break;
                const DWORD error = GetLastError();
                if (attempt >= 20 ||
                    (error != ERROR_ACCESS_DENIED && error != ERROR_SHARING_VIOLATION &&
                     error != ERROR_LOCK_VIOLATION))
                    require_win(error, "Lock staging volume");
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
            }
            if (!readonly_ && !FlushFileBuffers(mounted.get()))
                require_win(GetLastError(), "Flush staging volume");
            if (!DeviceIoControl(mounted.get(), FSCTL_DISMOUNT_VOLUME, nullptr, 0, nullptr, 0,
                                 &returned, nullptr))
                require_win(GetLastError(), "Dismount staging volume");
        }
        require_win(DetachVirtualDisk(disk_.get(), DETACH_VIRTUAL_DISK_FLAG_NONE, 0),
                    "DetachVirtualDisk");
    }

  private:
    bool readonly_;
    Handle disk_;
};
#endif
} // namespace

std::shared_ptr<const unsigned> reserve_msc_mount_id() {
    // A second process also starts counting its windows at one. The named
    // object only reserves a number and disappears when the window closes.
    static std::atomic<unsigned> next{0};
#ifdef _WIN32
    struct Reservation {
        unsigned id;
        Handle handle;
        explicit Reservation(unsigned number) : id(number) {}
    };
    for (;;) {
        const auto id = ++next;
        const auto name = L"Local\\Emu98.Storage." + std::to_wstring(id);
        auto lease = std::make_shared<Reservation>(id);
        SetLastError(ERROR_SUCCESS);
        *lease->handle.out() = CreateMutexW(nullptr, FALSE, name.c_str());
        const auto error = GetLastError();
        if (!lease->handle.valid())
            require_win(error, "CreateMutexW");
        if (error != ERROR_ALREADY_EXISTS)
            return {lease, &lease->id};
    }
#else
    return std::make_shared<unsigned>(++next);
#endif
}

bool visit_host_volume(const std::filesystem::path& path, bool manual, bool readonly,
                       const std::function<bool(const std::filesystem::path&)>& confirm) {
#ifdef _WIN32
    if (!manual) {
        NativeMount mount(path, readonly);
        const bool commit = confirm(mount.drive_root());
        mount.detach();
        return commit;
    }
#else
    (void)readonly;
    if (!manual)
        throw Fault("Automatic system mounting is currently available on Windows only");
#endif
    return confirm(path);
}

std::optional<std::vector<u8>>
edit_host_msc_disk(const std::filesystem::path& path, std::span<const u8> disk, bool manual,
                   const std::function<bool(const std::filesystem::path&)>& confirm,
                   std::u16string_view rom_name, unsigned instance, const MscMountReview& review) {
#ifndef _WIN32
    if (!manual)
        throw Fault("Automatic system mounting is currently available on Windows only; "
                    "use --msc-mount-manual for offline staging");
#endif
    if (!confirm)
        throw Fault("MSC staging confirmation callback missing");
    const auto absolute = path.empty() ? std::filesystem::temp_directory_path() /
                                             ("emu98-" + std::to_string(instance) + "-" +
                                              std::to_string(std::random_device{}()) + ".vhd")
                                       : std::filesystem::absolute(path);
    std::vector<u8> staged(disk.begin(), disk.end());
    label_fat_image(staged, msc_mount_label(rom_name, instance));
    write_msc_mount_image(absolute, staged);
    // The exclusive create above must succeed before arming cleanup. All Windows
    // volume and VHD handles below are destroyed before this guard runs.
    struct Staging {
        const std::filesystem::path& file;
        ~Staging() {
            std::error_code ec;
            std::filesystem::remove(file, ec);
        }
    } cleanup{absolute};
    for (;;) {
        const bool commit = visit_host_volume(absolute, manual, false, confirm);
        if (!commit)
            return std::nullopt;
        // Release the VHD handle before exclusive readback. Keep the original
        // staging file alive across retries, including a refused VHD footer.
        try {
            auto edited = read_msc_mount_image(absolute, disk.size());
            // A label alone must not trigger USB writeback or advance the guest.
            if (edited == staged)
                return std::vector<u8>(disk.begin(), disk.end());
            if (review.apply)
                review.apply(edited);
            return edited;
        } catch (const std::exception& error) {
            if (!review.retry)
                throw;
            if (!review.retry(error))
                return std::nullopt;
        }
    }
}

void mount_msc_storage(Session& session, const std::filesystem::path& path, bool manual,
                       const std::filesystem::path& rom) {
    static const auto instance = reserve_msc_mount_id();
    (void)session.edit_giii_usb_volume([&](std::span<const u8> disk) {
        const auto edited = edit_host_msc_disk(
            path, disk, manual,
            [&](const auto& root) {
                if (manual)
                    std::cerr
                        << "Created staging VHD: " << root
                        << "\n"
                           "Mount the VHD using the host OS, edit ordinary files, then safely "
                           "unmount it before continuing. Do not edit @MainMem.\n";
                else
                    std::cerr << "Windows attached the disk at " << root
                              << ". Edit it in File Explorer.\n"
                                 "Do not format or edit @MainMem.\n";
                std::cerr << "Close all files and Explorer windows on the staging drive.\n"
                             "Type commit to apply the changes, or anything else to discard: "
                          << std::flush;
                std::string answer;
                return bool(std::getline(std::cin, answer)) && answer == "commit";
            },
            rom.stem().u16string(), *instance);
        if (!edited) {
            std::cerr << "Discarded changes.\n";
            return std::vector<u8>(disk.begin(), disk.end());
        }
        std::cerr << "Verifying detached staging disk and native storage transaction...\n";
        return *edited;
    });
    std::cerr << "MSC mount session finished.\n";
}
} // namespace emu98
