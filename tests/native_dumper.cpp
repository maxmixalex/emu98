// Local-only test of the DataTrans installation logic used by the USB wizard.
// Never print private directory names or modify the original ROM.
#include "emu98/machine.hpp"

#include <algorithm>
#include <fstream>
#include <iostream>

using namespace emu98;
namespace {
void require(bool value, const char* message) {
    if (!value)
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
void boot(Machine& machine) {
    machine.enable_usb();
    machine.run(25'000'000);
    machine.usb_connect(true);
    machine.run(20'000'000);
    machine.key("F1");
    machine.run(12'000'000);
}
void test(const char* path, const char* companion) {
    const auto rom = load(path, gii_sh4a.flash_bytes);
    const auto addin = load(companion, 128 * 1024);
    Machine machine(rom);
    boot(machine);
    auto host = machine.usb_host();
    host.enumerate();
    const auto before = host.list();
    host.prepare_rom_dumper(addin);
    require(host.get("E98DUMP.G1A") == addin, "Exact companion bytes installed");
    const auto installed = host.list();
    for (const auto& entry : before)
        require(std::ranges::any_of(installed,
                                    [&](const UsbEntry& next) {
                                        return next.directory == entry.directory &&
                                               next.name == entry.name && next.size == entry.size;
                                    }),
                "Installation preserves existing catalog");
    const auto before_reuse = sha256(machine.flash_image());
    host.prepare_rom_dumper(addin);
    require(sha256(machine.flash_image()) == before_reuse, "Existing companion reused unchanged");
    auto different = addin;
    different.at(0x310) ^= 1;
    bool refused = false;
    try {
        host.prepare_rom_dumper(different);
    } catch (const Fault&) {
        refused = true;
    }
    require(refused && host.get("E98DUMP.G1A") == addin &&
                sha256(machine.flash_image()) == before_reuse,
            "Different companion rejected without overwrite");
    host.end();
    machine.usb_connect(false);
    machine.run(20'000'000);
    const auto flash = machine.flash_image();
    require(std::equal(rom.begin(), rom.begin() + 0x250000, flash.begin()), "Firmware unchanged");
    Machine restarted(flash);
    boot(restarted);
    auto reader = restarted.usb_host();
    reader.enumerate();
    require(reader.get("E98DUMP.G1A") == addin, "Companion persists after cold boot");
    reader.end();
    require(load(path, gii_sh4a.flash_bytes) == rom, "Original input remains unchanged");
    std::cout << identify_rom(rom).os_version
              << " native companion install/reuse/conflict passed\n";
}
} // namespace
int main(int argc, char** argv) {
    try {
        require(argc == 3, "Pass an owned ROM and a compiled E98DUMP.G1A");
        test(argv[1], argv[2]);
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
