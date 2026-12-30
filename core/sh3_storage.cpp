#include "sh3_storage.hpp"
#include "native_storage.hpp"
#include "emu98/storage_path.hpp"
#include "emu98/bfile.hpp"

#include <algorithm>
#include <set>

namespace emu98 {
namespace {
constexpr u32 dispatcher = 0x80010070;
constexpr u32 argument = 0x100, name_buffer = 0x200, info = 0x400, buffer = 0x800;
constexpr u32 max_size = 0x400000;
constexpr std::string_view device = "\\\\fls0";
constexpr std::string_view hex = "0123456789ABCDEF";
std::string encode(std::string_view raw) {
    std::string escaped;
    for (unsigned char c : raw) {
        if (c < 32 || c > 126 || c == '%' || c == '/' || c == '\\' || c == ':') {
            escaped += '%';
            escaped += hex[c >> 4];
            escaped += hex[c & 15];
        } else {
            escaped += char(c);
        }
    }
    return escaped;
}
std::string decode(std::string_view escaped) {
    std::string raw;
    for (std::size_t i = 0; i < escaped.size(); ++i) {
        auto c = u8(escaped[i]);
        if (c == '%') {
            if (i + 2 >= escaped.size())
                throw Fault("Truncated native filename escape");
            const auto hi = hex.find(escaped[++i]);
            const auto lo = hex.find(escaped[++i]);
            if (hi == hex.npos || lo == hex.npos)
                throw Fault("Invalid native filename escape");
            c = u8(16 * hi + lo);
        }
        if (c < 32 || c == 127 || c == '/' || c == '\\' || c == ':' || c == '*' || c == '?')
            throw Fault("Unsafe native filename");
        raw += char(c);
    }
    if (raw.empty() || raw.size() > 12 || raw == "." || raw == ".." || encode(raw) != escaped)
        throw Fault("Invalid native filename");
    return raw;
}
std::string native_path(const std::string& guest) {
    const auto slash = guest.find('/');
    if (slash == std::string::npos)
        return decode(guest);
    return decode(std::string_view(guest).substr(0, slash)) + "\\" +
           decode(std::string_view(guest).substr(slash + 1));
}
void verify_cold_boot(const Machine& machine, std::span<const u8> image) {
    const auto after = machine.flash_image();
    // Like the native SH4A reader, admit only observed allocation-table
    // normalization in the metadata sector, never changes to payload/OS.
    constexpr std::size_t begin = 0x270000, end = 0x280000;
    if (!std::equal(image.begin(), image.begin() + begin, after.begin()) ||
        !std::equal(image.begin() + end, image.end(), after.begin() + end) ||
        !std::equal(image.begin() + begin, image.begin() + end, after.begin() + begin,
                    [](u8 before, u8 now) { return (before & now) == now; }))
        throw Fault("Native SH3 cold boot modified unexpected flash");
}
} // namespace

std::unique_ptr<Machine> open_sh3_storage_reader(const Machine& source,
                                                 const std::function<bool()>& cancelled) {
    if (source.profile.architecture != CpuArchitecture::sh3 ||
        (source.nor_status() && source.nor_status()->busy))
        throw Fault("Native SH3 storage requires an SH3 machine with idle NOR");
    (void)inspect_bfile_abi(source.flash_image());
    auto copy = Machine::open_image(source.flash_image(), true, NorProfile{}, source.profile.id);
    detail::storage_run(*copy, 25'000'000, cancelled);
    if (!copy->sh3_storage_idle())
        throw Fault("Native SH3 storage did not reach a verified idle context");
    verify_cold_boot(*copy, source.flash_image());
    return copy;
}
Sh3Storage::Sh3Storage(Machine& machine) : machine_(machine) {
    if (!machine_.sh3_storage_idle())
        throw Fault("Pause the SH3 calculator at a recognizable native idle screen");
    (void)inspect_bfile_abi(machine_.flash_image());
    allocate();
}
void Sh3Storage::allocate() {
    scratch_ = call(0xacd, {0x2000});
    if (scratch_ < 0x88000000 || scratch_ > 0x8807e000 || (scratch_ & 3u))
        throw Fault("Native SH3 allocation failed");
}
u32 Sh3Storage::call(u32 id, std::initializer_list<u32> args) {
    if (cancel_ && cancel_())
        throw Fault("Storage operation cancelled");
    const auto result = machine_.call_storage_os(dispatcher, id, args, cancel_);
    if (!machine_.unknown_mmio().empty() || machine_.nor_status()->busy ||
        machine_.nor_status()->rejected)
        throw Fault("Native SH3 storage encountered an unexpected hardware state");
    return result;
}
void Sh3Storage::check(u32 id, u32 expected, std::initializer_list<u32> args) {
    if (call(id, args) != expected)
        throw Fault("Native SH3 Bfile syscall failed: " + std::to_string(id));
}
void Sh3Storage::close() {
    if (scratch_) {
        call(0xacc, {scratch_});
        scratch_ = 0;
    }
}
void Sh3Storage::path(const std::string& guest) {
    const auto full = std::string(device) + (guest.empty() ? "" : "\\" + guest);
    if (full.size() >= argument / 2)
        throw Fault("Native SH3 path too long");
    auto address = scratch_;
    for (unsigned char c : full) {
        machine_.write(address, 2, c);
        address += 2;
    }
    machine_.write(address, 2, 0);
}
std::vector<UsbEntry> Sh3Storage::scan(const std::string& directory) {
    path(directory.empty() ? "*" : decode(directory) + "\\*");
    machine_.write(scratch_ + argument, 4, 0xffffffff);
    auto result =
        call(0x43b, {scratch_, scratch_ + argument, scratch_ + name_buffer, scratch_ + info});
    const auto handle = machine_.read(scratch_ + argument, 4);
    const bool found = result == 0;
    std::vector<UsbEntry> entries;
    std::set<std::string> names;
    while (result == 0) {
        std::string raw;
        bool terminated = false;
        for (u32 i = 0; i < 13; ++i) {
            const auto c = machine_.read(scratch_ + name_buffer + 2 * i, 2);
            if (!c) {
                terminated = true;
                break;
            }
            if (c > 255)
                throw Fault("Unsupported native SH3 filename encoding");
            raw += char(c);
        }
        if (!terminated || entries.size() >= 4096)
            throw Fault("Invalid native SH3 directory enumeration");
        const auto name = encode(raw);
        (void)decode(name);
        if (!names.insert(name).second)
            throw Fault("Duplicate native SH3 directory entry");
        const auto type = machine_.read(scratch_ + info + 2, 2);
        const auto size = machine_.read(scratch_ + info + 8, 4);
        if (type == 0 && directory.empty())
            entries.push_back({name, {}, 0});
        // CASIOWIN distinguishes the stock application/resource/archive file
        // classes. Admit only the observed type/extension pairs as byte files.
        else if ((type == 1 ||
                  (type == 2 && detail::uppercase_storage_name(name).ends_with(".G1A")) ||
                  (type == 3 && detail::uppercase_storage_name(name).ends_with(".G1E")) ||
                  (type == 4 && detail::uppercase_storage_name(name).ends_with(".G1L")) ||
                  (type == 5 && detail::uppercase_storage_name(name).ends_with(".G1N")) ||
                  (type == 6 && detail::uppercase_storage_name(name).ends_with(".G1M"))) &&
                 size <= max_size)
            entries.push_back({directory, name, size});
        else
            throw Fault("Unsupported native SH3 entry type: " + std::to_string(type) +
                        " size=" + std::to_string(size));
        result = call(0x43c, {handle, scratch_ + name_buffer, scratch_ + info});
    }
    // Original Bfile reports -16 for an empty child wildcard.
    if (result != 0xffffffff && !(result == 0xfffffff0 && !found && !directory.empty()))
        throw Fault("Native SH3 directory enumeration failed: " + std::to_string(result) +
                    " dir=" + directory);
    if (found)
        check(0x43d, 0, {handle});

    return entries;
}
std::vector<UsbEntry> Sh3Storage::list() {
    auto entries = scan({});
    const auto roots = entries;
    for (const auto& entry : roots) {
        if (!entry.name.empty())
            continue;
        auto files = scan(entry.directory);
        if (files.size() > 4096 - entries.size())
            throw Fault("Native SH3 catalog exceeds limit");
        entries.insert(entries.end(), files.begin(), files.end());
    }
    return entries;
}
u32 Sh3Storage::free_bytes() {
    path({});
    check(0x42e, 0, {scratch_, scratch_ + argument});
    const auto size = machine_.read(scratch_ + argument, 4);
    if (size > max_size)
        throw Fault("Invalid native SH3 free-space count");
    return size;
}
std::vector<u8> Sh3Storage::get(const std::string& guest) {
    path(native_path(guest));
    const auto handle = call(0x42c, {scratch_, 1, 0});
    if (handle & 0x80000000u)
        throw Fault("Native SH3 file open failed");
    const auto size = call(0x42f, {handle});
    if (size > max_size)
        throw Fault("Invalid native SH3 file size");
    std::vector<u8> data(size);
    for (u32 off = 0; off < size; off += 4096) {
        const auto count = std::min<u32>(4096, size - off);
        check(0x432, count, {handle, scratch_ + buffer, count, off});
        for (u32 i = 0; i < count; ++i)
            data[off + i] = u8(machine_.read(scratch_ + buffer + i, 1));
    }
    check(0x42d, 0, {handle});
    return data;
}
void Sh3Storage::put(const std::string& guest, std::span<const u8> data) {
    if (!catalog_file_path(guest))
        throw Fault("Invalid guest file path");
    if (data.empty() || data.size() > native_storage_capacity)
        throw Fault("Invalid native SH3 import size");
    path(native_path(guest));
    const auto existing = call(0x42c, {scratch_, 1, 0});
    if (!(existing & 0x80000000u)) {
        check(0x42d, 0, {existing});
        throw Fault("Refusing to overwrite native SH3 file");
    }
    machine_.write(scratch_ + argument, 4, u32(data.size()));
    check(0x434, 0, {scratch_, 1, scratch_ + argument});
    const auto handle = call(0x42c, {scratch_, 2, 0});
    if (handle & 0x80000000u)
        throw Fault("Native SH3 write open failed");
    for (u32 off = 0; off < data.size(); off += 4096) {
        const auto count = std::min<u32>(4096, u32(data.size()) - off);
        for (u32 i = 0; i < count; ++i)
            machine_.write(scratch_ + buffer + i, 1, data[off + i]);
        check(0x435, count, {handle, scratch_ + buffer, count});
    }
    check(0x42d, 0, {handle});
    if (!std::ranges::equal(data, get(guest)))
        throw Fault("Native SH3 write readback mismatch");
}
void Sh3Storage::mkdir(const std::string& guest) {
    if (!detail::valid_storage_component(guest, 8))
        throw Fault("Invalid native SH3 directory name");
    path(decode(guest));
    check(0x434, 0, {scratch_, 5, 0});
}
void Sh3Storage::remove(const std::string& guest) {
    path(native_path(guest));
    check(0x439, 0, {scratch_, 0});
}
void Sh3Storage::remove_file(const std::string& guest) {
    remove(guest);
}
void Sh3Storage::remove_empty_directory(const std::string& guest) {
    if (!scan(guest).empty())
        throw Fault("Native SH3 directory is not empty");
    remove(guest);
}
void Sh3Storage::optimize_storage() {
    // Use the original Memory Manager, not a host-side Flash rearrangement.
    // This is an explicit UI transition on the disposable transaction fork.
    // Release the Bfile scratch allocation before switching applications.
    const auto before_free = free_bytes();
    close();
    const auto tap = [&](const char* key, u64 budget) {
        machine_.key(key);
        detail::storage_run(machine_, budget, cancel_);
    };
    const auto menu_header = [&] {
        const auto lcd = std::span<const u8>(machine_.visible_lcd());
        const auto digest = sha256(lcd.first(128));
        return digest == "4f9a8bd93aa409e13c84806c86c0303b53dcf49474b4609f968d703fb3eab038" ||
               digest == "d6e463094cf26282475d80ae549775d1743f6b9c0db9d2aa592b107063a2b592";
    };
    tap("MENU", 12'000'000);
    if (!menu_header() || !machine_.sh3_storage_idle())
        throw Fault("SH3 optimization could not enter the original main menu");
    tap("F", 12'000'000); // native hexadecimal menu shortcut: MEMORY
    const auto memory_screen = sha256(machine_.visible_lcd());
    constexpr std::string_view memory_classic =
        "f18a0c0288be38f78d75537d69c9043584ebbfaf5a1ea2d086e36c470cfa8f25";
    constexpr std::string_view memory_gii =
        "b1871b8eef0e9825eb463b405958b5d094363319ca5a4838d04a42561745897a";
    constexpr std::string_view complete_classic =
        "c4168afe6775f8dc88b21985c208a8c2d783016d54c831d18e4864204350a931";
    constexpr std::string_view complete_gii =
        "f78c59baf5ae008576c205b1e59fff26e6506c7b3855d5d698ec7a954b9e6138";
    if ((memory_screen != memory_classic && memory_screen != memory_gii) ||
        !machine_.sh3_storage_idle())
        throw Fault("Unrecognized SH3 Memory Manager screen");
    machine_.key("F5");
    const auto complete = memory_screen == memory_classic ? complete_classic : complete_gii;
    bool done = false;
    // Bounded polling at safe instruction boundaries, without injecting input
    // into a running Flash erase/program operation.
    for (unsigned attempt = 0; attempt < 60; ++attempt) {
        if (cancel_ && cancel_())
            throw Fault("Storage operation cancelled");
        machine_.run(5'000'000);
        if (sha256(machine_.visible_lcd()) == complete && machine_.sh3_storage_idle()) {
            done = true;
            break;
        }
    }
    if (!done)
        throw Fault("SH3 original optimizer did not report completion");
    tap("EXIT", 12'000'000);
    if (sha256(machine_.visible_lcd()) != memory_screen || !machine_.sh3_storage_idle())
        throw Fault("SH3 original optimizer did not return to Memory Manager");
    tap("MENU", 12'000'000);
    if (!menu_header() || !machine_.sh3_storage_idle())
        throw Fault("SH3 original optimizer did not return to main menu");
    allocate();
    if (free_bytes() < before_free)
        throw Fault("SH3 optimization unexpectedly reduced free storage");
}
} // namespace emu98
