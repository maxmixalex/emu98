#include "emu98/machine.hpp"
#include "emu98/session.hpp"
#include "../core/usb_msc.hpp"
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
void test_byte_usb() {
    UsbController u(true);
    auto w = [&](u32 a, u32 v) { u.write(a, 1, v); };
    auto r = [&](u32 a) { return u.read(a, 1); };
    check(r(0x18) == 0x10 && r(0x48) == 7, "byte USB reset flags");
    w(0x38, 1);
    u.connect(true);
    check(!u.irq() && u.irq_secondary() && r(0x1c) == 9, "VBUS routed to USI1");
    w(0x1c, 0xfe);
    check(!u.irq_secondary() && r(0x1c) == 8, "VBUS monitor is read-only");
    w(0x34, 0x80);
    u.reset_bus();
    check(u.irq() && r(0x18) == 0x90, "bus reset routed to USI0");
    w(0x18, 0x7f);
    check(!u.irq(), "W0C reset flag");
    u.setup(0, 5, 7, 0, 0);
    u.setup(0, 9, 1, 0, 0);
    u.control_write_status();
    u.setup(0x80, 6, 0x100, 0, 18);
    const std::array<u8, 8> setup{0x80, 6, 0, 1, 0, 0, 18, 0};
    check(r(0x18) & 8, "setup flag");
    for (const auto value : setup)
        check(r(8) == value, "little-endian SETUP FIFO");
    nak([&] { u.take_in(0); });
    w(0x20, 4);
    w(0x18, 0xf7);
    for (unsigned start : {0u, 8u, 16u}) {
        const auto count = start == 16 ? 2u : 8u;
        for (unsigned i = 0; i < count; ++i)
            w(0, start + i);
        w(0x20, 1);
        auto data = u.take_in(0);
        check(data.size() == count, "EP0 packet length");
        for (unsigned i = 0; i < count; ++i)
            check(data[i] == start + i, "EP0 multi-packet data");
    }
    u.control_read_status();
    u.finish_read_status(); // valid even if the status interrupt is masked
    check(r(0x18) & 4, "status-stage event remains latched");
    const std::array<u8, 3> first{1, 2, 3}, second{4, 5, 6};
    u.bulk_out(1, first);
    u.bulk_out(1, second);
    nak([&] { u.bulk_out(1, first); });
    check(r(0x3c) == first.size() && (r(0x18) & 0x40), "first OUT bank owns packet");
    for (const auto value : first)
        check(r(0xc) == value, "OUT data");
    check(r(0x18) & 0x40, "OUT bank remains owned until RDFN");
    w(0x20, 0x20);
    for (const auto value : second)
        check(r(0xc) == value, "second OUT bank promoted");
    w(0x20, 0x20);
    check(!(r(0x18) & 0x40), "OUT banks released");
    u.bulk_out(1, {});
    check(r(0x3c) == 0 && (r(0x18) & 0x40), "zero-length OUT packet owns bank");
    w(0x20, 0x20);
    for (const auto& packet : {first, second}) {
        for (const auto value : packet)
            w(0x10, value);
        w(0x20, 0x10);
    }
    check(!(r(0x18) & 0x10) && (r(0x2c) & 0x10), "both IN banks committed");
    fail([&] { w(0x10, 7); });
    fail([&] { w(0x20, 0x10); });
    check(std::ranges::equal(u.take_in(3), first), "first IN bank sent");
    check((r(0x18) & 0x10) && (r(0x2c) & 0x10), "one IN bank free");
    check(std::ranges::equal(u.take_in(3), second), "second IN bank sent in order");
    nak([&] { u.take_in(3); });
    w(0x30, 2);
    fail([&] { u.bulk_out(1, first); });
    w(0x30, 4);
    fail([&] { u.take_in(3); });
    u.connect(false);
    check(!u.ready() && !u.active() && (r(0x1c) & 1), "byte USB detach");
}
void test_mass_storage_wire() {
    constexpr std::array<u8, 32> config{9,  2, 32, 0, 1, 1,    0, 0xc0, 0x32, 9, 4,
                                        0,  0, 2,  8, 6, 0x50, 0, 7,    5,    1, 2,
                                        64, 0, 0,  7, 5, 0x82, 2, 64,   0,    0};
    const auto iface = detail::parse_msc_configuration(config);
    check(iface.configuration == 1 && iface.interface_number == 0 && iface.out_endpoint == 1 &&
              iface.in_endpoint == 0x82,
          "GIII mass-storage descriptor");
    auto malformed = config;
    malformed[16] = 0xff;
    fail([&] { detail::parse_msc_configuration(malformed); });
    malformed = config;
    malformed[27] = 1;
    fail([&] { detail::parse_msc_configuration(malformed); });
    fail([&] { detail::parse_msc_configuration(std::span(config).first(31)); });
    constexpr std::array<u8, 10> read{0x28, 0, 0, 0, 0, 29, 0, 0, 8, 0};
    const auto cbw = detail::make_msc_cbw(0x12345678, 4096, read);
    check(cbw[0] == 'U' && cbw[3] == 'C' && cbw[4] == 0x78 && cbw[7] == 0x12 && cbw[8] == 0 &&
              cbw[9] == 16 && cbw[12] == 0x80 && cbw[14] == 10 &&
              std::ranges::equal(std::span(cbw).subspan(15, read.size()), read),
          "SCSI READ(10) CBW");
    auto write = read;
    write[0] = 0x2a;
    const auto write_cbw = detail::make_msc_cbw(0x12345678, 4096, write, true);
    check(write_cbw[12] == 0 && write_cbw[15] == 0x2a && write_cbw[9] == 16,
          "SCSI WRITE(10) CBW data-out direction");
    std::array<u8, 13> csw{'U', 'S', 'B', 'S', 0x78, 0x56, 0x34, 0x12};
    detail::validate_msc_csw(csw, 0x12345678, 4096, 4096);
    fail([&] { detail::validate_msc_csw(csw, 0x12345679, 4096, 4096); });
    fail([&] { detail::validate_msc_csw(csw, 0x12345678, 4096, 4032); });
    csw[9] = 16;
    fail([&] { detail::validate_msc_csw(csw, 0x12345678, 4096, 4096); });
    csw[9] = 0;
    csw[12] = 1;
    fail([&] { detail::validate_msc_csw(csw, 0x12345678, 4096, 4096); });
}
void test_persisted_disk() {
    constexpr std::size_t erase = 65536, page = 4096, size = page * 2 + 512;
    std::vector<u8> flash(erase * 2, 0xff);
    check(detail::msc_flash_volume(flash, size).empty(), "No mapping on erased NOR");
    auto put = [&](std::size_t where, u32 n) {
        for (unsigned k = 0; k < 4; ++k)
            flash[where + k] = u8(n >> (24 - 8 * k));
    };
    const auto record = [&](std::size_t block, std::size_t slot, u8 logical, u32 generation,
                            u8 fill) {
        const auto meta = block * erase + 15 * page;
        flash[meta + 0x5c0] = 0x22;
        flash[meta + 0x5c1] = 0x0f;
        for (std::size_t j = 0; j < 3; ++j) {
            put(meta + 0x3c0 + j * 8, ~u32(block + 1));
            put(meta + 0x3c4 + j * 8, u32(block + 1));
        }
        const auto tag = meta + slot * 64;
        flash[tag] = 0x11;
        flash[tag + 1] = 0x0f;
        put(tag + 2, ~generation);
        flash[tag + 6] = 0;
        flash[tag + 7] = logical;
        auto* dest = flash.data() + block * erase + slot * page;
        std::fill_n(dest, page, fill);
        if (!logical) {
            dest[510] = 0x55;
            dest[511] = 0xaa;
        }
    };
    record(0, 4, 0, 2, 0x22);
    record(1, 1, 0, 1, 0x11);
    record(1, 3, 2, 1, 0x23);
    record(1, 4, 15, 5, 0x45);
    const auto disk = detail::msc_flash_volume(flash, size);
    check(disk.size() == size && disk.front() == 0x22 && disk[page] == 0xff && disk.back() == 0x23,
          "Page generation wins over physical order, erased gaps and partial last page");
    flash[0xf3c8] ^= 1;
    check(detail::msc_flash_volume(flash, size).empty(), "Torn erase block metadata");
    flash[0xf3c8] ^= 1;
    record(1, 6, 0, 2, 0x33);
    check(detail::msc_flash_volume(flash, size).empty(), "Ambiguous generation");
    check(detail::msc_flash_volume(flash, size - 1).empty(), "Unaligned volume size");
}

void test_cg_storage_routing() {
    std::vector<u8> flash(cg50.flash_bytes, 0xff);
    std::copy_n("CASIOWIN", 8, flash.begin() + cg50.signature_offset);
    for (const auto& profile : {cg50, cg100, graphmathplus, fx1au}) {
        Session session(Machine::open_image(flash, true, std::nullopt, profile.id));
        auto& machine = session.machine();
        check(!machine.uses_usb_mass_storage(), "CG must not select the GIII transfer protocol");
        auto host = machine.usb_mass_storage_host();
        check(host.blocks() == 0, "CG has a native USB host before enumeration");
        fail([&] { (void)session.read_giii_usb_volume(); });
        fail([&] { session.configure_sd({}); });
        const StorageCopyRequest copy{MainMemoryPath{"PROGRAM", "A.g1m"}, std::string("A.g1m"), 1};
        fail([&] { session.copy_storage_files(std::span(&copy, 1)); });
        check(!machine.sd() && !machine.usb()->attached() && machine.cpu.cycles == 0,
              "Rejected cross-profile storage operations must not touch CG state");
    }
}

int main() {
    try {
        test_persisted_disk();
        test_cg_storage_routing();
        test_byte_usb();
        test_mass_storage_wire();
        UsbController u;
        auto w = [&](u32 a, u32 v) { u.write(a, 2, v); };
        auto r = [&](u32 a) { return u.read(a, 2); };
        fail([&] { u.reset_bus(); });
        u.connect(true);
        w(0, 0x411);
        check(u.ready(), "USB enabled");
        check(u.read(4, 4) == (r(4) << 16), "USB status pair on the big-endian bus");
        fail([&] { (void)u.read(6, 4); });
        // gint configures DCP before the host resets the bus.
        w(0x5c, 0x10);
        w(0x5e, 64);
        w(0x92, 19);
        w(0x90, 0x200);
        check(r(0x90) == 0x200 && r(0x92) == 19, "transaction counter state");
        w(0x90, 0x100);
        check(r(0x90) == 0 && r(0x92) == 0, "transaction counter clear");
        w(0xa2, 5);
        w(0xa0, 0x200);
        u.reset_bus();
        check(r(0x5c) == 0x10 && r(0x5e) == 64, "DCP configuration survives reset");
        check(r(0xa0) == 0 && r(0xa2) == 0, "bus reset clears transaction counters");
        check(r(0x42) == 0 && r(0x4c) == 0 && r(0x4e) == 0, "status register reads");
        w(0x42, 0);
        w(0x4c, 0);
        for (unsigned a : {0x68, 0x6a, 0x6c, 0x6e}) {
            w(a, 0xffff);
            check(r(a) == 0, "no pipe selected");
        }
        w(0x64, 1);
        check(r(0x68) == 0 && r(0x6a) == 0 && r(0x6c) == 0 && r(0x6e) == 0,
              "unselected writes do not configure a pipe");
        w(0x64, 10);
        fail([&] { r(0x68); });
        w(0x64, 0);
        u.setup(0, 5, 7, 0, 0);
        check(r(0x50) == 7 && (r(0x40) & 0x38) == 0x20 && !(r(0x40) & 0x0800),
              "hardware set address without a control interrupt");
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
        u.power_off();
        check(u.attached() && !u.ready() && !u.active() && !u.irq(), "power-off retains cable");
        w(0, 0x411);
        check(u.ready(), "power-off allows pull-up re-enable");
        u.connect(false);
        check(!u.ready() && !u.active() && r(0x50) == 0, "detach reset");
        // Cable flag must survive masking, then clear and not duplicate the edge.
        std::vector<u8> image(gii_sh4a.flash_bytes, 255);
        std::copy_n("CASIOWIN", 8, image.begin() + 0x10000);
        Machine m(image, false, NorProfile{});
        m.enable_usb();
        m.write(0xa414001c, 2, 1 << 12);
        m.write(0xa4140010, 4, 13 << 24);
        m.write(0xa4140044, 1, 0x40);
        m.usb_connect(true);
        check(m.read(0xa4140024, 1) & 0x40, "masked cable edge retained");
        check(m.read(0xa4050162, 1) & 2, "GPIO cable level");
        m.write(UsbController::base, 2, 0x411);
        check(m.usb()->ready(), "powered USB ready");
        m.write(0xa40501d4, 2, 0);
        check(!m.usb()->ready() && m.usb()->attached(), "UPONCR power-off");
        m.write(0xa40501d4, 2, 0x600);
        m.write(UsbController::base, 2, 0x411);
        check(m.usb()->ready(), "UPONCR power-on and pull-up");
        m.write(0xa4140064, 1, 0x40);
        m.write(0xa4140024, 1, 0xbf);
        m.usb_connect(true);
        check(!(m.read(0xa4140024, 1) & 0x40), "no duplicate edge");
        m.usb_connect(false);
        check(!(m.read(0xa4140024, 1) & 0x40), "rising edge ignores detach");
        m.write(0xa414001c, 2, 0);
        m.usb_connect(true);
        check(!(m.read(0xa4140024, 1) & 0x40), "falling edge ignores attach");
        m.usb_connect(false);
        check(m.read(0xa4140024, 1) & 0x40, "falling edge on detach");
        m.write(0xa4140024, 1, 0xbf);
        check(!(m.read(0xa4140024, 1) & 0x40), "edge acknowledgement clears request");
        m.write(0xa414001c, 2, 2 << 12);
        check(m.read(0xa4140024, 1) & 0x40, "low level asserted on detach");
        m.write(0xa4140024, 1, 0xbf);
        check(m.read(0xa4140024, 1) & 0x40, "low level reasserts after acknowledgement");
        m.usb_connect(true);
        check(!(m.read(0xa4140024, 1) & 0x40), "low level clears on attach");
        m.write(0xa414001c, 2, 3 << 12);
        check(m.read(0xa4140024, 1) & 0x40, "high level asserted on attach");
        m.write(0xa4140024, 1, 0xbf);
        check(m.read(0xa4140024, 1) & 0x40, "high level reasserts after acknowledgement");
        m.usb_connect(false);
        check(!(m.read(0xa4140024, 1) & 0x40), "high level clears on detach");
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
