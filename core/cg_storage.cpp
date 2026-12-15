#include "cg_storage.hpp"
#include <algorithm>
#include <set>

namespace emu98 {
namespace {
// Published Prizm syscall ABI, not an OS-revision-specific function address.
constexpr u32 dispatcher = 0x80020070, os_begin = 0x80020000, os_end = 0x80b60000;
constexpr u32 arg = 0x200, found = 0x220, info = 0x440, buffer = 0x800;
constexpr u32 chunk = 32768, allocation = buffer + chunk;
constexpr std::array<u32, 13> calls{0x1f44, 0x1f42, 0x1da3, 0x1da4, 0x1da5, 0x1da6, 0x1dac,
                                    0x1dae, 0x1daf, 0x1db4, 0x1db7, 0x1db9, 0x1dba};
std::string folded(std::string name) {
    for (auto& c : name)
        if (c >= 'a' && c <= 'z')
            c = char(c - 'a' + 'A');
    return name;
}
void validate_name(std::string_view name) {
    if (name.empty() || name.size() > 40 || name.front() == '.' || name.back() == '.' ||
        !std::ranges::all_of(name, [](unsigned char c) {
            return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                   c == '_' || c == '-' || c == '.';
        }))
        throw Fault("CG storage currently requires plain ASCII root filenames");
}
u32 be32(std::span<const u8> bytes, std::size_t offset) {
    return (u32(bytes[offset]) << 24) | (u32(bytes[offset + 1]) << 16) |
           (u32(bytes[offset + 2]) << 8) | bytes[offset + 3];
}
void validate_addin(std::span<const u8> bytes) {
    constexpr std::array<u8, 14> magic{0xaa, 0xac, 0xbd, 0xaf, 0x90, 0x88, 0x9a,
                                       0x8d, 0xd3, 0xff, 0xfe, 0xff, 0xfe, 0xff};
    if (bytes.size() < 0x7114 || !std::ranges::equal(magic, bytes.first(magic.size())) ||
        be32(bytes, 0x10) != ~u32(bytes.size()) || be32(bytes, 0x5c) != bytes.size() ||
        be32(bytes, 0x2e) != bytes.size() - 0x7004 ||
        be32(bytes, 0x20) != be32(bytes, bytes.size() - 4))
        throw Fault("Invalid G3A header or length");
    u32 sum = 0;
    for (std::size_t i = 0; i < bytes.size() - 4; ++i)
        if (i < 0x20 || i >= 0x24)
            sum += bytes[i];
    if (sum != be32(bytes, 0x20))
        throw Fault("Invalid G3A checksum");
}
bool valid_code(u32 a, unsigned width) {
    return !(a & 1u) && a >= os_begin && a <= os_end - width;
}
void verify_dispatcher(const Machine& m) {
    const auto first = m.peek(dispatcher, 2);
    if ((first & 0xff00u) != 0xd200u || m.peek(dispatcher + 2, 2) != 0x4008 ||
        m.peek(dispatcher + 4, 2) != 0x002e || m.peek(dispatcher + 6, 2) != 0x402b ||
        m.peek(dispatcher + 8, 2) != 9)
        throw Fault("Unsupported CG syscall dispatcher");
    const auto table = m.peek(((dispatcher + 4) & ~3u) + 4 * (first & 255u), 4);
    const auto check = [&](u32 id) {
        if ((table & 3u) || !valid_code(table, 4) || table > os_end - 4 - id * 4)
            throw Fault("CG syscall table outside firmware");
        const auto target = m.peek(table + id * 4, 4);
        if (!valid_code(target, 2) || m.peek(target, 2) == 0xffff || m.peek(target, 2) == 0)
            throw Fault("CG syscall target outside firmware");
    };
    for (auto id : calls)
        check(id);
    check(0x17);
}
} // namespace

void CgStorage::validate_import(std::span<const StorageFile> files, std::string_view directory) {
    if (!directory.empty() || files.empty() || files.size() > 16)
        throw Fault("CG import requires 1..16 files in the root directory");
    std::set<std::string> names;
    for (const auto& file : files) {
        validate_name(file.name);
        const auto name = folded(file.name);
        if (file.data.empty() || file.data.size() > file_limit || !names.insert(name).second)
            throw Fault("Invalid or duplicate CG import file");
        if (name.ends_with(".G3A"))
            validate_addin(file.data);
    }
}
CgStorage::CgStorage(Machine& m, const std::function<bool()>& cancelled)
    : m_(m), cancelled_(cancelled) {
    // Only borrow a sleeping stock OS context with the MMU off. Do not enter
    // a guest running an add-in, a debugger, or an unfinished transfer.
    const auto pc = m.cpu.pc;
    const auto phys = pc & 0x1fffffffu;
    if (!m.profile.color_lcd || !m.storage_transfer_idle() || !m.lcd_display_enabled() ||
        m.serial_attached() || !m.usb() || m.usb()->attached() || m.sd() || m.nor_status() ||
        m.has_debug_stops() || m.cpu.illegal || !m.unknown_mmio().empty() || !(m.cpu.sr & MD) ||
        (m.cpu.sr & RB) || !(m.cpu.sr & BL) || (m.read(0xff000010, 4) & 1u) || pc < 0x80000000u ||
        pc >= 0xc0000000u || phys < 0x20002u || phys >= 0xb60000u || m.peek(pc - 2, 2) != 0x001bu)
        throw Fault("CG storage requires a sleeping stock OS screen (no suspended add-in)");
    verify_dispatcher(m);
    scratch_ = call(0x1f44, {allocation});
    const auto base = 0x80000000u | m.profile.ram_base;
    if ((scratch_ & 3u) || scratch_ < base || scratch_ > base + m.profile.ram_bytes - allocation)
        throw Fault("CG native heap allocation failed");
}
u32 CgStorage::call(u32 id, std::initializer_list<u32> args) {
    const auto result = m_.call_storage_os(dispatcher, id, args, cancelled_);
    if (!m_.unknown_mmio().empty() || !m_.storage_transfer_idle())
        throw Fault("CG native file service left an unexpected hardware state");
    return result;
}
void CgStorage::checked(u32 id, u32 expected, std::initializer_list<u32> args) {
    if (call(id, args) != expected)
        throw Fault("CG Bfile syscall failed: " + std::to_string(id));
}
void CgStorage::close() {
    if (scratch_) {
        call(0x1f42, {scratch_});
        scratch_ = 0;
    }
}
void CgStorage::path(const std::string& name) {
    const auto full = std::string("\\\\fls0") + (name.empty() ? "" : "\\" + name);
    u32 a = scratch_;
    for (unsigned char c : full) {
        m_.write(a, 2, c);
        a += 2;
    }
    m_.write(a, 2, 0);
}
std::vector<UsbEntry> CgStorage::list() {
    path("*");
    m_.write(scratch_ + arg, 4, 0xffffffffu);
    auto result = call(0x1db7, {scratch_, scratch_ + arg, scratch_ + found, scratch_ + info});
    const auto handle = m_.read(scratch_ + arg, 4);
    std::vector<UsbEntry> entries;
    std::set<std::string> seen;
    while (!result) {
        std::string name;
        bool end = false;
        for (u32 i = 0; i < 128; ++i) {
            const auto ch = m_.read(scratch_ + found + i * 2, 2);
            if (!ch) {
                end = true;
                break;
            }
            if (ch >= 128)
                throw Fault("CG storage filename encoding not yet supported");
            name += char(ch);
        }
        const auto type = m_.read(scratch_ + info + 2, 2);
        // The OS can leave its USB projection in storage across a reset.
        // Expose it as a directory, never as a user-editable filename.
        if (type != 0 || folded(name) != "@MAINMEM")
            validate_name(name);
        if (!end || !seen.insert(folded(name)).second || entries.size() >= 4096)
            throw Fault("Invalid CG directory enumeration");
        const auto size = m_.read(scratch_ + info + 4, 4);
        if (size > m_.profile.flash_bytes - storage_begin)
            throw Fault("Invalid CG file size");
        if (type == 0)
            entries.push_back({name, {}, 0});
        // Setting the FAT archive attribute changes the native Bfile
        // type from 0x01 to 0x41 on both early CG and CG50.
        else if (type == 1 || type == 0x41)
            entries.push_back({{}, name, size});
        else
            throw Fault("Unknown CG native directory entry type");
        result = call(0x1db9, {handle, scratch_ + found, scratch_ + info});
    }
    if (result != 0xffffffffu && result != 0xfffffff0u)
        throw Fault("CG directory enumeration failed");
    if (!(handle & 0x80000000u))
        checked(0x1dba, 0, {handle});
    return entries;
}
u32 CgStorage::free_bytes() {
    path({});
    m_.write(scratch_ + arg, 4, 0);
    checked(0x1da5, 0, {scratch_, scratch_ + arg});
    const auto free = m_.read(scratch_ + arg, 4);
    if (free > m_.profile.flash_bytes - storage_begin)
        throw Fault("Invalid CG free-space count");
    return free;
}
std::vector<u8> CgStorage::get(const std::string& name) {
    validate_name(name);
    path(name);
    const auto h = call(0x1da3, {scratch_, 0, 0});
    if (h & 0x80000000u)
        throw Fault("CG file not found");
    const auto size = call(0x1da6, {h});
    if (size > m_.profile.flash_bytes - storage_begin)
        throw Fault("Invalid CG native file size");
    std::vector<u8> data(size);
    for (u32 off = 0; off < size; off += chunk) {
        const auto count = std::min(chunk, size - off);
        checked(0x1dac, count, {h, scratch_ + buffer, count, off});
        for (u32 i = 0; i < count; ++i)
            data[off + i] = u8(m_.read(scratch_ + buffer + i, 1));
    }
    checked(0x1da4, 0, {h});
    return data;
}
void CgStorage::put(const std::string& name, std::span<const u8> bytes) {
    validate_name(name);
    if (bytes.empty() || bytes.size() > file_limit)
        throw Fault("Invalid CG import size");
    path(name);
    const auto existing = call(0x1da3, {scratch_, 0, 0});
    if (!(existing & 0x80000000u)) {
        checked(0x1da4, 0, {existing});
        throw Fault("Refusing to overwrite CG file");
    }
    m_.write(scratch_ + arg, 4, u32(bytes.size()));
    checked(0x1dae, 0, {scratch_, 1, scratch_ + arg});
    const auto h = call(0x1da3, {scratch_, 2, 0});
    if (h & 0x80000000u)
        throw Fault("CG file open for writing failed");
    for (u32 off = 0; off < bytes.size(); off += chunk) {
        const auto count = std::min(chunk, u32(bytes.size()) - off);
        for (u32 i = 0; i < count; ++i)
            m_.write(scratch_ + buffer + i, 1, bytes[off + i]);
        checked(0x1daf, count, {h, scratch_ + buffer, count});
    }
    checked(0x1da4, 0, {h});
    if (!std::ranges::equal(get(name), bytes))
        throw Fault("CG file readback mismatch");
}
void CgStorage::remove_file(const std::string& name) {
    validate_name(name);
    path(name);
    checked(0x1db4, 0, {scratch_});
}
void CgStorage::refresh_addins() {
    checked(0x17, 0, {});
}
} // namespace emu98
