#include "emu98/g1a.hpp"
#include "g1a_probe.hpp"

#include <algorithm>
#include <fstream>
#include <iostream>
#include <iterator>
#include <vector>

using namespace emu98;
int main(int argc, char** argv) {
    try {
        std::vector<u8> fixture(0x400);
        const std::array<u8, 14> magic{'U', 'S',  'B', 'P',  'o', 'w',  'e',
                                       'r', 0xf3, 0,   0x10, 0,   0x10, 0};
        for (std::size_t i = 0; i < magic.size(); ++i)
            fixture[i] = u8(~magic[i]);
        const u32 len = u32(fixture.size()) ^ 0xffffffffu;
        for (unsigned i = 0; i < 4; ++i)
            fixture[0x10 + i] = u8(len >> ((3 - i) * 8));
        const std::string name = "E98Dump", version = "00.05.0001";
        std::copy(name.begin(), name.end(), fixture.begin() + 0x1d4);
        std::copy(version.begin(), version.end(), fixture.begin() + 0x30);
        fixture[0x4c] = 0x80;
        fixture[0x8f] = 0x04;
        const auto parsed = inspect_g1a(fixture);
        if (parsed.name != name || parsed.version != version || parsed.icon.front() != 0x80 ||
            parsed.icon.back() != 4)
            throw Fault("G1A metadata mismatch");
        const auto refuses = [](std::span<const u8> bytes) {
            try {
                (void)inspect_g1a(bytes);
            } catch (const Fault&) {
                return;
            }
            throw Fault("Malformed G1A accepted");
        };
        auto large = test::probe(800 * 1024);
        if (inspect_g1a(large).name != "EMU98")
            throw Fault("Large G1A metadata");
        large.pop_back();
        refuses(large);
        refuses(std::span<const u8>(fixture).first(0x200));
        fixture[0x10] ^= 1;
        refuses(fixture);
        fixture[0x10] ^= 1;
        fixture[0] ^= 1;
        refuses(fixture);
        if (argc == 2) {
            std::ifstream file(argv[1], std::ios::binary);
            if (!file)
                throw Fault("Cannot open companion");
            std::vector<u8> data((std::istreambuf_iterator<char>(file)), {});
            const auto result = inspect_g1a(data);
            if (result.name != name || result.version != version ||
                !std::ranges::any_of(result.icon, [](u8 b) { return b != 0; }))
                throw Fault("Companion metadata or menu icon mismatch");
            std::cout << "Actual E98Dump G1A name, version and icon verified\n";
        }
        std::cout << "G1A parser tests passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
