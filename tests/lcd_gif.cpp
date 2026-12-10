#include "lcd_gif.hpp"

#include <fstream>
#include <iostream>
#include <string>

using namespace emu98;
using emu98::desktop::LcdGif;
int main(int argc, char** argv) {
    try {
        if (argc != 2 && argc != 3)
            throw Fault("Output filename required");
        LcdGif gif(argc == 3 ? unsigned(std::stoul(argv[2])) : 1u);
        std::array<u8, 1024> lcd{};
        lcd[0] = 0x81;
        lcd.back() = 0x01;
        gif.append(lcd, 0x123456, 0xfedcba, 10);
        gif.append(lcd, 0x123456, 0xfedcba, 20);
        lcd[0] = 0x42;
        gif.append(lcd, 0x000000, 0x98d2ff, 5);
        const auto bytes = gif.finish();
        std::ofstream file(argv[1], std::ios::binary);
        file.write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
        if (!file)
            throw Fault("GIF write failed");
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
