#include "native_storage.hpp"
#include <algorithm>
#include <bit>
#include <initializer_list>
#include <map>
#include <set>
namespace emu98 {
namespace {
constexpr u32 table = 0x801cdca4, return_pc = 0xdead0000;
using detail::uppercase_storage_name;
std::string lower(std::string s) {
    for (auto& c : s)
        if (c >= 'A' && c <= 'Z')
            c = char(c - 'A' + 'a');
    return s;
}
bool valid_name(const std::string& n) {
    auto dot = n.find('.');
    if (dot == std::string::npos || dot == 0 || dot > 8)
        return false;
    for (std::size_t i = 0; i < dot; ++i) {
        char c = n[i];
        if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_'))
            return false;
    }
    auto ext = n.substr(dot);
    return ext == ".G1A" || ext == ".G1L" || ext == ".G1N";
}
bool signed_negative(u32 v) {
    return v & 0x80000000u;
}
u32 be32(std::span<const u8> b, std::size_t i) {
    return u32(b[i]) << 24 | u32(b[i + 1]) << 16 | u32(b[i + 2]) << 8 | b[i + 3];
}
void check_storage_machine(const Machine& copy) {
    const auto nor = copy.nor_status();
    if (copy.cpu.illegal || copy.cpu.exceptions || !nor || nor->busy || nor->rejected)
        throw Fault("Native storage encountered an unexpected CPU or NOR state");
}
} // namespace

namespace detail {
NativeStorageTransaction open_native_storage(std::span<const u8> image, NorProfile nor) {
    const auto identity = identify_rom(image);
    if (!identity.known_firmware())
        throw Fault("Native storage requires validated CASIOWIN 2.02 or 2.05 firmware");
    auto copy = std::make_unique<Machine>(image, false, std::move(nor));
    copy->enable_usb();
    copy->run(25'000'000);
    check_storage_machine(*copy);
    const auto booted = copy->flash_image();
    // Both verified versions may normalize storage metadata at cold boot. On 2.05
    // the observed change after native deletion only clears bits in this sector.
    constexpr std::size_t metadata_begin = 0x270000, metadata_end = 0x280000;
    const bool unchanged = std::equal(image.begin(), image.end(), booted.begin());
    const bool metadata_only =
        std::equal(image.begin(), image.begin() + metadata_begin, booted.begin()) &&
        std::equal(image.begin() + metadata_end, image.end(), booted.begin() + metadata_end) &&
        (identity.os_version == "02.02.0201" ||
         std::equal(image.begin() + metadata_begin, image.begin() + metadata_end,
                    booted.begin() + metadata_begin,
                    [](u8 before, u8 after) { return (before & after) == after; }));
    if (!unchanged && !metadata_only)
        throw Fault("Native storage changed unexpected flash during cold boot");
    std::vector<u8> post_boot(booted.begin(), booted.end());
    copy->usb_connect(true);
    copy->run(20'000'000);
    copy->key("F1");
    copy->run(12'000'000);
    copy->usb_host().enumerate();
    return {std::move(copy), std::move(post_boot)};
}
void close_native_storage(NativeStorageTransaction& transaction, bool read_only) {
    auto& copy = *transaction.copy;
    copy.usb_host().end();
    copy.usb_connect(false);
    copy.run(20'000'000);
    check_storage_machine(copy);
    const auto flash = copy.flash_image();
    const auto end = transaction.post_boot.begin() + (read_only ? flash.size() : 0x250000);
    if (!std::equal(transaction.post_boot.begin(), end, flash.begin()))
        throw Fault(read_only ? "Read-only native storage changed disposable flash"
                              : "Native storage import modified Bootcode or OS");
}
} // namespace detail

namespace {
using Catalog = std::map<std::pair<std::string, std::string>, u32>;
Catalog catalog_map(const std::vector<UsbEntry>& entries) {
    Catalog result;
    for (const auto& entry : entries)
        result.emplace(std::pair{entry.directory, entry.name}, entry.size);
    return result;
}
std::vector<u8> stage_protocol_files(std::span<const u8> image, std::span<const StorageFile> files,
                                     const NorProfile& nor, std::string_view directory) {
    auto transaction = detail::open_native_storage(image, nor);
    auto host = transaction.copy->usb_host();
    auto expected = catalog_map(host.list());
    const std::string dir(directory);
    if (!dir.empty() && !expected.contains({dir, {}}))
        throw Fault("Import destination directory not found");
    const auto free = host.free_bytes();
    std::size_t bytes = 0;
    const auto guest_path = [&](const StorageFile& file) {
        const auto name = uppercase_storage_name(file.name);
        return dir.empty() ? name : dir + "/" + name;
    };
    // Preflight every name and the aggregate capacity before submitting any write.
    for (const auto& file : files) {
        const auto name = uppercase_storage_name(file.name);
        for (const auto& [path, size] : expected) {
            (void)size;
            if (uppercase_storage_name(path.first) == dir &&
                uppercase_storage_name(path.second) == name)
                throw Fault("Refusing to overwrite " + guest_path(file));
        }
        if (bytes > free || file.data.size() > free - bytes)
            throw Fault("Native import exceeds available storage");
        bytes += file.data.size();
        expected.emplace(std::pair{dir, name}, u32(file.data.size()));
    }
    if (!std::equal(transaction.post_boot.begin(), transaction.post_boot.end(),
                    transaction.copy->flash_image().begin()))
        throw Fault("Native storage preflight changed disposable flash");
    for (const auto& file : files)
        host.put(guest_path(file), file.data);
    for (const auto& file : files)
        if (host.get(guest_path(file)) != file.data)
            throw Fault("Native import readback mismatch");
    if (catalog_map(host.list()) != expected)
        throw Fault("Native import changed unexpected catalog entries");
    detail::close_native_storage(transaction, false);
    const auto flash = transaction.copy->flash_image();
    std::vector<u8> staged(flash.begin(), flash.end());

    // Verify persistence in an independent cold boot before exposing the result.
    auto reader = detail::open_native_storage(staged, nor);
    auto verifier = reader.copy->usb_host();
    if (catalog_map(verifier.list()) != expected)
        throw Fault("Native import catalog did not survive cold boot");
    for (const auto& file : files)
        if (verifier.get(guest_path(file)) != file.data)
            throw Fault("Native import cold readback mismatch");
    detail::close_native_storage(reader, true);
    return staged;
}
} // namespace
u32 Machine::call_storage_os(u32 syscall, std::initializer_list<u32> args) {
    // Called only on a disposable known-ROM staging instance, not the live UI.
    if (args.size() > 4 || !cpu.sleeping || (cpu.sr & RB) || mmu_.enabled() || cpu.pc != 0x80010c3c)
        throw Fault("native Bfile requires the expected main idle context");
    const auto fn = read(table + syscall * 4, 4);
    if (fn < 0x80010000 || fn >= 0x80250000 || (fn & 1))
        throw Fault("invalid native Bfile target");
    CpuState saved = cpu;
    const auto bp = breakpoints();
    cpu.r[15] = (saved.r[15] - 0x100) & ~3u;
    unsigned i = 4;
    for (auto v : args)
        cpu.r[i++] = v;
    cpu.pr = return_pc;
    cpu.pc = fn;
    set_sr(saved.sr & ~(BL | RB | IMASK));
    cpu.sleeping = false;
    set_breakpoint(return_pc);
    run(100'000'000);
    if (cpu.pc != return_pc)
        throw Fault("native Bfile syscall timed out: " + std::to_string(syscall));
    const auto result = cpu.r[0];
    const auto after = cpu;
    cpu = saved;
    cpu.cycles = after.cycles;
    cpu.idle = after.idle;
    cpu.interrupts = after.interrupts;
    cpu.exceptions = after.exceptions;
    cpu.illegal = after.illegal;
    cpu.last_exception = after.last_exception;
    clear_breakpoint();
    for (auto address : bp)
        add_breakpoint(address);
    dirty_ = true;
    if (after.illegal != saved.illegal || mmu_.enabled())
        throw Fault("native Bfile call escaped expected context");
    return result;
}
std::vector<u8> Machine::stage_files(std::span<const u8> image, std::span<const StorageFile> files,
                                     NorProfile nor, std::size_t max_g1a_size,
                                     std::string_view directory) {
    if (max_g1a_size < 128 * 1024 || max_g1a_size > 768 * 1024)
        throw Fault("invalid G1A research size limit");
    const auto identity = identify_rom(image);
    if (!identity.known_firmware())
        throw Fault("native import requires validated CASIOWIN 2.02 or 2.05 firmware");
    if (!directory.empty() && !detail::valid_storage_component(directory, 8))
        throw Fault("invalid native import directory");
    if (files.empty() || files.size() > 16)
        throw Fault("native import accepts 1..16 files");
    std::set<std::string> seen;
    constexpr std::array<u8, 14> magic = {'U', 'S',  'B', 'P',  'o', 'w',  'e',
                                          'r', 0xf3, 0,   0x10, 0,   0x10, 0};
    for (const auto& f : files) {
        auto n = uppercase_storage_name(f.name);
        if (!valid_name(n) || !seen.insert(n).second || f.data.empty() ||
            f.data.size() > (n.ends_with(".G1A") ? max_g1a_size : 128 * 1024))
            throw Fault("invalid/duplicate native storage file: " + f.name);
        if (n.ends_with(".G1A")) {
            if (f.data.size() < 0x310 || (be32(f.data, 0x10) ^ 0xffffffffu) != f.data.size())
                throw Fault("invalid G1A size");
            for (unsigned i = 0; i < magic.size(); ++i)
                if (u8(~f.data[i]) != magic[i])
                    throw Fault("invalid G1A signature");
        }
    }
    if (!identity.reference_os || !directory.empty())
        return stage_protocol_files(image, files, nor, directory);
    Machine m(image, false, std::move(nor));
    m.run(25'000'000);
    if (!m.pending_.empty() || !m.cpu.sleeping || m.cpu.pc != 0x80010c3c)
        throw Fault("native staging did not reach a quiescent main menu");
    auto call = [&](u32 n, std::initializer_list<u32> a) {
        try {
            return m.call_storage_os(n, a);
        } catch (const std::exception& e) {
            throw Fault("native Bfile syscall " + std::to_string(n) + ": " + e.what());
        }
    };
    auto checked = [&](u32 n, u32 wanted, std::initializer_list<u32> a) {
        auto ret = call(n, a);
        if (ret != wanted)
            throw Fault("native Bfile syscall " + std::to_string(n) + " returned " +
                        std::to_string(ret) + ", expected " + std::to_string(wanted));
    };
    const u32 p = call(0xacd, {0x2000});
    if (p < 0x88000000 || p > 0x8807e000)
        throw Fault("native storage staging allocation failed");
    const u32 path = p, size = p + 0x100, buf = p + 0x200;
    auto path_set = [&](const std::string& n) {
        std::string s = "\\\\fls0\\" + n;
        u32 a = path;
        for (unsigned char c : s) {
            m.write(a, 2, c);
            a += 2;
        }
        m.write(a, 2, 0);
    };
    for (const auto& f : files) {
        auto n = uppercase_storage_name(f.name);
        auto dot = n.find('.');
        std::set<std::string> cases{n, lower(n), n.substr(0, dot) + lower(n.substr(dot)),
                                    lower(n.substr(0, dot)) + n.substr(dot)};
        for (const auto& test : cases) {
            path_set(test);
            u32 h = call(0x42c, {path, 1, 0});
            if (!signed_negative(h)) {
                checked(0x42d, 0, {h});
                throw Fault("refusing to overwrite " + test);
            }
        }
        path_set(n);
        m.write(size, 4, u32(f.data.size()));
        checked(0x434, 0, {path, 1, size});
        u32 h = call(0x42c, {path, 2, 0});
        if (signed_negative(h))
            throw Fault("native storage open for write failed");
        for (std::size_t off = 0; off < f.data.size(); off += 4096) {
            u32 len = u32(std::min<std::size_t>(4096, f.data.size() - off));
            for (u32 i = 0; i < len; ++i)
                m.write(buf + i, 1, f.data[off + i]);
            checked(0x435, len, {h, buf, len});
        }
        checked(0x42d, 0, {h});
        h = call(0x42c, {path, 1, 0});
        if (signed_negative(h))
            throw Fault("native storage open for read failed");
        checked(0x42f, u32(f.data.size()), {h});
        for (std::size_t off = 0; off < f.data.size(); off += 4096) {
            u32 len = u32(std::min<std::size_t>(4096, f.data.size() - off));
            checked(0x432, len, {h, buf, len, u32(off)});
            for (u32 i = 0; i < len; ++i)
                if (m.read(buf + i, 1) != f.data[off + i])
                    throw Fault("native storage readback mismatch");
        }
        checked(0x42d, 0, {h});
    }
    call(0xacc, {p});
    if (m.nor_status()->busy ||
        !std::equal(image.begin(), image.begin() + 0x250000, m.memory_.flash_.begin()))
        throw Fault("native staging modified boot/OS or left busy NOR");
    return m.memory_.flash_;
}
} // namespace emu98
