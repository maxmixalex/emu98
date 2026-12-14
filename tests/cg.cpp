#include "emu98/machine.hpp"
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
} // namespace
int main() {
    try {
        std::vector<u8> flash(cg50.flash_bytes, 0xff);
        const std::string_view signature = "CASIOWIN";
        std::copy(signature.begin(), signature.end(), flash.begin() + cg50.signature_offset);
        // Two real SH instructions: BRA to itself, delay-slot NOP.
        flash[0] = 0xaf; flash[1] = 0xfe;
        flash[2] = 0x00; flash[3] = 0x09;
        for (const auto& p : cg_research_profiles()) {
            auto m = Machine::open_image(flash, true, std::nullopt, p.id);
            require(m->profile.id == p.id && m->color_display(), "Explicit CG board");
            m->run(16);
            require(m->cpu.pc == 0xa0000000 || m->cpu.pc == 0xa0000002, "Native reset loop");
            m->write(p.ram_base | 0x80000000u, 4, 0x12345678);
            require(m->read(p.ram_base | 0xa0000000u, 4) == 0x12345678, "RAM aliases");
            m->write(p.ram_base + p.ram_bytes - 2, 2, 0x1234);
            require(m->read(p.ram_base + p.ram_bytes - 2, 2) == 0x1234, "RAM last word");
            require(!m->lcd_display_enabled(), "Initial LCD off");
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
            if (p.id == cg50.id)
                test_dma(*m);
        }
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
