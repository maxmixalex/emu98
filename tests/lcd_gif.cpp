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
        const auto capacity = gif.remaining_frames();
        std::array<u8, 1024> lcd{};
        lcd[0] = 0x81;
        lcd.back() = 0x01;
        gif.append(lcd, 0x123456, 0xfedcba, 10);
        gif.append(lcd, 0x123456, 0xfedcba, 20);
        lcd[0] = 0x42;
        gif.append(lcd, 0x000000, 0x98d2ff, 5);
        const auto bytes = gif.finish();
        if (gif.frames() != 2 || gif.remaining_frames() != capacity - 2 ||
            gif.size() != bytes.size())
            throw Fault("GIF capacity must count only distinct encoded frames");
        LcdGif large(4);
        const auto start = large.size();
        const auto limit = large.remaining_frames();
        large.append(lcd, 0, 0xffffff, 10);
        if ((LcdGif::byte_limit - start) / (large.size() - start) != limit ||
            large.remaining_frames() != limit - 1)
            throw Fault("GIF byte budget excludes block headers or trailer");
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
