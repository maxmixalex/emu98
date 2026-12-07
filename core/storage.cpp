#include "emu98/machine.hpp"
#include <algorithm>
#include <bit>
#include <initializer_list>
#include <set>
namespace emu98 {
namespace {
constexpr std::string_view os_digest =
    "21e8993c44dab771fe8eafe57792461f83f70471607e4485806bcb8b63cf91da";
constexpr u32 table = 0x801cdca4, return_pc = 0xdead0000;
std::string upper(std::string s) {
    for (auto& c : s)
        if (c >= 'a' && c <= 'z')
            c = char(c - 'a' + 'A');
    return s;
}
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
                                     NorProfile nor, std::size_t max_g1a_size) {
    if (max_g1a_size < 128 * 1024 || max_g1a_size > 768 * 1024)
        throw Fault("invalid G1A research size limit");
    if (image.size() != gii_sh4a.flash_bytes ||
        sha256(image.subspan(0x10000, 0x240000)) != os_digest)
        throw Fault("native import requires the validated CASIOWIN 2.05 OS fingerprint");
    if (files.empty() || files.size() > 16)
        throw Fault("native import accepts 1..16 files");
    std::set<std::string> seen;
    constexpr std::array<u8, 14> magic = {'U', 'S',  'B', 'P',  'o', 'w',  'e',
                                          'r', 0xf3, 0,   0x10, 0,   0x10, 0};
    for (const auto& f : files) {
        auto n = upper(f.name);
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
        auto n = upper(f.name);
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
