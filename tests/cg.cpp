#include "emu98/machine.hpp"
#include "emu98/keymap.hpp"
#include <set>
#include "emu98/session.hpp"
#include <algorithm>
#include <iostream>

using namespace emu98;
namespace {
void require(bool ok, const char* what) {
    if (!ok)
        throw Fault(what);
}
constexpr u32 port = 0xb4000000;
void select(Machine& m, u16 reg) {
    m.write(R61524::rs_gpio, 1, 0);
    m.write(port, 2, reg);
    m.write(R61524::rs_gpio, 1, 0x10);
}
void reg(Machine& m, u16 index, u16 data) {
    select(m, index);
    m.write(port, 2, data);
}
void window(Machine& m, u16 hl, u16 hh, u16 vl, u16 vh) {
    reg(m, 0x210, hl);
    reg(m, 0x211, hh);
    reg(m, 0x212, vl);
    reg(m, 0x213, vh);
    reg(m, 0x200, 0);
    reg(m, 0x201, 0);
    select(m, 0x202);
}
void test_dma(Machine& m) {
    reg(m, 3, 0xa0);
    window(m, 6, 389, 0, 215);
    const u32 ram = m.profile.ram_base;
    constexpr u32 n = 384 * 216;
    for (u32 i = 0; i < n; ++i)
        m.write(ram + i * 2, 2, (i % 384 == 0) ? 0xf800 : 0x07e0);
    const auto previous = m.lcd_writes;
    m.write(0xfe008020, 4, ram);
    m.write(0xfe008024, 4, R61524::physical_port);
    m.write(0xfe008028, 4, n * 2 / 32);
    m.write(0xfe00802c, 4, 0x00101401);
    m.write(0xfe008060, 2, 1);
    require(m.lcd_writes == previous + n, "DMA transfers complete RGB565 viewport");
    require((m.read(0xfe00802c, 4) & 2) != 0, "DMA TE");
    require(m.read(0xfe008028, 4) == 0, "DMA count");
    const auto pixels = m.color_display()->pixels();
    for (unsigned y = 0; y < 216; ++y) {
        require(pixels[y * R61524::width + 6] == 0xf800, "DMA row origin");
        for (unsigned x = 7; x < 390; ++x)
            require(pixels[y * R61524::width + x] == 0x07e0, "DMA pixel sequence");
    }
}
void test_snapshot(const std::vector<u8>& baseline) {
    Session session(Machine::open_image(baseline, true, std::nullopt, cg50.id));
    auto& m = session.machine();
    reg(m, 7, 0x100);
    reg(m, 3, 0xa0);
    window(m, 387, 389, 0, 1);
    m.write(port, 2, 0xf800);
    m.write(0xa0000aaa, 2, 0xaa);
    m.write(0xa0000554, 2, 0x55);
    m.write(0xa0000aaa, 2, 0xa0);
    m.write(0xa1fffffe, 2, 0x1234);
    const auto state = session.save_snapshot();
    m.write(port, 2, 0x07e0);
    const auto expected =
        std::vector<u16>(m.color_display()->pixels().begin(), m.color_display()->pixels().end());
    const auto generation = m.lcd_generation;
    session.load_snapshot(state);
    auto& restored = session.machine();
    require(restored.profile.id == cg50.id && restored.lcd_display_enabled(), "CG state model");
    require(restored.peek(0xa1fffffe, 2) == 0x1234 && restored.flash_change_count() != 0,
            "CG flash delta and revision");
    restored.write(port, 2, 0x07e0);
    require(std::ranges::equal(expected, restored.color_display()->pixels()) &&
                restored.lcd_generation == generation,
            "CG GRAM data and cursor resume exactly");
    require(state.at(8) == 18, "CG schema must be distinct from GIII");
    auto legacy = state;
    legacy[8] = 15;
    session.load_snapshot(legacy);
    require(session.machine().profile.id == cg50.id &&
                session.machine().peek(0xa1fffffe, 2) == 0x1234,
            "Pre-merge CG version 15 snapshot");
    const Battery pack{Battery::nimh, 680000, 2100, 130};
    session.machine().set_battery(pack);
    const auto powered = session.save_snapshot();
    session.machine().set_battery({});
    session.load_snapshot(powered);
    require(session.machine().battery() == pack &&
                session.machine().adc_input(cg50.battery_channel) ==
                    pack.adc_code(cg50.battery_adc),
            "CG snapshot wraps hardware and battery extensions");
    // The OS first tests DQ6 about 9,000 model cycles after the command.
    // An already completed erase at that point fails initial formatting.
    auto& erasing = session.machine();
    const auto unlock = [&] {
        erasing.write(0xa0000aaa, 2, 0xaa);
        erasing.write(0xa0000554, 2, 0x55);
    };
    unlock();
    erasing.write(0xa0000aaa, 2, 0x80);
    unlock();
    erasing.write(0xa1fe0000, 2, 0x30);
    session.run(9100);
    const auto busy = erasing.read(0xa1fe0000, 2);
    require(((erasing.read(0xa1fe0000, 2) ^ busy) & 0x40) != 0,
            "CG sector erase is still busy at first firmware check");
    const auto in_progress = session.save_snapshot();
    session.load_snapshot(in_progress);
    require(session.machine().peek(0xa1fffffe, 2) == 0x1234,
            "Saving a CG snapshot cannot commit an erase");
    session.run(cg50.model_ips / 1000);
    require(session.machine().read(0xa1fffffe, 2) == 0xffff,
            "CG erase deadline survives snapshot restore");
    bool rejected = false;
    Session other(Machine::open_image(baseline, true, std::nullopt, cg20.id));
    try {
        other.load_snapshot(state);
    } catch (const Fault&) {
        rejected = true;
    }
    require(rejected && other.machine().profile.id == cg20.id, "CG cross-board state refused");
}
// Tiny SH program that drives GPIO and LCD using the same load/store opcodes
// as firmware. Literals live after a terminal BRA/NOP loop.
void test_cpu_lcd(std::vector<u8> flash) {
    std::vector<u16> code{0xd100, 0xd200}; // MOV.L literal -> r1, r2
    std::vector<std::pair<std::size_t, u16>> literals;
    const auto load = [&](u16 value) {
        literals.emplace_back(code.size(), value);
        code.push_back(0x9000); // MOV.W literal -> r0
    };
    const auto choose = [&](u16 index) {
        code.insert(code.end(), {0xe000, 0x2100}); // RS=0 (MOV.B r0,@r1)
        load(index);
        code.insert(code.end(), {0x2201, 0xe010, 0x2100}); // index; RS=1
    };
    const auto data = [&](u16 value) {
        load(value);
        code.push_back(0x2201); // MOV.W r0,@r2
    };
    choose(7);
    data(0x100);
    choose(3);
    data(0xa0);
    choose(0x202);
    data(0xf800);
    data(0x07e0);
    code.insert(code.end(), {0xaffe, 0x0009});
    if (code.size() & 1u)
        code.push_back(0x0009);
    const auto gpio_literal = code.size() * 2;
    code.insert(code.end(), {0xa405, 0x013c, 0xb400, 0x0000});
    code[0] |= u16((gpio_literal - 4) / 4);
    code[1] |= u16((gpio_literal + 4 - 4) / 4);
    for (const auto& [at, value] : literals) {
        const auto disp = (code.size() * 2 - (at * 2 + 4)) / 2;
        require(disp <= 255, "Synthetic MOV.W literal range");
        code[at] |= u16(disp);
        code.push_back(value);
    }
    for (std::size_t i = 0; i < code.size(); ++i) {
        flash[i * 2] = u8(code[i] >> 8);
        flash[i * 2 + 1] = u8(code[i]);
    }
    auto m = Machine::open_image(flash, true, std::nullopt, cg50.id);
    m->run(256);
    const auto pixels = m->color_display()->pixels();
    require(m->lcd_display_enabled() && m->lcd_writes == 2, "Guest CPU drove LCD");
    require(pixels[0] == 0xf800 && pixels[1] == 0x07e0, "Guest RGB565 stores");
    require(m->cpu.illegal == 0 && m->cpu.exceptions == 0, "Guest LCD CPU execution");
}
} // namespace
int main() {
    try {
        std::vector<u8> flash(cg50.flash_bytes, 0xff);
        const std::string_view signature = "CASIOWIN";
        std::copy(signature.begin(), signature.end(), flash.begin() + cg50.signature_offset);
        // Two real SH instructions: BRA to itself, delay-slot NOP.
        flash[0] = 0xaf;
        flash[1] = 0xfe;
        flash[2] = 0x00;
        flash[3] = 0x09;
        std::set<std::string_view> names, ids;
        require(cg_research_profiles().size() == 10, "CG model inventory");
        for (const auto& p : cg_research_profiles()) {
            require(ids.insert(p.id).second && !p.product_name.empty() &&
                        names.insert(p.product_name).second,
                    "Unique CG product identities");
            auto m = Machine::open_image(flash, true, std::nullopt, p.id);
            require(m->profile.id == p.id && m->color_display(), "Explicit CG board");
            if (is_cg100_family(p.id)) {
                std::set<u8> codes;
                const auto bindings = key_bindings(p.id);
                for (auto binding : bindings)
                    require(codes.insert(binding.code).second, "Duplicate CG100 physical key");
                require(codes.size() == 50, "CG100 matrix size");
                for (auto [name, code] :
                     {KeyBinding{"HOME", 0x92}, KeyBinding{"ON", 0x91}, KeyBinding{"AC", 7},
                      KeyBinding{"ALPHA", 0x72}, KeyBinding{"FORMAT", 0x14}, KeyBinding{"OK", 0x84},
                      KeyBinding{"DOWN", 0x74}}) {
                    auto key = std::ranges::find(bindings, name, &KeyBinding::name);
                    require(key != bindings.end() && key->code == code,
                            "CG100 physical key identity");
                }
                require(std::ranges::find(bindings, "F1", &KeyBinding::name) == bindings.end(),
                        "CG100 has no F1");
            }
            m->run(16);
            require(m->cpu.pc == 0xa0000000 || m->cpu.pc == 0xa0000002, "Native reset loop");
            m->write(p.ram_base | 0x80000000u, 4, 0x12345678);
            require(m->read(p.ram_base | 0xa0000000u, 4) == 0x12345678, "RAM aliases");
            m->write(p.ram_base + p.ram_bytes - 2, 2, 0x1234);
            require(m->read(p.ram_base + p.ram_bytes - 2, 2) == 0x1234, "RAM last word");
            if (p.ram_decode_bytes) {
                require(m->read(p.ram_base + p.ram_bytes, 4) == 0x12345678, "Early CG DRAM mirror");
                require(m->peek(p.ram_base + p.ram_bytes, 4) == 0x12345678,
                        "Debug peek uses the same DRAM decode");
                require(m->read(0xa2000000, 2) == 0xaffe && m->peek(0x82000000, 2) == 0xaffe,
                        "Early CG NOR mirror on data and debugger paths");
                m->cpu.pc = 0xa2000000;
                m->run(16);
                require((m->cpu.pc == 0xa2000000 || m->cpu.pc == 0xa2000002) &&
                            m->cpu.illegal == 0 && m->cpu.exceptions == 0,
                        "Real instructions execute from mirrored NOR");
                m->write(p.ram_base + 2 * p.ram_bytes, 4, 0xaabbccdd);
                require(m->read(p.ram_base, 4) == 0xaabbccdd, "Mirror write reaches chip");
            }
            const u32 sd_mode = p.ram_base == cg50.ram_base ? 0xfec15040 : 0xfec14040;
            m->write(sd_mode, 2, 0);
            require(m->unknown_mmio().empty() && m->shadow_mmio().at(sd_mode)[1] == 1,
                    "Address-encoded SDRAM mode command is tracked");
            bool read_rejected = false;
            try {
                (void)m->read(sd_mode, 2);
            } catch (const Fault&) {
                read_rejected = true;
            }
            require(read_rejected, "SDMR is not a readable storage register");
            m->write(0xa44c0000, 2, 0xc003);
            m->write(0xa44c0020, 1, 1);
            require(m->read(0xa44c0000, 2) == 0xc003 && m->read(0xa44c0020, 1) == 1,
                    "Clock-output register latches");
            require(m->exam_led_level() == 0, "Unmeasured CG output is not an exam LED");
            m->write(0xa44c0006, 1, 0x20);
            require(m->read(0xa44c0006, 1) == 0x20, "DDCS control latch");
            require(m->usb() && !m->usb()->attached(), "USB controller starts disconnected");
            m->write(UsbController::base, 2, 0);
            require(m->read(UsbController::base, 2) == 0, "Disconnected USB SYSCFG reset");
            m->key("RIGHT", "down");
            const bool modern = is_cg100_family(p.id);
            if (modern) {
                require(m->read(0xa44b0008, 2) == 0x0004, "CG100 RIGHT matrix coordinate");
                m->key("", "release-all");
                m->key("TOOLS", "down");
            }
            require(m->read(0xa44b0006, 2) == 0x0200, "CG row 7 column 6");
            m->write(0xa405014c, 2, 0xaaaa);
            m->write(0xa40501c6, 1, 0xff);
            m->write(0xa4050118, 2, 4);
            m->write(0xa4050138, 1, 0);
            require(m->read(0xa405016c, 1) == 0xfd, "CG startup GPIO keyboard poll");
            m->key("", "release-all");
            require(m->read(0xa405016c, 1) == 0xff, "CG GPIO key release");
            m->key(modern ? "PAGEUP" : "F6", "down");
            require(m->read(0xa44b0008, 2) == 0x0200, "CG top right matrix coordinate");
            m->key(modern ? "AC" : "AC/ON", "down");
            require(m->read(0xa44b0000, 2) == 1, "CG AC matrix coordinate");
            m->key("", "release-all");
            require(!m->lcd_display_enabled(), "Initial LCD off");
            reg(*m, 7, 1);
            require(!m->lcd_display_enabled(), "Display enable uses R007 bit 8");
            reg(*m, 7, 0x100);
            require(m->lcd_display_enabled(), "Display on");
            reg(*m, 3, 0xa0);
            window(*m, 387, 389, 0, 1);
            for (u16 i = 1; i <= 6; ++i)
                m->write(port, 2, i);
            const auto pixels = m->color_display()->pixels();
            for (unsigned i = 0; i < 6; ++i)
                require(pixels[(i / 3) * R61524::width + 6 + i % 3] == i + 1,
                        "Relative horizontal-first addressing");
            select(*m, 0x200);
            require(m->read(port, 2) == 0, "Horizontal cursor wraps");
            select(*m, 0x201);
            require(m->read(port, 2) == 0, "Vertical cursor wraps");
            reg(*m, 7, 0);
            require(!m->lcd_display_enabled() && pixels[6] == 1, "Display off retains GRAM");
            reg(*m, 7, 0x100);
            reg(*m, 3, 0x38);
            window(*m, 387, 389, 0, 1);
            reg(*m, 0x200, 387);
            reg(*m, 0x201, 0);
            select(*m, 0x202);
            m->write(0x14000000, 2, 0xabcd);
            m->write(0x94000000, 2, 0x4321);
            require(pixels[8] == 0xabcd && pixels[R61524::width + 8] == 0x4321,
                    "Absolute vertical-first addressing and aliases");
            if (p.ram_base == cg50.ram_base)
                test_dma(*m);
        }
        require(cg_product_hint({}).empty() && cg_product_hint(flash).empty(), "No product hint");
        for (const auto& [code, id] : {std::pair{"755F", cg20au.id}, std::pair{"810F", cg50au.id},
                                       std::pair{"875", graphmathplus.id},
                                       std::pair{"876", cg100.id}, std::pair{"877", fx1au.id}}) {
            const auto size = std::string_view(code).size() + 1;
            std::copy_n(code, size, flash.begin() + 0x300);
            require(cg_product_hint(flash).empty(), "Conflicting product descriptors");
            std::copy_n(code, size, flash.begin() + 0xb5fe80);
            require(cg_product_hint(flash) == id, "Paired product hint");
        }
        for (const auto offset : {0x300, 0xb5fe80})
            std::copy_n("755A", 5, flash.begin() + offset);
        require(cg_product_hint(flash).empty() &&
                    identify_cg_rom(flash, cg20).observed_board_code == "755A",
                "Shared CG10/20 image identifies a board code without implying a product");
        {
            Session au(Machine::open_image(flash, true, std::nullopt, fx1au.id));
            Session fr(Machine::open_image(flash, true, std::nullopt, graphmathplus.id));
            const auto saved = au.save_snapshot();
            bool refused = false;
            try {
                fr.load_snapshot(saved);
            } catch (const Fault&) {
                refused = true;
            }
            require(refused && fr.machine().profile.id == graphmathplus.id,
                    "Do not mix regional states even on identical ROMs");
        }
        test_cpu_lcd(flash);
        test_snapshot(flash);
        bool rejected = false;
        try {
            (void)Machine::open_image(flash);
        } catch (const Fault&) {
            rejected = true;
        }
        require(rejected, "Do not auto-identify ambiguous CG boards");
        rejected = false;
        try {
            (void)Machine::open_image(flash, false, NorProfile{}, cg50.id);
        } catch (const Fault&) {
            rejected = true;
        }
        require(rejected, "No accidental 4 MiB timed NOR on CG");
        std::cout << "CG profiles, reset, RAM, LCD, and frame DMA passed\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
