#include "native_storage.hpp"
#include "emu98/bfile.hpp"

#include <map>
#include <set>

namespace emu98 {
namespace {
constexpr u32 flash_base = 0x80000000, os_start = 0x80010000, legacy_os_end = 0x80250000;
// Public OS syscall entry, not the revision-dependent table address.
constexpr u32 dispatcher = 0x80010070, return_pc = 0xdead0000;
constexpr std::array<u32, 8> required_calls{0xacd, 0xacc, 0x42c, 0x42d, 0x434, 0x435, 0x42f, 0x432};
bool code_address(std::span<const u8> image, u32 address, u32 width) {
    return address >= os_start && u64(address - flash_base) + width <= image.size() &&
           !(address & 1);
}
u32 word(std::span<const u8> image, u32 address, unsigned width) {
    if (!code_address(image, address, width))
        throw Fault("Bfile dispatcher address outside OS");
    u32 value = 0;
    for (unsigned i = 0; i < width; ++i)
        value = (value << 8) | image[address - flash_base + i];
    return value;
}
std::string lower(std::string s) {
    for (auto& c : s)
        if (c >= 'A' && c <= 'Z')
            c = char(c - 'A' + 'a');
    return s;
}
bool signed_negative(u32 v) {
    return v & 0x80000000u;
}
using detail::uppercase_storage_name;
using Catalog = std::map<std::pair<std::string, std::string>, u32>;
Catalog catalog(const std::vector<UsbEntry>& entries) {
    Catalog result;
    for (const auto& entry : entries)
        if (!result.emplace(std::pair{entry.directory, entry.name}, entry.size).second)
            throw Fault("Duplicate native catalog entry");
    return result;
}
} // namespace

BfileAbi inspect_bfile_abi(std::span<const u8> image) {
    const auto identity = identify_rom(image);
    // GIII moved the syscall table past the monochrome GII OS boundary.
    // Neither table entries nor instructions may refer into user storage.
    const auto length = identity.profile_id == giii_sh4a_research.id ? giii_firmware_bytes
                                                                     : legacy_os_end - flash_base;
    image = image.first(std::min<std::size_t>(image.size(), length));
    // Decode the actual SH dispatcher: MOV.L @(disp,PC),R2; SHLL2 R0;
    // MOV.L @(R0,R2),R0; JMP @R0; NOP. Refuse any other implementation.
    const auto first = word(image, dispatcher, 2);
    if ((first & 0xff00) != 0xd200 || word(image, dispatcher + 2, 2) != 0x4008 ||
        word(image, dispatcher + 4, 2) != 0x002e || word(image, dispatcher + 6, 2) != 0x402b ||
        word(image, dispatcher + 8, 2) != 0x0009)
        throw Fault("Unsupported native syscall dispatcher instruction sequence");
    const auto literal = ((dispatcher + 4) & ~3u) + 4 * (first & 0xff);
    const auto table = word(image, literal, 4);
    if (table & 3)
        throw Fault("Unaligned native syscall table");
    BfileAbi abi{dispatcher, table, identity.known_firmware(), {}};
    for (const auto id : required_calls) {
        if (!code_address(image, table, 4 + id * 4))
            throw Fault("Native syscall table exceeds OS range");
        const auto target = word(image, table + id * 4, 4);
        if (!code_address(image, target, 2) || word(image, target, 2) == 0xffff ||
            word(image, target, 2) == 0)
            throw Fault("Invalid native Bfile syscall target");
        abi.targets.push_back({id, target});
    }
    return abi;
}

u32 Machine::call_storage_os(u32 entry, u32 syscall, std::initializer_list<u32> args,
                             const std::function<bool()>& cancelled) {
    // Only an idle, disposable staging machine with a recognized native ABI.
    const bool sh3 = profile.architecture == CpuArchitecture::sh3;
    const bool translation = mmu_.enabled();
    // SH3 can retain AT after returning from an Add-in. The native idle
    // dispatcher and argument/stack memory use privileged direct segments.
    // Do not change the guest's translation state to invoke Bfile.
    if (args.size() > 4 || !(storage_transfer_idle() || sh3_storage_idle()) || (cpu.sr & RB) ||
        (!sh3 && translation) || !(cpu.sr & MD))
        throw Fault("native Bfile requires the expected main idle context");
    // Execute the actual OS dispatcher with r0 as the syscall number.
    CpuState saved = cpu;
    const auto bp = breakpoints();
    cpu.r[15] = (saved.r[15] - 0x100) & ~3u;
    unsigned i = 4;
    for (auto v : args)
        cpu.r[i++] = v;
    cpu.pr = return_pc;
    cpu.r[0] = syscall;
    cpu.pc = entry;
    set_sr(saved.sr & ~(BL | RB | IMASK));
    cpu.sleeping = false;
    set_breakpoint(return_pc);
    for (unsigned chunk = 0; chunk < 100 && !at_breakpoint(); ++chunk) {
        if (cancelled && cancelled())
            throw Fault("Storage operation cancelled");
        run(1'000'000);
    }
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
    if (after.illegal != saved.illegal || after.exceptions != saved.exceptions ||
        mmu_.enabled() != translation)
        throw Fault("native Bfile call escaped expected context");
    return result;
}
std::vector<u8> Machine::stage_files_bfile(std::span<const u8> image,
                                           std::span<const StorageFile> files,
                                           const NorProfile& nor, std::size_t max_g1a_size) {
    detail::validate_storage_import(files, {}, max_g1a_size);
    const auto abi = inspect_bfile_abi(image);
    if (!abi.verified_firmware)
        throw Fault("Bfile execution requires a verified firmware ABI; use Protocol 7");
    auto reader = detail::open_native_storage(image, nor);
    auto host = reader.copy->usb_host();
    auto expected = catalog(host.list());
    const auto free = host.free_bytes();
    std::size_t bytes = 0;
    for (const auto& file : files) {
        const auto name = uppercase_storage_name(file.name);
        for (const auto& entry : expected)
            if (entry.first.first.empty() && uppercase_storage_name(entry.first.second) == name)
                throw Fault("Refusing to overwrite " + name);
        if (bytes > free || file.data.size() > free - bytes)
            throw Fault("Native import exceeds available storage");
        bytes += file.data.size();
        expected.emplace(std::pair{std::string{}, name}, u32(file.data.size()));
    }
    detail::close_native_storage(reader, true);
    reader.copy.reset();
    Machine m(image, false, nor);
    detail::boot_storage_idle(m);
    if (!m.pending_.empty() || !m.storage_transfer_idle() || m.cpu.exceptions || m.cpu.illegal)
        throw Fault("native staging did not reach a quiescent main menu");
    auto call = [&](u32 n, std::initializer_list<u32> a) {
        try {
            return m.call_storage_os(abi.dispatcher, n, a);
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
    // Independently verify the catalog and file bytes through native Protocol 7.
    const auto staged = m.flash_image();
    reader = detail::open_native_storage(staged, nor);
    auto verifier = reader.copy->usb_host();
    if (catalog(verifier.list()) != expected)
        throw Fault("Bfile staging changed unexpected catalog entries");
    for (const auto& file : files)
        if (verifier.get(detail::uppercase_storage_name(file.name)) != file.data)
            throw Fault("Bfile staging cold readback mismatch");
    detail::close_native_storage(reader, true);
    return {staged.begin(), staged.end()};
}
} // namespace emu98
