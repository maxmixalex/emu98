#include "emu98/nor.hpp"
#include "emu98/types.hpp"
#include <algorithm>
#include <array>
#include <iostream>
#include <utility>

using namespace emu98;
namespace {
void check(bool value, const char* message) {
    if (!value)
        throw Fault(message);
}
template <class F> void fails(F f) {
    try {
        f();
    } catch (const Fault&) {
        return;
    }
    throw Fault("expected NOR geometry fault");
}
NorProfile fixture(u32 capacity, bool mixed, bool bottom) {
    NorIdentification id;
    id.source = "synthetic geometry fixture (not a board capture)";
    id.cfi.resize(mixed ? 37 : 33);
    auto set = [&](unsigned word, u8 value) { id.cfi.at(word - 0x10) = value; };
    set(0x10, 'Q');
    set(0x11, 'R');
    set(0x12, 'Y');
    set(0x13, 2);
    set(0x27, capacity == 0x400000 ? 22 : 23);
    set(0x28, 2);
    set(0x2c, mixed ? 2 : 1);
    const auto region = [&](unsigned word, u32 count, u32 bytes) {
        set(word, u8(count - 1));
        set(word + 1, u8((count - 1) >> 8));
        set(word + 2, u8(bytes >> 8));
        set(word + 3, u8(bytes >> 16));
    };
    const u32 large = capacity / 0x10000 - (mixed ? 1u : 0u);
    if (mixed && bottom) {
        region(0x2d, 8, 0x2000);
        region(0x31, large, 0x10000);
    } else {
        region(0x2d, large, 0x10000);
        if (mixed)
            region(0x31, 8, 0x2000);
    }
    id.autoselect = {{0u, u16{1}}, {1u, u16{0x1234}}};
    NorProfile result;
    result.identification = std::move(id);
    return result;
}
void erase_sector(TimedNor& nor, std::span<u8> bytes, u32 address, u64 now) {
    for (const auto& [offset, command] : std::array<std::pair<u32, u32>, 6>{{{0xaaa, 0xaa},
                                                                             {0x554, 0x55},
                                                                             {0xaaa, 0x80},
                                                                             {0xaaa, 0xaa},
                                                                             {0x554, 0x55},
                                                                             {address, 0x30}}})
        nor.write(bytes, offset, 2, command, now);
}
void geometry(u32 capacity, bool mixed, bool bottom) {
    const auto config = fixture(capacity, mixed, bottom);
    TimedNor nor(config, capacity);
    std::vector<u8> flash(capacity, 0);
    nor.write(flash, 0xaa, 2, 0x98, 0);
    check(nor.read(flash, 0x4e, 2, 0) == (capacity == 0x400000 ? 22u : 23u), "CFI size exponent");
    nor.write(flash, 0, 2, 0xf0, 0);
    u64 now = 0;
    for (u32 base = 0; base < capacity;) {
        const bool small = mixed && (bottom ? base < 0x10000 : base >= capacity - 0x10000);
        const u32 size = small ? 0x2000 : 0x10000;
        // Last word of each sector must select that sector and no neighbor.
        erase_sector(nor, flash, base + size - 2, now);
        check(nor.status(now).offset == base && flash[base] == 0, "erase selected sector");
        now += config.erase_cycles;
        nor.advance(flash, now);
        check(flash[base] == 0xff && flash[base + size - 1] == 0xff &&
                  (base + size == capacity || flash[base + size] == 0),
              "erase geometry boundary");
        base += size;
    }
    check(std::ranges::all_of(flash, [](u8 byte) { return byte == 0xff; }),
          "complete sector coverage");
    fails([&] { (void)nor.read(flash, capacity, 2, now); });
    fails([&] { nor.advance(std::span<u8>(flash).first(capacity / 2), now); });
}
} // namespace
int main() {
    try {
        for (u32 capacity : {0x400000u, 0x800000u}) {
            geometry(capacity, false, false);
            geometry(capacity, true, true);
            geometry(capacity, true, false);
        }
        fails([] { TimedNor nor({}, 0x800000); });
        fails([] { TimedNor nor(fixture(0x800000, true, true), 0x400000); });
        fails([] { TimedNor nor(fixture(0x400000, true, true), 0x800000); });
        auto gl = fixture(0x800000, true, true);
        gl.use_gl064s_timings(59000000);
        check(gl.write_time(1) == 8850 && gl.write_time(16) == 11800 &&
                  gl.write_time(24) == 12390 && gl.write_time(32) == 12980 &&
                  gl.write_time(64) == 17700 && gl.write_time(128) == 23600,
              "GL064S word and buffered program times");
        check(gl.erase_time(8192) == 13865000 && gl.erase_time(65536) == 17700000,
              "GL064S parameter and main sector timing");
        fails([&] { (void)gl.write_time(129); });
        auto invalid = fixture(0x800000, true, true);
        invalid.identification->cfi.at(0x31 - 0x10) = 127;
        fails([&] { TimedNor nor(invalid, 0x800000); });
        std::cout << "Timed NOR geometry: six 4/8 MiB layouts passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
