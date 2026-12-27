#include "emu98/disassembly.hpp"
#include "emu98/session.hpp"
#include "emu98/program_source.hpp"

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
void cg_source_breakpoints() {
    // Deliberately place the validated instruction signatures at unrelated
    // addresses, past the monochrome OS scan limit. Only the BSR, delay slot
    // and first MOV.L execute. The rest of the image is erased.
    std::vector<u8> rom(cg50.flash_bytes, 0xff);
    std::copy_n("CASIOWIN", 8, rom.begin() + cg50.signature_offset);
    const auto instructions = [&](u32 pos, std::initializer_list<u16> words) {
        for (auto word : words) {
            rom[pos++] = u8(word >> 8);
            rom[pos++] = u8(word);
        }
    };
    constexpr u32 entry = 0x340000, call = entry + 0x100;
    instructions(entry, {0x6542, 0x6250, 0x602c, 0x887f, 0x8d42, 0x6603, 0xe4f7, 0x644c, 0x3640,
                         0x8909, 0xe4f9, 0x644c, 0x3640, 0x8913});
    instructions(call,
                 {0xbf7e, 0x0009, 0x6203, 0x6e2c, 0x60e3, 0x8802, 0x8902, 0x60e3, 0x8837, 0x8b06});
    const auto setup = [&](std::string_view id = cg50.id) {
        auto m = Machine::open_image(rom, true, std::nullopt, id);
        constexpr u32 desc = 0x8c001000, root = desc + 48, end = root + 32;
        const auto name = [&](u32 at, std::string_view text) {
            std::array<u8, 8> bytes{};
            std::ranges::copy(text, bytes.begin());
            m->debug_write_array(at, bytes);
        };
        name(desc, "@RUNMAT");
        name(desc + 16, "main");
        name(desc + 32, "@APLWORK");
        for (auto offset : {8, 24, 40})
            m->write(desc + offset, 4, end);
        name(root, "A");
        m->write(root + 8, 4, 20);
        m->write(root + 12, 4, 12);
        m->write(root + 16, 4, 0xc7000093);
        m->debug_write_array(root + 20, std::array<u8, 12>{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, '1', 0});
        constexpr u32 context = desc + 0x200, cursor = desc + 0x300, frame = desc + 0x400;
        m->write(context, 4, cursor);
        m->write(context + 4, 4, frame - 4);
        m->write(cursor, 4, root + 30);
        m->write(frame, 4, root + 30);
        name(frame + 8, "A");
        m->cpu.pc = 0x80000000u + call;
        m->cpu.r[3] = context;
        m->cpu.r[4] = cursor;
        m->cpu.r[12] = frame;
        m->cpu.r[14] = 1;
        return m;
    };
    {
        Session cg(setup());
        const auto files = cg.main_memory_files();
        require(files.size() == 1 && files.front().name == "A.g1m", "CG program export");
        const auto source = open_basic_archive(files.front().data);
        require(source.size() == 1 && source.front().name == "A" && source.front().source == "1",
                "CG source available to the editor");
        rejects([&] { cg.import_main_programs(files, {}, ProgramConflict::replace); });
        rejects([&] { cg.delete_main_programs(files); });
        require(!cg.machine().supports_python(), "CG requires a recognized Python dispatch");
    }
    {
        // Even a matching BASIC directory and dispatcher on a CG100-family
        // image must not turn on features absent from the native OS.
        auto modern = setup(fx1au.id);
        require(modern->main_memory_files().empty() && modern->debug_basic_programs().empty(),
                "No BASIC program catalog on fx-1AU GRAPH");
        rejects([&] { modern->debug_basic_enable(); });
    }
    auto m = setup();
    m->debug_basic_break("A", 0);
    m->run(10);
    const auto state = m->debug_basic_inspection();
    require(m->at_breakpoint() && state.location && state.location->program == "A" &&
                state.frames.size() == 1 && state.frames.front().line == 1,
            "CG negative BSR and native source cursor");
    m->cpu.r[3] = 0xffffffff;
    require(m->debug_basic_inspection().frames.empty(), "Reject invalid CG frame context");
    m->cpu.pr += 2;
    require(!m->at_breakpoint(), "CG classifier return must match the validated caller");
    rom[call + 1] ^= 1;
    rejects([&] { setup()->debug_basic_enable(); });
    rom[call + 1] ^= 1;
    std::copy_n(rom.begin() + entry, 0x120, rom.begin() + entry + 0x200);
    rejects([&] { setup()->debug_basic_enable(); });
}
void cg_python_dispatch() {
    std::vector<u8> rom(cg50.flash_bytes, 0xff);
    std::copy_n("CASIOWIN", 8, rom.begin() + cg50.signature_offset);
    const auto open = [&](std::string_view model) {
        return Machine::open_image(rom, true, std::nullopt, model);
    };
    const auto signature = [&](u32 site) {
        const auto emit = [&](u32 pos, std::initializer_list<u16> sequence) {
            for (const auto op : sequence) {
                rom[pos++] = u8(op >> 8);
                rom[pos++] = u8(op);
            }
        };
        emit(site - 186, {0x4f22, 0x9366});
        emit(site - 8, {0xe060, 0xee5a, 0x06fe, 0x16d1, 0x67d4, 0x667c, 0x76f0, 0x36e6, 0x8b01});
        emit(site + 24, {0xff74});
    };
    signature(0xd00000);
    require(!open(cg50.id)->supports_python(), "Never bind VM against CG storage");
    signature(0x710000);
    for (auto id : {cg50.id, fx1au.id}) {
        Session session(open(id));
        auto& m = session.machine();
        require(m.supports_python(), "CG VM recognized at a relocated dispatch");
        m.debug_python_enable();
        const auto before = m.cpu.cycles;
        session.run_selected_program(std::nullopt, BasicStep::into);
        require(m.cpu.cycles == before && m.debug_python_inspection().step == BasicStep::into,
                "CG attach does not inject launch keys");
    }
    require(!open(cg20.id)->supports_python(), "No Python debug binding on CG20");
    rom[0x710000 + 24] = 0;
    require(!open(cg50.id)->supports_python(), "Unrecognized CG frame layout");
    signature(0x710000);
    signature(0x800000);
    require(!open(cg50.id)->supports_python(), "Ambiguous CG dispatch rejected");
}
void native_strings() {
    std::vector<u8> rom(gii_sh4a.flash_bytes, 0xff);
    std::copy_n("CASIOWIN", 8, rom.begin() + gii_sh4a.signature_offset);
    Session session(std::make_unique<Machine>(rom));
    auto& m = session.machine();
    // Synthetic native object directory, not a ROM or executable fixture.
    constexpr u32 desc = 0x88001000, root = desc + 48, end = root + 56;
    const auto name = [&](u32 at, std::string_view text) {
        std::array<u8, 8> field{};
        std::ranges::copy(text, field.begin());
        m.debug_write_array(at, field);
    };
    name(desc, "@RUNMAT");
    name(desc + 16, "main");
    name(desc + 32, "@APLWORK");
    m.write(desc + 8, 4, root);
    m.write(desc + 24, 4, root);
    m.write(desc + 28, 2, 2);
    m.write(desc + 40, 4, end);
    name(root, "STR1");
    m.write(root + 8, 4, 40);
    m.write(root + 12, 4, 8);
    m.write(root + 16, 4, 0x85000002);
    name(root + 20, "STR20");
    m.write(root + 28, 4, 48);
    m.write(root + 32, 4, 8);
    m.write(root + 36, 4, 0x85000002);
    constexpr std::array<u8, 8> text1{'"', 'A', 'B', 'C', '"', 0, 0, 0};
    constexpr std::array<u8, 8> text2{'A', 0x7f, 0, '\\', 'Z', 0, 0, 0};
    m.debug_write_array(root + 40, text1);
    m.debug_write_array(root + 48, text2);
    const auto saved = session.save_snapshot();
    require(m.debug_basic_strings() ==
                std::vector<BasicString>{{1, 5, "\"ABC\"", "2241424322"},
                                         {20, 5, "A\\x7F\\x00\\\\Z", "417F005C5A"}},
            "Native string records preserve literal quotes and paired bytes");
    require(session.save_snapshot() == saved, "String inspection is read only");
    rejects([&] { m.debug_basic_string_edit(1, "2241424322", "LONGER"); });
    rejects([&] { m.debug_basic_string_edit(1, "0000000000", "ABCDE"); });
    rejects([&] { m.debug_basic_string_edit(20, "417F005C5A", "ABCDE"); });
    require(session.save_snapshot() == saved, "Rejected edits leave native RAM intact");
    m.debug_basic_string_edit(1, "2241424322", "\"XYZ\"");
    require(m.debug_basic_strings().front() == BasicString{1, 5, "\"XYZ\"", "2258595A22"} &&
                m.peek(root + 44, 4) == 0x22000000 && m.peek(root + 48, 4) == 0x417f005c,
            "Fixed-length edit preserves padding and next native record");
    m.debug_basic_string_edit(1, "2258595A22", "\"ABC\"");
    require(session.save_snapshot() == saved, "Reversed edit restores guest bytes");
    m.write(root + 28, 4, 44);
    require(m.debug_basic_strings().empty(), "Malformed directory refuses all string inspection");
    m.write(root + 28, 4, 48);
    m.write(root + 55, 1, 1);
    require(m.debug_basic_strings().size() == 1, "Nonzero string padding is not interpreted");
    m.write(root + 55, 1, 0);
    name(root + 20, "STR1");
    require(m.debug_basic_strings().empty(), "Ambiguous string identities are refused");

    // Replace the string directory with one ordinary PROGRAM record.
    m.write(desc + 8, 4, root + 36);
    m.write(desc + 24, 4, root + 36);
    m.write(desc + 28, 2, 0);
    m.write(desc + 40, 4, root + 36);
    name(root, "AREA");
    m.write(root + 8, 4, 20);
    m.write(root + 12, 4, 16);
    m.write(root + 16, 4, 0xc7000093);
    constexpr std::array<u8, 16> program{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, '1', 0x0e, 'A', 0, 0, 0};
    m.debug_write_array(root + 20, program);
    const auto before = session.save_snapshot();
    const auto files = m.main_memory_files();
    require(files.size() == 1 && files.front().name == "AREA.g1m", "GII program export");
    const auto& bytes = files.front().data;
    require(bytes.size() == 92 && bytes[0] == 0xaa && bytes[14] == 0x62 && bytes[19] == 0xa3 &&
                bytes[20] == 0xeb && bytes[31] == 0xfe && bytes[32] == 'P' && bytes[51] == 1 &&
                bytes[52] == 's' && bytes[60] == 'A' && bytes[68] == 1 && bytes[72] == 16 &&
                std::ranges::equal(std::span(bytes).subspan(76), program),
            "G1M inverted header, group, file header and payload");
    require(session.save_snapshot() == before, "Main memory export is read only");
    m.write(root + 20, 1, 'P');
    require(m.main_memory_files().empty(), "Protected PROGRAM record excluded");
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
void conditional_breakpoints() {
    for (const auto& profile : {gii_sh4a, fx_sh3_gii_boot}) {
        std::vector<u8> rom(profile.flash_bytes, 0xff);
        std::copy_n("CASIOWIN", 8, rom.begin() + profile.signature_offset);
        constexpr std::array<u8, 8> code{0xe0, 2, 0x70, 3, 0xaf, 0xfe, 0, 9};
        std::ranges::copy(code, rom.begin());
        if (profile.architecture == CpuArchitecture::sh3) {
            constexpr std::array<u8, 12> literals{0xff, 0xff, 0xff, 0x82, 0xff, 0xff,
                                                  0xff, 0xec, 0xff, 0xff, 0xfe, 0xc0};
            std::ranges::copy(literals, rom.begin() + 0x100);
        }
        rom[0x600] = 0;
        rom[0x601] = 9;
        Session session(std::make_unique<Machine>(rom, true, std::nullopt, profile.id));
        auto& m = session.machine();
        constexpr u32 start = 0xa0000000, loop = start + 4, ram = 0x88001000;
        const auto initial = session.save_snapshot();
        m.add_conditional_breakpoint(start, "R0 != 0");
        m.add_conditional_breakpoint(loop, "R0 & 0xff == 5");
        require(session.save_snapshot() == initial, "Conditions are not guest state");
        require(m.has_debug_stops(), "Conditions disable debug-incompatible shortcuts");
        session.run(10);
        require(m.cpu.cycles == 2 && m.cpu.pc == loop && m.at_breakpoint(),
                "False condition passes and true masked register condition stops");
        session.step_cycle();
        require(m.cpu.cycles == 3 && m.at_breakpoint() && m.conditional_breakpoints().size() == 2,
                "Single step bypasses but preserves conditions");
        require(describe_breakpoint_condition(m.conditional_breakpoints().back()) ==
                    "R0 & 0xff == 0x5",
                "Canonical expression");
        for (const char* invalid :
             {"R16 == 0", "R0 = 1", "M16@0x88001001 == 0", "M32@0xa44b0000 == 0",
              "M8@0x88001000 == 256", "R0 & 0 == 0", "R0 & 3 == 4", "R0 == 0x0x1",
              "R0 == 4294967296", "R0 == 5 trailing"})
            rejects([&] { m.add_conditional_breakpoint(loop, invalid); });
        rejects([&] { m.add_conditional_breakpoint(loop + 1, "R0 == 5"); });
        require(m.at_breakpoint(), "Rejected replacement leaves old condition active");
        m.debug_write_array(ram, std::array<u8, 4>{0x12, 0x34, 0x56, 0x78});
        m.add_conditional_breakpoint(loop, "M8@0x88001000 == 0x12");
        require(m.at_breakpoint(), "Byte condition");
        m.add_conditional_breakpoint(loop, "M16@0x88001000 == 0x1234");
        require(m.at_breakpoint(), "Halfword condition");
        m.add_conditional_breakpoint(loop, "M32@0x88001000 != 0x12345678");
        require(!m.at_breakpoint(), "False word condition");
        m.add_breakpoint(loop);
        require(m.at_breakpoint(), "Unconditional breakpoint overrides false condition");
        m.clear_breakpoint();
        require(!m.at_breakpoint(), "Legacy clear preserves separate conditional set");
        m.debug_write_array(ram, std::array<u8, 1>{0x99});
        require(m.at_breakpoint(), "Live RAM condition observes changed value");
        require(session.fork().machine().conditional_breakpoints().empty(),
                "Isolated fork does not inherit conditions");
        session.load_snapshot(initial);
        require(session.machine().conditional_breakpoints().size() == 2,
                "Restore retains current condition configuration");
        session.restart();
        auto& restarted = session.machine();
        require(restarted.conditional_breakpoints().size() == 2, "Restart retains conditions");
        restarted.remove_conditional_breakpoint(loop);
        require(restarted.conditional_breakpoints().size() == 1, "Remove selected condition");
        restarted.clear_conditional_breakpoints();
        require(!restarted.has_debug_stops(), "Clear conditional set");
        if (profile.architecture == CpuArchitecture::sh4a) {
            restarted.cpu.vbr = start;
            restarted.set_sr(MD);
            restarted.add_conditional_breakpoint(start + 0x600, "PC == 0xa0000600");
            restarted.raise_irq(0x1000, 8);
            session.run(1);
            require(restarted.cpu.pc == start + 0x600 && restarted.cpu.cycles == 0,
                    "Break before first ISR instruction after interrupt entry");
            session.step_cycle();
            require(restarted.cpu.pc == start + 0x602 && restarted.cpu.cycles == 1,
                    "Step across ISR entry breakpoint");
        }
    }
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
    const auto valid_real = bytes;
    machine.debug_write_array(base, bytes);
    vars = inspect_basic_scalars(machine);
    require(vars[0].initialized && vars[0].value == "-1.23", "Signed exact decimal scalar");
    const auto metadata = debug_read_array(machine, base + 9, 15);
    edit_basic_scalar(machine, 'A', "+001.23456789012345e-6");
    require(inspect_basic_scalars(machine)[0].value == "0.00000123456789012345" &&
                debug_read_array(machine, base + 9, 15) == metadata,
            "Exact decimal edit preserves native metadata");
    edit_basic_scalar(machine, 'A', "-0.000");
    require(inspect_basic_scalars(machine)[0].value == "0", "Canonical zero edit");
    edit_basic_scalar(machine, 'A', "-9.99999999999999e99");
    require(inspect_basic_scalars(machine)[0].value == "-9.99999999999999e99",
            "Extreme representable scalar edit");
    const auto scalar_before = debug_read_array(machine, base, 24 * 26);
    for (const char* invalid :
         {"", "nan", "1.2.3", "1e100", "1e-100", "1e+", "1e--3", "1.234567890123456"})
        rejects([&] { edit_basic_scalar(machine, 'A', invalid); });
    rejects([&] { edit_basic_scalar(machine, 'B', "1"); });
    require(debug_read_array(machine, base, 24 * 26) == scalar_before,
            "Invalid and uninitialized edits leave all records unchanged");
    bytes[0] = 0xfa;
    machine.debug_write_array(base + 24, bytes);
    bytes[0] = 0x60;
    bytes[9] = 1;
    machine.debug_write_array(base + 48, bytes);
    vars = inspect_basic_scalars(machine);
    require(vars[1].initialized && !vars[1].value && vars[2].initialized && !vars[2].value,
            "Do not decode malformed BCD or unsupported non-real record");
    std::array<u8, 24> complex{0x90, 0x02};
    complex[12] = 0x60;
    complex[13] = 0x03;
    machine.debug_write_array(base + 24, complex);
    vars = inspect_basic_scalars(machine);
    require(!vars[1].value && vars[1].complex == BasicComplex{"2", "-3"},
            "Complex flag and signed imaginary payload");
    rejects([&] { edit_basic_scalar(machine, 'B', "2"); });
    rejects([&] { edit_basic_complex(machine, 'A', "2", "3"); });
    rejects([&] { edit_basic_complex(machine, 'B', "2", "1e100"); });
    require(debug_read_array(machine, base + 24, 24) ==
                std::vector<u8>(complex.begin(), complex.end()),
            "Rejected complex edit leaves both components unchanged");
    edit_basic_complex(machine, 'B', "0", "-1.23456789012345e-99");
    require(inspect_basic_scalars(machine)[1].complex == BasicComplex{"0", "-1.23456789012345e-99"},
            "Exact complex components including flagged zero real part");
    complex[21] = 1;
    machine.debug_write_array(base + 24, complex);
    require(!inspect_basic_scalars(machine)[1].complex, "Invalid imaginary padding");
    constexpr u32 other = base + 0x1000;
    put_words(0x40000, {other - 0xd0, other - 0xbc, other + 0x2c8, other - 0x64, other});
    Machine ambiguous(rom);
    require(inspect_basic_scalars(ambiguous).empty(), "Ambiguous scalar table is not guessed");

    rom.assign(cg50.flash_bytes, 0xff);
    std::copy_n("CASIOWIN", 8, rom.begin() + cg50.signature_offset);
    constexpr u32 cg_base = 0xfd801800;
    put_words(0x310000, {cg_base - 0xf0, cg_base - 0xdc, cg_base - 0xc8, cg_base});
    const auto open = [&] { return Machine::open_image(rom, true, std::nullopt, cg50.id); };
    require(inspect_basic_scalars(*open()).empty(), "CG requires an independent descriptor");
    put_words(0x720000, {cg_base - 0xc8, cg_base, 0x01000000, 0, 0});
    auto cg = open();
    cg->debug_write_array(cg_base, valid_real);
    const auto cg_vars = inspect_basic_scalars(*cg);
    require(cg_vars.size() == 26 && cg_vars.front().value == "-1.23" &&
                cg_vars.back().address == cg_base + 25 * 24,
            "CG ILRAM scalar table");
    edit_basic_scalar(*cg, 'A', "5");
    require(inspect_basic_scalars(*cg).front().value == "5" &&
                debug_read_array(*cg, cg_base + 9, 15) == metadata,
            "CG real scalar preserves metadata");
    constexpr auto duplicate = cg_base + 0x400;
    put_words(0x320000, {duplicate - 0xf0, duplicate - 0xdc, duplicate - 0xc8, duplicate});
    require(inspect_basic_scalars(*open()).empty(), "CG ambiguous table rejected");

    // The CG100 family has a different descriptor even with the same SH4A
    // and ILRAM window. An older CG layout alone must not authorize edits.
    cg.reset();
    put_words(0x340000, {cg_base - 0xc8, cg_base, cg_base + 0x4b0});
    const auto modern = [&] { return Machine::open_image(rom, true, std::nullopt, fx1au.id); };
    require(inspect_basic_scalars(*modern()).empty(), "fx-1AU rejects CG50 descriptor");
    put_words(0x760000, {cg_base - 0xc8, cg_base, 0, 0, 0xffffffffu});
    auto au = modern();
    au->debug_write_array(cg_base, valid_real);
    edit_basic_scalar(*au, 'A', "42");
    require(inspect_basic_scalars(*au).front().value == "42" &&
                debug_read_array(*au, cg_base + 9, 15) == metadata,
            "fx-1AU ILRAM real scalar preserves metadata");
    rejects([&] { edit_basic_complex(*au, 'A', "3", "4"); });
}
void frozen_values_and_ports() {
    for (const auto& profile : {gii_sh4a, fx_sh3_gii_boot}) {
        std::vector<u8> rom(profile.flash_bytes, 0xff);
        std::copy_n("CASIOWIN", 8, rom.begin() + profile.signature_offset);
        // mov.l r0,@r1; mov.l @r1,r2; add #1,r0; bra self; nop.
        constexpr std::array<u8, 10> code{0x21, 0x02, 0x62, 0x12, 0x70,
                                          0x01, 0xaf, 0xfe, 0x00, 0x09};
        std::ranges::copy(code, rom.begin());
        const bool sh3 = profile.architecture == CpuArchitecture::sh3;
        if (sh3) {
            constexpr std::array<u8, 12> literals{0xff, 0xff, 0xff, 0x82, 0xff, 0xff,
                                                  0xff, 0xec, 0xff, 0xff, 0xfe, 0xc0};
            std::ranges::copy(literals, rom.begin() + 0x100);
        }
        Session session(std::make_unique<Machine>(rom, true, std::nullopt, profile.id));
        auto& m = session.machine();
        constexpr u32 ram = 0x88001000, alias = 0xa8001000;
        m.cpu.r[1] = ram;
        const auto original = session.save_snapshot();
        m.debug_set_freeze("R0", 0x12345678);
        m.debug_set_freeze("M16@0x88001000", 0xaabb);
        require(m.cpu.r[0] == 0x12345678 && m.peek(ram, 2) == 0xaabb, "Freeze applies immediately");
        m.debug_set_freeze("M16@0xa8001000", 0xccdd);
        require(m.debug_freezes().size() == 2 && m.peek(ram, 2) == 0xccdd,
                "RAM alias replaces same physical freeze");
        rejects([&] { m.debug_set_freeze("M32@0x88001000", 0); });
        rejects([&] { m.debug_set_freeze("M8@0xa8001001", 1); });
        rejects([&] { m.debug_set_freeze("M16@0x88001001", 0); });
        rejects([&] { m.debug_set_freeze("M8@0x88001002", 256); });
        rejects([&] { m.debug_set_freeze("M8@0xa0000000", 0); });
        rejects([&] { m.debug_set_freeze("M8@0xa44b0000", 0); });
        rejects([&] { m.debug_set_freeze("PC", 0); });
        rejects([&] { m.debug_set_freeze("R16", 0); });
        rejects([&] { m.enable_serial(); });
        require(m.debug_freezes().size() == 2, "Invalid freezes leave config unchanged");
        m.write(alias, 4, 0x11223344);
        require(m.peek(ram, 4) == 0xccdd3344, "Alias writes preserve only frozen bytes");
        m.debug_write_array(ram, std::array<u8, 4>{0, 0, 0xab, 0xcd});
        require(m.peek(ram, 4) == 0xccddabcd, "Manual edits respect freezes");
        m.add_watchpoint({ram, 4, WatchAccess::write});
        session.run(10);
        require(m.cpu.cycles == 1 && m.peek(ram, 4) == 0xccdd5678 && m.watchpoint_hit(),
                "Native store respects freeze and still triggers write watchpoint");
        m.clear_watchpoints();
        session.run(2);
        require(m.cpu.r[0] == 0x12345678 && m.cpu.r[2] == 0xccdd5678,
                "Native load and register arithmetic respect freezes");
        const auto frozen_state = session.save_snapshot();
        auto fork = session.fork();
        require(fork.machine().debug_freezes().empty() && fork.machine().peek(ram, 2) == 0xccdd,
                "Fork retains guest values but not freeze configuration");
        m.debug_remove_freeze(1);
        m.write(ram, 4, 0x12345678);
        require(m.peek(ram, 4) == 0x12345678, "Unfreezing restores normal writes");
        m.debug_clear_freezes();
        m.debug_set_freeze("R0", 7);
        session.load_snapshot(frozen_state);
        require(session.machine().debug_freezes().empty() &&
                    session.machine().cpu.r[0] == 0x12345678,
                "Snapshot load clears freezes without changing restored data");
        session.load_snapshot(original);
        auto& restored = session.machine();
        const auto before_ports = session.save_snapshot();
        const auto ports = restored.debug_editable_ports();
        require(ports.size() == (sh3 ? 39u : 19u) && session.save_snapshot() == before_ports,
                "Port catalog is profile-specific and side-effect-free");
        const auto control = sh3 ? 0xa4000108u : 0xa405011au;
        const auto data = sh3 ? 0xa4000128u : 0xa405013au;
        restored.debug_write_port(control, 2, 0x5555);
        restored.debug_write_port(data, 1, 0x3e);
        require(restored.read(data, 1) == 0x3e, "GPIO port writes follow modeled output state");
        restored.debug_write_port(control, 2, 0xffff);
        const auto latch = restored.debug_editable_ports();
        const auto found = std::ranges::find(latch, data, &EditablePort::address);
        require(found != latch.end() && found->value == 0x3e,
                "Port editor reports output latch independently of input pins");
        const auto rtc = sh3 ? 0xfffffedeu : 0xa413fedeu;
        restored.debug_write_port(rtc, 1, 0x29);
        require(restored.inspect_hardware().rtc_control2 == 0x29 &&
                    restored.inspect_hardware().rtc_deadline > 0,
                "RTC port edit schedules native timer event");
        const auto after_ports = session.save_snapshot();
        rejects([&] { restored.debug_write_port(data, 2, 0); });
        rejects([&] { restored.debug_write_port(data, 1, 256); });
        rejects([&] { restored.debug_write_port(ram, 4, 0); });
        rejects([&] { restored.debug_write_port(0xa4480020, 2, 0); });
        require(session.save_snapshot() == after_ports, "Rejected port writes are nonmutating");
        restored.enable_serial();
        rejects([&] { restored.debug_set_freeze("R0", 0); });
        rejects([&] { restored.debug_write_port(data, 1, 0); });
        restored.serial_disconnect();
        restored.debug_set_freeze("R0", 1);
        session.restart();
        require(session.machine().debug_freezes().empty(), "Cold reset clears freezes");
    }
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
        const auto tick = [&](u64 cycle) {
            return cycle / prior.clock_cycles * prior.clock_ticks +
                   cycle % prior.clock_cycles * prior.clock_ticks / prior.clock_cycles;
        };
        const auto start_tick = tick(m.cpu.cycles);
        m.run((prior.clock_cycles * 5 + prior.clock_ticks - 1) / prior.clock_ticks);
        const auto after = m.inspect_hardware().timers[1];
        require(after.enabled &&
                    after.counter == prior.counter - (tick(m.cpu.cycles) - start_tick) &&
                    prior.counter - after.counter >= 5,
                "Edited timer actually counts down");
    }
}
void call_stack_capture() {
    std::vector<u8> rom(gii_sh4a.flash_bytes, 0xff);
    std::copy_n("CASIOWIN", 8, rom.begin() + gii_sh4a.signature_offset);
    const auto put = [&](unsigned offset, u16 op) {
        rom[offset] = u8(op >> 8);
        rom[offset + 1] = u8(op);
    };
    // BSR -> save PR -> BSR -> RTS -> restore PR -> RTS.
    put(0, 0xb006);
    put(2, 9);
    put(4, 0xaffe);
    put(6, 9);
    put(0x10, 0x4f22);
    put(0x12, 0xb005);
    put(0x14, 9);
    put(0x16, 0x4f26);
    put(0x18, 0x000b);
    put(0x1a, 9);
    put(0x20, 0x000b);
    put(0x22, 9);
    put(0x30, 0xc300);
    put(0x32, 9);
    put(0x100, 0x002b);
    put(0x102, 9);
    put(0x40, 0x410b);
    put(0x42, 0xe100);
    put(0x50, 0x0103);
    put(0x52, 9);
    put(0x600, 9);
    put(0x602, 0x002b);
    put(0x604, 9);
    Session session(std::make_unique<Machine>(rom));
    auto& m = session.machine();
    m.set_sr(MD | IMASK);
    m.cpu.r[15] = 0x88002000;
    m.configure_call_stack(true);
    m.run(1);
    auto state = m.inspect_call_stack();
    require(state.enabled && state.frames.size() == 1 && state.frames.back().target == 0xa0000010 &&
                state.frames.back().return_pc == 0xa0000004 && state.frames.back().sp == 0x88002000,
            "BSR captures actual completed call and original SP");
    m.run(2);
    state = m.inspect_call_stack();
    require(state.frames.size() == 2 && state.frames.back().site == 0xa0000012 &&
                state.frames.back().target == 0xa0000020 && state.frames.back().sp == 0x88001ffc,
            "Nested call and stack push");
    const auto before = session.save_snapshot();
    require(session.fork().machine().inspect_call_stack().frames.empty() &&
                session.save_snapshot() == before,
            "Call history excluded from guest snapshot, inspection is read-only");
    m.run(1);
    require(m.inspect_call_stack().frames.size() == 1, "Nested RTS removes only inner frame");
    m.run(2);
    require(m.cpu.pc == 0xa0000004 && m.inspect_call_stack().frames.empty() &&
                !m.inspect_call_stack().discontinuities,
            "Original PR restored and outer call returned");
    m.cpu.pc = 0xa0000030;
    m.cpu.vbr = 0xa0000000;
    m.run(1);
    state = m.inspect_call_stack();
    require(state.frames.size() == 1 && state.frames.back().kind == CallFrameKind::exception &&
                state.frames.back().target == 0xa0000100 &&
                state.frames.back().return_pc == 0xa0000032,
            "Exception entry is not a fabricated subroutine call");
    m.run(1);
    require(m.cpu.pc == 0xa0000032 && m.inspect_call_stack().frames.empty(), "RTE pops exception");
    m.cpu.pc = 0xa0000040;
    m.cpu.r[1] = 0xa0000020;
    m.run(1);
    require(m.cpu.r[1] == 0 && m.inspect_call_stack().frames.back().target == 0xa0000020,
            "JSR records actual target despite slot register change");
    m.run(1);
    require(m.inspect_call_stack().frames.empty(), "JSR return");
    m.cpu.pc = 0xa0000004;
    m.set_sr(MD);
    m.raise_irq(0x1000, 8); // Unmapped test IRQ, delivered by the normal scheduler.
    m.run(1);
    state = m.inspect_call_stack();
    require(state.frames.size() == 1 && state.frames.back().kind == CallFrameKind::interrupt &&
                state.frames.back().target == 0xa0000600 &&
                state.frames.back().return_pc == 0xa0000004,
            "Asynchronous interrupt captures interrupted PC");
    m.run(1);
    require(m.cpu.pc == 0xa0000004 && m.inspect_call_stack().frames.empty(), "RTE pops IRQ");
    m.set_sr(MD | IMASK);
    m.cpu.pc = 0xa0000050;
    m.cpu.r[1] = 0xa0000020u - 0xa0000054u;
    m.run(1);
    require(m.inspect_call_stack().frames.back().target == 0xa0000020,
            "BSRF records register-relative target");
    session.load_snapshot(before);
    require(session.machine().inspect_call_stack().enabled &&
                session.machine().inspect_call_stack().frames.empty(),
            "Restore retains capture preference, discards old history");
    auto& restored = session.machine();
    restored.run(1);
    require(restored.inspect_call_stack().frames.empty() &&
                restored.inspect_call_stack().discontinuities == 1,
            "Return older than observation explicitly marked incomplete");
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
        call_stack_capture();
        timer_editing();
        frozen_values_and_ports();
        conditional_breakpoints();
        native_scalar_layout();
        std::vector<u8> rom(gii_sh4a.flash_bytes, u8{0xff});
        std::copy_n("CASIOWIN", 8, rom.begin() + gii_sh4a.signature_offset);
        const std::array<u8, 8> code{0xe0, 2, 0x70, 3, 0xaf, 0xfe, 0, 9};
        std::copy(code.begin(), code.end(), rom.begin());
        require(machine_profiles().size() == 5 && find_profile(gii_sh4a.id).soc == "SH7305" &&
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
                    identity.region == RomRegion::unknown && identity.boot_date.empty() &&
                    identity.boot_checksum == RomChecksumStatus::unknown &&
                    identity.os_checksum == RomChecksumStatus::unknown,
                "Unrecognized ROM has no invented retail identity");
        {
            std::vector<u8> candidate(giii_sh4a_research.flash_bytes, 0xff);
            const std::string_view marker = "CASIOWIN";
            std::ranges::copy(marker, candidate.begin() + 0x20000);
            const auto info = identify_rom(candidate);
            require(info.profile_id == giii_sh4a_research.id &&
                        info.observed_signature_offset == 0x20000 &&
                        info.sha256 == sha256(candidate) && info.boot_sha256.empty() &&
                        info.os_sha256.empty() && !info.known_firmware() &&
                        !info.giii_firmware_valid(),
                    "8 MiB candidate is read-only and has no invented OS metadata");
            const auto rejected = [](auto operation) {
                try {
                    operation();
                } catch (const Fault&) {
                    return true;
                }
                return false;
            };
            require(
                rejected([&] { (void)Machine::open_image(candidate); }) && rejected([&] {
                    (void)Machine::open_image(candidate, false, {}, gii_sh4a.id);
                }) &&
                    rejected([&] { (void)Machine(candidate, false, {}, giii_sh4a_research.id); }),
                "Marker alone cannot execute, even with a forced model");
            candidate[0x20000] = 0;
            require(rejected([&] { (void)identify_rom(candidate); }),
                    "Size alone does not identify a GIII candidate");
            // A truncated third-generation ROM must not become an executable GII
            // just because its file size happens to be 4 MiB.
            auto truncated = rom;
            std::copy_n("835A", 4, truncated.begin() + 0x300);
            truncated[0x304] = 0;
            truncated[0x337] = 2;
            std::copy_n("CASIOABS", 8, truncated.begin() + 0x338);
            require(identify_rom(truncated).profile_id == giii_sh4a_research.id &&
                        !matches_profile(truncated, gii_sh4a) &&
                        rejected([&] { (void)Machine(truncated); }) && rejected([&] {
                            (void)Machine::open_image(truncated, false, {}, gii_sh4a.id);
                        }),
                    "Truncated GIII cannot be admitted through a forced GII model");
        }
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
        require(metadata.boot_checksum == RomChecksumStatus::unknown &&
                    metadata.os_checksum == RomChecksumStatus::unknown,
                "Erased checksums remain unknown");
        const auto write_sum = [&](std::size_t offset, u32 sum) {
            for (unsigned i = 0; i < 4; ++i)
                model_rom[offset + i] = u8(sum >> ((3 - i) * 8));
        };
        u32 boot_sum = 0, os_sum = 0;
        for (std::size_t i = 0; i < 0xffc0; ++i)
            if (i < 0x300 || i >= 0x340)
                boot_sum += model_rom[i];
        for (std::size_t i = 0x10000; i < 0x24fff8; ++i)
            os_sum += model_rom[i];
        write_sum(0xfffc, boot_sum);
        write_sum(0x24fff8, os_sum);
        metadata = identify_rom(model_rom);
        require(metadata.boot_checksum == RomChecksumStatus::valid &&
                    metadata.os_checksum == RomChecksumStatus::valid,
                "Independent boot and OS checksums pass");
        model_rom[0x303] ^= 1;
        std::copy_n("AbJXz123", 8, model_rom.begin() + 0xffd0);
        require(identify_rom(model_rom).serial_number == "AbJXz123",
                "Read the case-sensitive device ID without trailing bytes");
        model_rom[0xffd0] = 0xff;
        require(identify_rom(model_rom).serial_number.empty(), "Ignore malformed IDs");
        model_rom[0x300000] ^= 1;
        metadata = identify_rom(model_rom);
        require(metadata.boot_checksum == RomChecksumStatus::valid &&
                    metadata.os_checksum == RomChecksumStatus::valid,
                "Board, identity, and storage bytes excluded from native checksums");
        model_rom[0x3a98] ^= 1;
        metadata = identify_rom(model_rom);
        require(metadata.boot_checksum == RomChecksumStatus::mismatch &&
                    metadata.os_checksum == RomChecksumStatus::valid,
                "Boot damage detected independently of the OS");
        model_rom[0x20000] ^= 1;
        metadata = identify_rom(model_rom);
        require(metadata.os_checksum == RomChecksumStatus::mismatch,
                "OS damage detected without rejecting candidate");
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
        require(disassemble_sh(0, 0x0183) == "pref @r1" &&
                    disassemble_sh(0, 0x0f93) == "ocbi @r15" &&
                    disassemble_sh(0, 0x07a3) == "ocbp @r7" &&
                    disassemble_sh(0, 0x08b3) == "ocbwb @r8" &&
                    disassemble_sh(0, 0x0ac3) == "movca.l r0,@r10" &&
                    disassemble_sh(0, 0x0be3) == "icbi @r11",
                "Cache maintenance disassembly");
        rejects([&] { (void)inspect_disassembly(m, 0xffffffff, 1); });
        rejects([&] { (void)inspect_disassembly(m, 0xa44b0000, 1); });
        rejects([&] { (void)inspect_disassembly(m, 0xa0000000, 257); });
        rejects([&] { m.debug_python_enable("demo.py"); });
        rejects([&] { m.debug_python_enable("demo.g1m"); });
        rejects([&] { m.debug_python_step(BasicStep::into); });
        rejects([&] { m.debug_python_break(1); });
        rejects([&] { m.debug_python_assign(false, "x", 1); });
        require(!m.debug_python_inspection().enabled, "No Python binding on unsupported ROM");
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
        cg_source_breakpoints();
        cg_python_dispatch();
        native_strings();
        data_watchpoints();
        std::cout << "Profile registry, disassembly, instruction and data breakpoints passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
