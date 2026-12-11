// Opt-in execution of the actual cross-built add-in on an owned ROM archive.
// Do not save or print ROM contents. The input archive is never modified.
#include "emu98/session.hpp"
#include "emu98/usb_rom_capture.hpp"

#include <algorithm>
#include <array>
#include <fstream>
#include <iostream>

using namespace emu98;
namespace {
void require(bool condition, const char* message) {
    if (!condition)
        throw Fault(message);
}
std::vector<u8> load(const char* path, std::size_t maximum) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    require(bool(file), "Open integration input");
    const auto size = file.tellg();
    require(size > 0 && std::size_t(size) <= maximum, "Bound integration input size");
    std::vector<u8> bytes(static_cast<std::size_t>(size));
    file.seekg(0);
    require(bool(file.read(reinterpret_cast<char*>(bytes.data()), bytes.size())), "Read input");
    return bytes;
}
void test(const char* path, const char* companion) {
    const auto prefix = load(path, gii_sh4a.flash_bytes);
    require(prefix.size() == 0x250000 || prefix.size() == 0x270000 ||
                prefix.size() == gii_sh4a.flash_bytes,
            "Expected local ROM archive or full image");
    auto rom = prefix;
    rom.resize(gii_sh4a.flash_bytes, 0xff);
    const auto addin = load(companion, 128 * 1024);
    const bool sh3 = has_sh3_boot_layout(rom);
    Session session(Machine::open_image(rom, sh3));
    auto& initial = session.machine();
    initial.enable_usb();
    session.run(25'000'000);
    const auto tap = [&](const char* key) {
        session.machine().key(key);
        session.run(15'000'000);
    };
    if (prefix.size() != gii_sh4a.flash_bytes)
        for (auto key : {"F6", "EXE", "MENU"})
            tap(key);
    auto& installer = session.machine();
    installer.enable_usb();
    installer.usb_connect(true);
    if (sh3) {
        session.run(1'000'000);
        for (auto key : {"MENU", "E", "F4", "F1", "F2"})
            tap(key);
    } else {
        session.run(20'000'000);
        tap("F1");
    }
    auto p7 = installer.usb_host();
    p7.enumerate();
    const auto family = p7.prepare_rom_dumper(addin);
    std::cout << "DataTrans family " << family << ", companion installed\n" << std::flush;
    require(p7.get("E98DUMP.G1A") == addin, "Native DataTrans installation/readback");
    p7.end();
    installer.usb_connect(false);
    session.run(20'000'000);
    session.restart();
    session.run(25'000'000);
    auto& m = session.machine();
    m.enable_usb();
    for (auto key : {"MENU", "DOWN", "DOWN", "DOWN", "DOWN", "RIGHT", "RIGHT"})
        tap(key);
    m.set_breakpoint(0x00300200);
    tap("EXE");
    require(m.at_breakpoint(), "Original G1A loader did not launch the companion");
    m.clear_breakpoint();
    session.run(10'000'000);
    m.usb_connect(true);
    session.run(sh3 ? 1'000'000 : 20'000'000);
    if (!sh3)
        tap("EXIT"); // Dismiss the stock USB mode selection dialog.
    tap("EXE");
    const std::vector<u8> before(m.flash_image().begin(), m.flash_image().end());
    require(std::ranges::equal(std::span(rom).first(0x250000), std::span(before).first(0x250000)),
            "Bootcode and OS unchanged");
    auto host = m.usb_host();
    host.enumerate(false);
    std::cout << "Companion USB enumerated\n" << std::flush;
    auto capture = host.capture_rom_native([](std::size_t received) {
        if (received % (1024 * 1024) == 16)
            std::cout << "Received " << received - 16 << " flash bytes\n" << std::flush;
    });
    require(capture.checksummed && capture.image == before &&
                std::ranges::equal(m.flash_image(), before),
            "Exact read-only ROM capture");
    session.run(5'000'000); // Let the original close syscall finish after the last ACK.
    require(m.cpu.illegal == 0 && (!sh3 || m.unknown_mmio().empty()),
            "Unsupported instruction/MMIO");
    require(load(path, gii_sh4a.flash_bytes) == prefix, "Original archive unchanged");
    std::cout << family << ' ' << identify_rom(rom).os_version
              << ": native installation, real G1A and exact 4 MiB USB capture PASS\n";
}
} // namespace
int main(int argc, char** argv) {
    try {
        require(argc == 3, "Pass an owned ROM archive and E98DUMP-NATIVE.G1A");
        test(argv[1], argv[2]);
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
