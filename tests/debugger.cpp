#include "emu98/disassembly.hpp"
#include "emu98/session.hpp"

#include <algorithm>
#include <iostream>

using namespace emu98;
namespace {
void require(bool value, const char* message) {
    if (!value)
        throw Fault(message);
}
template <class F> void rejects(F&& fn) {
    try {
        fn();
    } catch (const Fault&) {
        return;
    }
    throw Fault("Expected refusal");
}
void data_watchpoints() {
    std::vector<u8> rom(gii_sh4a.flash_bytes, 0xff);
    std::copy_n("CASIOWIN", 8, rom.begin() + gii_sh4a.signature_offset);
    // mov.l r0,@r1; mov.l @r1,r2; bra to self; mov.b r0,@r1 (delay slot).
    constexpr std::array<u8, 8> code{0x21, 0x02, 0x62, 0x12, 0xaf, 0xfe, 0x21, 0x00};
    std::ranges::copy(code, rom.begin());
    Session session(std::make_unique<Machine>(rom));
    auto& m = session.machine();
    constexpr u32 ram = 0x88001000;
    m.cpu.r[0] = 0x12345678;
    m.cpu.r[1] = ram;
    rejects([&] { m.add_watchpoint({0xffffffffu, 2, WatchAccess::access}); });
    rejects([&] { m.add_watchpoint({ram, 0, WatchAccess::access}); });
    m.add_watchpoint({ram + 1, 1, WatchAccess::write});
    m.add_watchpoint({ram + 1, 1, WatchAccess::write});
    require(m.watchpoints().size() == 1, "Watchpoint deduplication");
    m.add_watchpoint({0xa0000000, 8, WatchAccess::read});
    m.write(ram, 4, 0);
    (void)m.read(ram, 4);
    (void)m.peek(ram, 4);
    require(!m.watchpoint_hit(), "Host inspection and writes do not trigger data watchpoints");
    session.run(100);
    require(m.cpu.cycles == 1 && m.cpu.pc == 0xa0000002 && m.peek(ram, 4) == 0x12345678 &&
                m.watchpoint_hit() ==
                    WatchpointHit{0xa0000000, ram, 4, 0x12345678, WatchAccess::write},
            "Overlapping write watchpoint stops after completed instruction");
    session.run(100);
    require(m.cpu.cycles == 1, "Watchpoint hit is latched until resume");
    m.clear_watchpoints();
    m.add_watchpoint({ram, 4, WatchAccess::read});
    m.add_watchpoint({0xa0000000, 8, WatchAccess::read});
    session.run(100);
    require(m.cpu.cycles == 2 && m.cpu.r[2] == 0x12345678 &&
                m.watchpoint_hit() ==
                    WatchpointHit{0xa0000002, ram, 4, 0x12345678, WatchAccess::read},
            "Read watchpoint and no instruction-fetch hit");
    m.clear_watchpoints();
    m.add_watchpoint({ram, 1, WatchAccess::write});
    session.step_cycle();
    require(m.cpu.cycles == 3 && m.cpu.pc == 0xa0000004 &&
                m.watchpoint_hit() == WatchpointHit{0xa0000006, ram, 1, 0x78, WatchAccess::write},
            "Delay-slot watchpoint reports slot PC and completed branch");
    const auto saved = session.save_snapshot();
    require(session.fork().machine().watchpoints().empty(), "Watchpoints not in guest snapshot");
    session.load_snapshot(saved);
    require(session.machine().watchpoints().size() == 1 && !session.machine().watchpoint_hit(),
            "Restore keeps current debugger configuration, not old hit");
    session.restart();
    require(session.machine().watchpoints().size() == 1, "Cold restart retains watchpoint");
    session.machine().clear_watchpoints();
}
void native_scalar_layout() {
    std::vector<u8> rom(gii_sh4a.flash_bytes, 0xff);
    std::copy_n("CASIOWIN", 8, rom.begin() + gii_sh4a.signature_offset);
    constexpr u32 base = 0x88001200;
    const auto put_words = [&](std::size_t start, std::initializer_list<u32> words) {
        for (auto word : words)
            for (int shift : {24, 16, 8, 0})
                rom[start++] = u8(word >> shift);
    };
    put_words(0x20000, {base - 0xd0, base - 0xbc, base + 0x2c8, base - 0x64, base});
    put_words(0x30000, {base - 0x64, base, 0x01000000, 0, 0});
    Machine machine(rom);
    auto vars = inspect_basic_scalars(machine);
    require(vars.size() == 26 && vars[0].address == base && !vars[0].initialized,
            "Relocated native scalar layout, no hardcoded table address");
    std::array<u8, 24> bytes{0x60, 0x01, 0x23};
    bytes[15] = 8;
    bytes[16] = 0x80;
    bytes[17] = 0x01;
    bytes[23] = 0x6b;
    machine.debug_write_array(base, bytes);
    vars = inspect_basic_scalars(machine);
    require(vars[0].initialized && vars[0].value == "-1.23", "Signed exact decimal scalar");
    bytes[0] = 0xfa;
    machine.debug_write_array(base + 24, bytes);
    bytes[0] = 0x60;
    bytes[9] = 1;
    machine.debug_write_array(base + 48, bytes);
    vars = inspect_basic_scalars(machine);
    require(vars[1].initialized && !vars[1].value && vars[2].initialized && !vars[2].value,
            "Do not decode malformed BCD or unsupported non-real record");
    constexpr u32 other = base + 0x1000;
    put_words(0x40000, {other - 0xd0, other - 0xbc, other + 0x2c8, other - 0x64, other});
    Machine ambiguous(rom);
    require(inspect_basic_scalars(ambiguous).empty(), "Ambiguous scalar table is not guessed");
}
void timer_editing() {
    for (const auto& profile : {gii_sh4a, fx_sh3_gii_boot}) {
        const bool sh3 = profile.architecture == CpuArchitecture::sh3;
        std::vector<u8> rom(profile.flash_bytes, 0xff);
        std::copy_n("CASIOWIN", 8, rom.begin() + profile.signature_offset);
        rom[0] = 0xaf;
        rom[1] = 0xfe;
        rom[2] = 0;
        rom[3] = 9;
        if (sh3) {
            constexpr std::array<u8, 12> literals{0xff, 0xff, 0xff, 0x82, 0xff, 0xff,
                                                  0xff, 0xec, 0xff, 0xff, 0xfe, 0xc0};
            std::ranges::copy(literals, rom.begin() + 0x100);
        }
        Session session(std::make_unique<Machine>(rom, true, std::nullopt, profile.id));
        auto& m = session.machine();
        m.debug_edit_timer(false, 1, 0x2000, 0x1234, 1, true);
        m.debug_edit_timer(false, 0, 0x3000, 0x2345, 2, false);
        const auto start = sh3 ? 0xfffffe92u : 0xa4490004u;
        const auto base = sh3 ? 0xfffffe94u : 0xa4490008u;
        require(m.read(start, 1) == 2 && m.read(base, 4) == 0x3000 &&
                    m.read(base + 4, 4) == 0x2345 && m.read(base + 8, 2) == 2,
                "Timer edit uses native register semantics and preserves other timer");
        m.debug_edit_timer(true, 0, 1234, 432, 1, true);
        const auto ext = sh3 ? 0xa44c0030u : 0xa44d0030u;
        require(m.read(ext, 1) == 1 && m.read(ext + 4, 4) == 1234 && m.read(ext + 8, 4) == 432 &&
                    m.read(ext + 12, 1) == 1,
                "Extended timer edits visible through native bus");
        const auto before = session.save_snapshot();
        rejects([&] { m.debug_edit_timer(false, 3, 0, 0, 0, false); });
        rejects([&] { m.debug_edit_timer(true, 0, 0, 0, 0x100, false); });
        if (sh3) {
            rejects([&] { m.debug_edit_timer(true, 1, 0, 0, 0, false); });
            rejects([&] { m.debug_edit_timer(false, 0, 0, 0, 4, false); });
        }
        require(session.save_snapshot() == before, "Invalid timer edit is atomic");
        const auto prior = m.inspect_hardware().timers[1];
        m.run(prior.divisor * 5);
        const auto after = m.inspect_hardware().timers[1];
        require(after.enabled && after.counter == prior.counter - 5,
                "Edited timer actually counts down");
    }
}
void debugger_tools() {
    const auto symbols =
        parse_debug_symbols("88000000 T entry\n        U missing\ncount 88000100 2\n");
    require(symbols.size() == 2 && symbols[0].name == "entry" && symbols[0].address == 0x88000000 &&
                symbols[1].width == 2,
            "Import nm and explicitly typed symbol records");
    rejects([] { (void)parse_debug_symbols("bad FFFFFFFF 4"); });
    rejects([] { (void)parse_debug_symbols("x 00 1\nx 04 4"); });
    rejects([] { (void)parse_debug_symbols("x 00 3"); });
    std::vector<u8> rom(gii_sh4a.flash_bytes, 0xff);
    std::copy_n("CASIOWIN", 8, rom.begin() + gii_sh4a.signature_offset);
    // mov.l r0,@r1; mov.l @r1,r2; bra to self; mov.b r0,@r1 (delay slot).
    constexpr std::array<u8, 8> code{0x21, 0x02, 0x62, 0x12, 0xaf, 0xfe, 0x21, 0x00};
    std::ranges::copy(code, rom.begin());
    Session session(std::make_unique<Machine>(rom));
    auto& m = session.machine();
    constexpr u32 ram = 0x88001000;
    constexpr std::array<u8, 6> data{0x12, 0x34, 0x12, 0x34, 0x12, 0x34};
    m.debug_write_array(ram, data);
    require(debug_read_array(m, ram, data.size()) == std::vector<u8>(data.begin(), data.end()),
            "Debug RAM edit big-endian bytes");
    const auto before = session.save_snapshot();
    rejects([&] { m.debug_write_array(0xa0000000, data); });
    rejects([&] { m.debug_write_array(0xa44b0000, data); });
    rejects([&] { m.debug_write_array(0x8807ffff, data); });
    require(session.save_snapshot() == before, "RAM edit refusal is atomic");
    require(debug_search_array(m, ram, 6, std::span(data).first(2)) ==
                std::vector<u32>{ram, ram + 2, ram + 4},
            "Find overlapping raw memory matches");
    rejects([&] { (void)debug_read_array(m, 0xffffffff, 2); });
    m.cpu.r[15] = ram;
    const auto stack = debug_stack(m, 1);
    require(stack.size() == 1 && stack[0].address == ram && stack[0].value == 0x12341234,
            "Stack reads real SP, big-endian word");
    m.cpu.r[15] = 0xa44b0000;
    require(debug_stack(m).empty(), "Stack inspection never reads MMIO");
    const auto before_inspection = session.save_snapshot();
    const auto hw = m.inspect_hardware();
    require(hw.timers.size() == 9 && hw.timers[0].name == "TMU0" && hw.timers[6].name == "ETMU3" &&
                session.save_snapshot() == before_inspection,
            "Hardware inspection observational");
    m.cpu.r[0] = 0x12345678;
    m.cpu.r[1] = ram;
    const auto before_test = session.save_snapshot();
    const auto result =
        run_debug_test(session, "run 2\nassert-reg R2 12345678\nassert-mem 88001000 12345678\n");
    require(result.passed && result.assertions == 2 && session.save_snapshot() == before_test,
            "Autotester runs real guest instructions on isolated state");
    require(!run_debug_test(session, "assert-reg R0 0").passed,
            "Autotester reports assertion failure");
    require(!run_debug_test(session, "run 200000001").passed, "Autotester bounds guest work");
    require(run_debug_test(session, "run 1", [] { return true; }).cancelled,
            "Autotester cancellation");
    m.configure_trace(true, true);
    // CPU writes and reads a real timer register; host reads are excluded.
    m.cpu.r[1] = 0xa449000c;
    m.cpu.r[0] = 0x1234;
    m.run(3);
    const auto trace = m.inspect_trace();
    require(trace.instructions.size() == 4 && trace.instructions.back().pc == 0xa0000006,
            "Trace includes actual delay-slot fetch");
    require(trace.ports.size() == 3 && trace.ports[0].address == 0xa449000c &&
                trace.ports[0].write && trace.ports[1].pc == 0xa0000002 && !trace.ports[1].write &&
                trace.ports.back().pc == 0xa0000006 && trace.ports.back().width == 1,
            "Port trace includes actual MMIO accesses and instruction PCs");
    (void)m.read(0xa449000c, 4);
    require(m.inspect_trace().ports.size() == trace.ports.size(), "Host MMIO reads not traced");
    m.cpu.r[1] = ram;
    m.run(5000);
    require(m.inspect_trace().instructions.size() == 4096 &&
                m.inspect_trace().instructions_dropped > 0,
            "Trace storage bounded");
    const auto saved = session.save_snapshot();
    require(session.fork().machine().inspect_trace().instructions.empty(),
            "Trace excluded from guest snapshots");
    session.load_snapshot(saved);
    require(session.machine().inspect_trace().instructions.empty() &&
                session.machine().inspect_trace().instructions_enabled,
            "Restore retains trace options but discards old execution history");
}
} // namespace
int main() {
    try {
        debugger_tools();
        timer_editing();
        native_scalar_layout();
        std::vector<u8> rom(gii_sh4a.flash_bytes, u8{0xff});
        std::copy_n("CASIOWIN", 8, rom.begin() + gii_sh4a.signature_offset);
        const std::array<u8, 8> code{0xe0, 2, 0x70, 3, 0xaf, 0xfe, 0, 9};
        std::copy(code.begin(), code.end(), rom.begin());
        require(machine_profiles().size() == 4 && find_profile(gii_sh4a.id).soc == "SH7305" &&
                    find_profile(fx_sh3_slim_boot.id).port_e_inputs == 0x80 &&
                    find_profile(fx_sh3_gii_boot.id).soc == "SH7355",
                "Canonical profile registry");
        const auto identity = identify_rom(rom);
        require(identity.profile_id == gii_sh4a.id && !identity.exact_reference &&
                    !identity.reference_bootcode && !identity.reference_os &&
                    identity.os_version.empty() && identity.sha256 == sha256(rom) &&
                    identity.boot_sha256 == sha256(std::span<const u8>(rom).first(0x10000)) &&
                    identity.os_sha256 ==
                        sha256(std::span<const u8>(rom).subspan(0x10000, 0x240000)),
                "Synthetic image is candidate, not verified reference");
        require(identity.boot_hardware_id.empty() && identity.os_hardware_id.empty() &&
                    identity.region == RomRegion::unknown && identity.boot_date.empty(),
                "Unrecognized ROM has no invented retail identity");
        auto model_rom = rom;
        const auto put = [&](std::size_t offset, std::string_view bytes) {
            std::ranges::copy(bytes, model_rom.begin() + std::ptrdiff_t(offset));
        };
        put(0x8200, std::string_view("Gy363000\0\0\0\0RENESAS SH735501", 28));
        put(0x18000, std::string_view("Gy362007\0\0\0\0RENESAS SH735501", 28));
        put(0xffb0, "2011.0525.1010");
        put(0x338, "CASIOABS");
        model_rom[0x305] = 0x55;
        put(0x300000, std::string_view("Gy363006\0\0\0\0RENESAS SH735501", 28));
        auto metadata = identify_rom(model_rom);
        require(metadata.boot_hardware_id == "Gy363000" && metadata.os_hardware_id == "Gy362007" &&
                    metadata.boot_date == "2011.0525.1010" && metadata.profile_id == gii_sh4a.id &&
                    metadata.region == RomRegion::france && !metadata.known_firmware(),
                "Structured model records, immutable region, and no admission changes");
        put(0x18100, std::string_view("Gy363007\0\0\0\0RENESAS SH735501", 28));
        metadata = identify_rom(model_rom);
        require(metadata.os_hardware_id.empty(), "Conflicting firmware identities remain unknown");
        require(!matches_reference_bootcode(rom) && !matches_reference_os(rom),
                "Candidate does not enable known-firmware paths");
        rejects([&] { (void)identify_rom(std::span<const u8>(rom).first(4)); });
        rejects([&] { Machine wrong(rom, false, std::nullopt, "sh3"); });
        Session session(std::make_unique<Machine>(rom, false, std::nullopt, identity.profile_id));
        require(session.baseline_identity().sha256 == identity.sha256,
                "Session exposes the original baseline identity");
        auto& m = session.machine();
        m.add_breakpoint(0xa0000004);
        m.add_breakpoint(0xa0000000);
        m.add_breakpoint(0xa0000004);
        require(m.breakpoints() == std::vector<u32>({0xa0000000, 0xa0000004}), "Breakpoint set");
        rejects([&] { m.add_breakpoint(1); });
        const auto before = session.save_snapshot();
        const auto rows = inspect_disassembly(m, 0xa0000000, 4);
        require(rows[0].text == "mov #2,r0" && rows[0].pc && rows[0].breakpoint &&
                    rows[1].text == "add #3,r0" && rows[2].text == "bra 0xa0000004" &&
                    rows[2].breakpoint && rows[3].text == "nop",
                "Disassembly and markers");
        require(disassemble_sh(0, 0xefff) == "mov #-1,r15" &&
                    disassemble_sh(0x100, 0x8bfe) == "bf 0x00000100" &&
                    disassemble_sh(0, 0xffff) == ".word 0xffff" &&
                    disassemble_sh(0, 0x440e) == "ldc r4,sr",
                "Signed branch/immediate and unknown encoding");
        rejects([&] { (void)inspect_disassembly(m, 0xffffffff, 1); });
        rejects([&] { (void)inspect_disassembly(m, 0xa44b0000, 1); });
        rejects([&] { (void)inspect_disassembly(m, 0xa0000000, 257); });
        require(session.save_snapshot() == before, "Inspector is side-effect free");
        session.run(10);
        require(m.cpu.cycles == 0, "First breakpoint stop");
        session.step_cycle();
        session.run(10);
        require(m.cpu.cycles == 2 && m.cpu.r[0] == 5 && m.at_breakpoint(),
                "Second breakpoint stop");
        m.remove_breakpoint(0xa0000004);
        session.run(10);
        require(m.cpu.cycles == 12 && m.breakpoints() == std::vector<u32>{0xa0000000},
                "Remove breakpoint and resume");
        // Exhaustive encoding robustness, not an ISA correctness assertion.
        for (unsigned word = 0; word <= 0xffff; ++word)
            require(!disassemble_sh(0xfffffffc, u16(word)).empty(), "Empty decoder output");
        require(session.fork().machine().profile.id == identity.profile_id,
                "Profile survives fork");
        data_watchpoints();
        std::cout << "Profile registry, disassembly, instruction and data breakpoints passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
