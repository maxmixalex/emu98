#include "emu98/machine.hpp"
#include <algorithm>
#include <iostream>
using namespace emu98;
void check(bool c, const char* m) {
    if (!c)
        throw Fault(m);
}
template <class F> void fails(F f) {
    try {
        f();
    } catch (const Fault&) {
        return;
    }
    throw Fault("expected failure");
}
int main() {
    try {
        std::vector<u8> rom(gii_sh4a.flash_bytes, 0xff);
        std::copy_n("CASIOWIN", 8, rom.begin() + 0x10000);
        std::vector<u8> image(SdController::image_size);
        for (unsigned i = 0; i < 1024; ++i)
            image[i] = u8(i * 17 + 3);
        Machine m(rom, false, NorProfile{});
        fails([&] { m.attach_sd(std::span<const u8>(image).first(1)); });
        m.attach_sd(image);
        image[0] ^= 0xff;
        check(m.sd()->image()[0] == 3, "media copy");
        fails([&] { m.attach_sd({}); });
        auto w = [&](u32 a, u16 v) { m.write(SdController::base + a, 2, v); };
        auto r = [&](u32 a) { return m.read(SdController::base + a, 2); };
        w(0, 0);
        w(0, 55);
        w(0, 41);
        w(0, 2);
        w(0, 3);
        w(4, 0);
        w(6, 1);
        w(0, 7);
        w(4, 0);
        w(6, 0);
        w(0x26, 512);
        w(0, 17);
        check((r(0x1c) & 0x21) == 0x21 && (r(0x1e) & 0x100), "read ready");
        for (unsigned i = 0; i < 512; i += 2)
            check(r(0x30) == (u32(u8(i * 17 + 3)) << 8 | u8((i + 1) * 17 + 3)), "FIFO endian");
        check((r(0x1c) & 4) && !(r(0x1e) & 0x100), "read completion");
        fails([&] { r(0x30); });
        w(0xa, 2);
        w(0, 18);
        for (unsigned i = 0; i < 1024; i += 2)
            check(r(0x30) == (u32(u8(i * 17 + 3)) << 8 | u8((i + 1) * 17 + 3)), "multiple sectors");
        check(m.sd()->sectors_read() == 3, "read counts");
        w(0, 24);
        check(r(0x1e) & 8, "write rejection");
        fails([&] { w(0x30, 0); });
        w(4, 0xff00);
        w(6, 0xffff);
        w(0, 17);
        check(r(0x1e) & 8, "out of range rejected");
        auto fresh = m.cold_restart();
        check(fresh->sd()->image()[0] == 3 && fresh->sd()->sectors_read() == 0 &&
                  fresh->sd()->trace().empty(),
              "restart card preserved and reset");
        Machine empty(rom, false, NorProfile{});
        empty.attach_sd({});
        empty.write(SdController::base, 2, 8);
        check(!(empty.read(SdController::base + 0x1c, 2) & 0x20) &&
                  (empty.read(SdController::base + 0x1e, 2) & 0x40),
              "no card");
        // Verify a formatted image and writable block transactions, including
        // multi-block transfer and a stop in the middle of a sector.
        const auto formatted = make_sd_image();
        check(formatted.size() == SdController::image_size && formatted[510] == 0x55 &&
                  formatted[511] == 0xaa && formatted[32 * 512 + 510] == 0x55 &&
                  formatted[32 * 512 + 511] == 0xaa,
              "FAT16 MBR and boot signatures");
        Machine rw(rom, false, NorProfile{});
        rw.attach_sd(formatted, true);
        auto ww = [&](u32 a, u16 v) { rw.write(SdController::base + a, 2, v); };
        auto rr = [&](u32 a) { return rw.read(SdController::base + a, 2); };
        ww(0, 55);
        ww(0, 41);
        ww(4, 0);
        ww(6, 1);
        ww(0, 7);
        ww(6, 0);
        ww(4, 0x2000);
        ww(0x26, 512);
        ww(0, 24);
        check((rr(0x1c) & 0x80) && (rr(0x1e) & 0x280) == 0x280, "Writable card ready");
        for (unsigned i = 0; i < 256; ++i)
            ww(0x30, u16(0xa500u + i));
        check(rw.sd()->modified() && rw.sd()->sectors_written() == 1 && (rr(0x1c) & 4) &&
                  !(rr(0x1e) & 0x200),
              "Single sector write complete");
        ww(0, 17);
        for (unsigned i = 0; i < 256; ++i)
            check(rr(0x30) == 0xa500u + i, "Write then read exact data");
        ww(4, 0x2200);
        ww(0xa, 2);
        ww(0, 25);
        for (unsigned i = 0; i < 256; ++i)
            ww(0x30, 0xcafe);
        ww(0x30, 0x1234);
        ww(0, 12);
        check(rw.sd()->sectors_written() == 2 && rw.sd()->image()[0x2200] == 0xca &&
                  rw.sd()->image()[0x2400] == formatted[0x2400],
              "Stop discards partial block");
        auto rw_fresh = rw.cold_restart();
        check(rw_fresh->sd()->modified() && rw_fresh->sd()->writable() &&
                  std::ranges::equal(rw.sd()->image(), rw_fresh->sd()->image()),
              "Writable card persists across restart");
        rw_fresh->mark_sd_saved();
        check(!rw_fresh->sd()->modified(), "Export clears dirty state");
        std::cout
            << "SDHI read-only, writable, FAT16, multiblock and interrupted write tests passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
