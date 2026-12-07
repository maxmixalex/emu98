#include "emu98/machine.hpp"
#include <algorithm>
#include <iostream>
using namespace emu98;
void check(bool b, const char* s) {
    if (!b)
        throw Fault(s);
}
template <class F> void fail(F f) {
    try {
        f();
    } catch (const Fault&) {
        return;
    }
    throw Fault("expected fault");
}
template <class F> void nak(F f) {
    try {
        f();
    } catch (const UsbNak&) {
        return;
    }
    throw Fault("expected NAK");
}
int main() {
    try {
        UsbController u;
        auto w = [&](u32 a, u32 v) { u.write(a, 2, v); };
        auto r = [&](u32 a) { return u.read(a, 2); };
        fail([&] { u.reset_bus(); });
        u.connect(true);
        w(0, 0x411);
        check(u.ready(), "USB enabled");
        u.reset_bus();
        u.setup(0, 5, 7, 0, 0);
        w(0x60, 5);
        u.control_write_status();
        check(r(0x50) == 7, "set address");
        u.setup(0, 9, 1, 0, 0);
        w(0x60, 5);
        u.control_write_status();
        w(0x64, 3);
        w(0x68, 0x4312);
        w(0x6a, 0x3c20);
        w(0x6c, 64);
        w(0x2c, 0x103);
        for (unsigned i = 0; i < 17; ++i)
            u.write(0x1c, 4, 0x12345678);
        check(!(r(0x2e) & 0x8000), "continuous TX uncommitted");
        nak([&] { u.take_in(3); });
        w(0x2e, 0x8000);
        nak([&] { u.take_in(3); });
        w(0x74, 2);
        fail([&] { u.take_in(3); });
        w(0x74, 1);
        auto first = u.take_in(3);
        check(first.size() == 64 && r(0x4a) == 0, "64-byte packet");
        auto last = u.take_in(3);
        check(last.size() == 4 && r(0x4a) == 8, "short packet and BEMP");
        first.insert(first.end(), last.begin(), last.end());
        for (unsigned i = 0; i < 68; ++i)
            check(first[i] == u8(0x12345678u >> (24 - 8 * (i % 4))), "FIFO endian");
        w(0x64, 4);
        w(0x68, 0x4181);
        w(0x6c, 64);
        w(0x76, 1);
        w(0x28, 0x104);
        std::array<u8, 6> data{1, 2, 3, 4, 5, 6};
        fail([&] { u.bulk_out(2, data); });
        u.bulk_out(1, data);
        nak([&] { u.bulk_out(1, data); });
        check(r(0x46) == 16 && (r(0x76) & 3) == 0, "short OUT PID and BRDY");
        check(u.read(0x18, 4) == 0x01020304 && u.read(0x18, 4) == 0x05060000, "short read padding");
        fail([&] { u.read(0x18, 1); });
        u.connect(false);
        check(!u.ready() && !u.active() && r(0x50) == 0, "detach reset");
        // Cable flag must survive masking, then clear and not duplicate the edge.
        std::vector<u8> image(gii_sh4a.flash_bytes, 255);
        std::copy_n("CASIOWIN", 8, image.begin() + 0x10000);
        Machine m(image, false, NorProfile{});
        m.enable_usb();
        m.write(0xa414001c, 2, 3 << 12);
        m.write(0xa4140010, 4, 13 << 24);
        m.write(0xa4140044, 1, 0x40);
        m.usb_connect(true);
        check(m.read(0xa4140024, 1) & 0x40, "masked cable edge retained");
        check(m.read(0xa4050162, 1) & 2, "GPIO cable level");
        m.write(0xa4140064, 1, 0x40);
        m.write(0xa4140024, 1, 0xbf);
        m.usb_connect(true);
        check(!(m.read(0xa4140024, 1) & 0x40), "no duplicate edge");
        m.usb_connect(false);
        check(m.read(0xa4140024, 1) & 0x40, "detach edge");
        check(sha256({}) == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855",
              "SHA empty");
        std::array<u8, 3> abc{'a', 'b', 'c'};
        check(sha256(abc) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad",
              "SHA abc");
        fail([&] {
            std::vector<StorageFile> f{{"A.G1L", {1}}};
            Machine::stage_files(image, f);
        });
        std::cout << "USB controller, cable and storage guard tests passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
