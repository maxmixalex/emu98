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
} // namespace
int main() {
    try {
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
