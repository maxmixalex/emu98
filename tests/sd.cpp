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
        std::cout << "SDHI read-only controller tests passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
