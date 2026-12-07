#include "emu98/memory_bus.hpp"

#include <iostream>

using namespace emu98;
namespace {
void require(bool ok, const char* message) {
    if (!ok)
        throw Fault(message);
}
} // namespace
int main() {
    try {
        std::vector<u8> image(gii_sh4a.flash_bytes, u8{0xff});
        image[0] = 0x12;
        image[1] = 0x34;
        MemoryBus bus(image, gii_sh4a);
        require(bus.peek(0xa0000000, 2) == 0x1234u, "Physical flash alias");
        require(!bus.write_ram(0xa0000000, 2, 0), "Flash bypass denied");
        require(bus.write_ram(0x88000000, 4, 0x11223344) &&
                    bus.read_ram(0xa8000000, 4) == 0x11223344u &&
                    bus.fetch_ram(0x08000000) == 0x1122u,
                "RAM aliases and endianness");
        require(bus.write_ram(0xfd804000, 2, 0x9876) && bus.peek(0xfd800000, 2) == 0x9876u,
                "ILRAM mirror");
        require(bus.write_ram(0xe5000000, 1, 0xaa) && bus.write_ram(0xfe200000, 1, 0xbb) &&
                    bus.peek(0xe5000000, 1) == 0xaau && bus.peek(0xfe200000, 1) == 0xbbu,
                "Internal RAM banks");
        require(!bus.peek(0xa44b0000, 2) && !bus.write_ram(0xa44b0000, 2, 1),
                "MMIO never treated as array memory");
        require(!bus.read_ram(0x8807ffff, 2), "RAM boundary");
        bool refused = false;
        try {
            bus.read_ram(0xfd803fff, 2);
        } catch (const Fault&) {
            refused = true;
        }
        require(refused, "ILRAM crossing cannot alias across bank boundary");
        MemoryBus second(image, gii_sh4a);
        require(second.read_ram(0x88000000, 4) == 0u, "Independent physical memory");
        require(bus.flash_image()[0] == image[0], "Original flash preserved");
        std::cout << "Physical array bus mapping and ownership passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
