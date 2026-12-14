// Opt-in native Bootcode recovery regression, using only private image copies.
#include "emu98/machine.hpp"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <string_view>
using namespace emu98;
namespace {
void check(bool condition, const char* message) {
    if (!condition)
        throw Fault(message);
}
std::vector<u8> load(const char* path) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    check(file && file.tellg() == gii_sh4a.flash_bytes, "expected exact 4 MiB image");
    std::vector<u8> image(gii_sh4a.flash_bytes);
    file.seekg(0);
    check(bool(file.read(reinterpret_cast<char*>(image.data()), image.size())),
          "image read failed");
    check(sha256(image) == "d1b3380c6b6df5952646df3e96861dd76f361e8eea36a16d5c2a0c5465cdd9ac",
          "wrong historical regression image");
    return image;
}
void verify(std::vector<u8> image, std::string_view scenario) {
    auto m = Machine::open_recovery(image);
    m->enable_usb();
    m->enable_gpio_keys();
    m->audit_boot_fetches();
    for (auto key : {"OPTN", "EXP", "AC/ON"})
        m->key(key, "down");
    constexpr std::string_view recovery_screen =
        "2563ddcc590010b5b556f67847474f05d23b3151a35ede78dc9bc2b6c8ebc2c2";
    // Hold the physical recovery chord for half a modeled second, then release.
    // With the delay unit enabled, the Bootcode samples keys after LCD delays.
    m->run(15'000'000);
    m->key("", "release-all");
    for (unsigned i = 0; i < 450 && sha256(m->lcd) != recovery_screen; ++i)
        m->run(100'000);
    check(sha256(m->lcd) == recovery_screen, "Bootcode recovery LCD mismatch");
    m->usb_connect(true);
    m->run(6'000'000);
    for (unsigned i = 0; i < 54 && !m->usb()->ready(); ++i)
        m->run(1'000'000);
    m->usb_host().enumerate();
    check(m->usb_host().recovery_protocol() == "7.00", "Bootcode information exchange failed");
    m->usb_connect(false);
    check(!m->usb()->ready() && !m->usb()->active(), "USB disconnect not cleared");
    check(m->status_json().find("\"boot_first_outside\":null") != std::string::npos,
          "executed outside Bootcode");
    check(m->cpu.illegal == 0 && !m->nor_status()->busy && m->nor_status()->rejected == 0,
          "recovery fault or unexpected NOR operation");
    check(std::equal(image.begin(), image.end(), m->flash_image().begin()),
          "recovery changed flash");
    std::cout << "PASS " << scenario
              << ": native recovery LCD, Bootcode-only fetches, P7 7.00 information and "
                 "disconnect; flash unchanged\n";
}
} // namespace
int main(int argc, char** argv) {
    try {
        check(argc == 2, "provide exact privately owned 2.05 flash");
        auto base = load(argv[1]);
        verify(base, "intact");
        auto damaged = base;
        std::fill_n(damaged.begin() + 0x10000, 8, u8{0xff});
        bool rejected = false;
        try {
            Machine normal(damaged);
        } catch (const Fault&) {
            rejected = true;
        }
        check(rejected, "normal constructor must still reject invalid OS signature");
        verify(damaged, "missing OS signature");
        std::fill(damaged.begin() + 0x10000, damaged.begin() + 0x250000, u8{0xff});
        verify(damaged, "whole OS erased");
        damaged[0] ^= 1;
        rejected = false;
        try {
            (void)Machine::open_recovery(damaged);
        } catch (const Fault&) {
            rejected = true;
        }
        check(rejected, "recovery must reject modified Bootcode");
        std::cout << "PASS ordinary loader and recovery loader rejection boundaries\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
