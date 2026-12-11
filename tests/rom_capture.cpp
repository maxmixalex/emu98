#include "emu98/rom_capture.hpp"
#include "emu98/usb_rom_capture.hpp"
#include "emu98/bfile.hpp"
#include "emu98/machine.hpp"
#include "emu98/session.hpp"
#include "../tools/rom-dumper/native_wire.h"

#include <fstream>

#include <iostream>
#include <string_view>

using namespace emu98;
namespace {
void require(bool condition, const char* message) {
    if (!condition)
        throw Fault(message);
}
template <class F> void refuse(F action) {
    try {
        action();
    } catch (const Fault&) {
        return;
    }
    throw Fault("Expected malformed input rejection");
}
void put(std::vector<u8>& image, std::size_t at, unsigned bytes, u32 value) {
    for (unsigned i = 0; i < bytes; ++i)
        image[at + i] = u8(value >> (8 * (bytes - i - 1)));
}
struct CaptureFixture {
    std::span<const u8> source;
    std::vector<u8> output;
    std::size_t offset = 0, fail_read_at = E98_FLASH_SIZE, fail_write_at = E98_CAPTURE_SIZE;
};
int read_chunk(void* context, u32 offset, u8* bytes, std::size_t count) {
    auto& fixture = *static_cast<CaptureFixture*>(context);
    if (offset != fixture.offset || count != E98_CHUNK_SIZE || offset >= fixture.fail_read_at ||
        offset > fixture.source.size() || count > fixture.source.size() - offset)
        return -1;
    std::ranges::copy(fixture.source.subspan(offset, count), bytes);
    fixture.offset += count;
    return 0;
}
int write_chunk(void* context, const void* bytes, std::size_t count) {
    auto& fixture = *static_cast<CaptureFixture*>(context);
    if (fixture.output.size() >= fixture.fail_write_at)
        return -1;
    const auto* data = static_cast<const u8*>(bytes);
    fixture.output.insert(fixture.output.end(), data, data + count);
    return 0;
}
void sender_round_trip(std::span<const u8> rom) {
    std::array<u8, E98_CHUNK_SIZE> buffer{};
    CaptureFixture fixture{rom, {}};
    require(e98_capture_stream(&fixture, read_chunk, write_chunk, buffer.data()) == 0 &&
                fixture.offset == E98_FLASH_SIZE && fixture.output.size() == E98_CAPTURE_SIZE,
            "Calculator sender streams exactly 4 MiB plus framing");
    const auto decoded = decode_rom_capture(fixture.output);
    require(decoded.checksummed && std::ranges::equal(decoded.image, rom),
            "Actual calculator sender round-trips through host decoder");
    fixture = CaptureFixture{rom, {}};
    fixture.fail_read_at = E98_CHUNK_SIZE;
    require(e98_capture_stream(&fixture, read_chunk, write_chunk, buffer.data()) != 0 &&
                fixture.offset == E98_CHUNK_SIZE,
            "Read failure or cancellation stops streaming");
    refuse([&] { decode_rom_capture(fixture.output); });
    fixture = CaptureFixture{rom, {}};
    fixture.fail_write_at = 16 + E98_CHUNK_SIZE;
    require(e98_capture_stream(&fixture, read_chunk, write_chunk, buffer.data()) != 0 &&
                fixture.output.size() == fixture.fail_write_at,
            "Transport failure never produces a valid trailer");
    refuse([&] { decode_rom_capture(fixture.output); });
}
void usb_receiver_test(std::span<const u8> capture, std::span<const u8> rom) {
    std::vector<u8> packet(fxlink_header_bytes, 0);
    const auto word = [&](std::size_t offset, u32 value) {
        for (unsigned i = 0; i < 4; ++i)
            packet[offset + i] = u8(value >> (8 * i));
    };
    word(0, 0x100);
    word(4, u32(capture.size()));
    word(8, 2048);
    std::copy_n("emu98", 5, packet.begin() + 12);
    std::copy_n("rom", 3, packet.begin() + 28);
    packet.insert(packet.end(), capture.begin(), capture.end());
    UsbRomStream receiver;
    for (std::size_t offset = 0; offset < packet.size();) {
        const auto count = std::min<std::size_t>(offset < 64 ? 7 : 4096, packet.size() - offset);
        receiver.append(std::span(packet).subspan(offset, count));
        offset += count;
    }
    require(receiver.complete() && receiver.received() == capture.size() &&
                std::ranges::equal(receiver.finish().image, rom),
            "Fragmented USB header and payload reconstruct exact ROM");
    UsbRomStream truncated;
    truncated.append(std::span(packet).first(packet.size() - 1));
    refuse([&] { truncated.finish(); });
    const std::array<u8, 2> extra{0, 0};
    refuse([&] { truncated.append(extra); });
    UsbRomStream corrupt;
    packet.back() ^= 1;
    corrupt.append(packet);
    refuse([&] { corrupt.finish(); });
    packet[12] = 'x';
    UsbRomStream wrong_type;
    refuse([&] { wrong_type.append(packet); });
    packet[12] = 'e';
    packet[4] ^= 1;
    UsbRomStream wrong_size;
    refuse([&] { wrong_size.append(packet); });
}
void native_receiver_test(std::span<const u8> capture, std::span<const u8> rom) {
    std::array<u8, E98_NATIVE_HEADER_SIZE> header{};
    e98_native_header(header.data());
    std::vector<u8> wire(header.begin(), header.end());
    wire.insert(wire.end(), capture.begin(), capture.end());
    const auto check = [&](std::vector<u8> data, bool success, std::size_t expected_acks) {
        std::size_t cursor = 7, acks = 0, progress = 0;
        const auto run = [&] {
            return receive_native_rom(
                std::span(data).first(cursor),
                [&](std::size_t limit) {
                    const auto end =
                        (std::min)(data.size(), cursor + (std::min)(limit, std::size_t(37)));
                    const std::vector<u8> part(data.begin() + cursor, data.begin() + end);
                    cursor = end;
                    return part;
                },
                [&] { ++acks; }, [&](std::size_t received) { progress = received; });
        };
        if (success) {
            const auto decoded = run();
            require(decoded.checksummed && std::ranges::equal(decoded.image, rom) &&
                        progress == E98_CAPTURE_SIZE,
                    "Native fragmented capture mismatch");
        } else
            refuse(run);
        require(acks == expected_acks, "Native receiver acknowledged an invalid or missing frame");
    };
    constexpr auto all_acks = E98_FLASH_SIZE / E98_CHUNK_SIZE + 3;
    check(wire, true, all_acks);
    auto damaged = wire;
    damaged.back() ^= 1;
    check(damaged, false, all_acks - 1);
    damaged = wire;
    damaged.pop_back();
    check(damaged, false, all_acks - 1);
    damaged = wire;
    damaged[E98_NATIVE_HEADER_SIZE] ^= 1;
    check(damaged, false, 1);
    damaged = wire;
    damaged[8] ^= 1;
    check(damaged, false, 0);
}
void synthetic() {
    std::vector<u8> rom(gii_sh4a.flash_bytes, 0xff);
    std::copy_n("CASIOWIN", 8, rom.begin() + gii_sh4a.signature_offset);
    // Same dispatcher shape but a relocated literal and table; no known ROM data.
    constexpr u32 table = 0x80123400, target = 0x80010100;
    put(rom, 0x10070, 2, 0xd203);
    put(rom, 0x10072, 2, 0x4008);
    put(rom, 0x10074, 2, 0x002e);
    put(rom, 0x10076, 2, 0x402b);
    put(rom, 0x10078, 2, 0x0009);
    put(rom, 0x10080, 4, table);
    put(rom, target - 0x80000000, 2, 0x000b);
    for (const auto id : {0xacd, 0xacc, 0x42c, 0x42d, 0x434, 0x435, 0x42f, 0x432})
        put(rom, table - 0x80000000 + 4 * id, 4, target);
    const auto abi = inspect_bfile_abi(rom);
    require(!abi.verified_firmware && abi.table == table && abi.targets.size() == 8,
            "Structural parsing follows the actual PC-relative table literal");
    const std::array<StorageFile, 1> files{{{"TEST.G1L", {1, 2}}}};
    refuse([&] { Machine::stage_files_bfile(rom, files); });
    sender_round_trip(rom);
    auto incomplete = rom;
    // Even when a truncated framed file happens to have a raw-ROM signature,
    // its framing magic must prevent it from being accepted as a raw dump.
    std::copy_n("E98ROM1\0", 8, incomplete.begin());
    refuse([&] { decode_rom_capture(incomplete); });
    const auto raw = decode_rom_capture(rom);
    require(!raw.checksummed && raw.image == rom, "Raw ROM import preserves bytes");
    auto altered = rom;
    put(altered, 0x10080, 4, 0x8024fffc);
    refuse([&] { inspect_bfile_abi(altered); });
    put(altered, 0x10080, 4, table);
    put(altered, table - 0x80000000 + 4 * 0x42c, 4, 0x88000000);
    refuse([&] { inspect_bfile_abi(altered); });
    altered = rom;
    put(altered, 0x10072, 2, 0x0009);
    refuse([&] { inspect_bfile_abi(altered); });
    std::vector<u8> captured(rom.size() + capture_overhead);
    std::copy_n("E98ROM1\0", 8, captured.begin());
    put(captured, 8, 4, 0x80000000);
    put(captured, 12, 4, u32(rom.size()));
    std::ranges::copy(rom, captured.begin() + 16);
    // Independent expected CRC calculated using zlib for this synthetic fixture.
    put(captured, captured.size() - 4, 4, 0xaa86c054u);
    const auto decoded = decode_rom_capture(captured);
    require(decoded.checksummed && decoded.image == rom,
            "Checksummed capture recovers exact image");
    usb_receiver_test(captured, rom);
    native_receiver_test(captured, rom);
    captured[16 + 0x300000] ^= 1;
    refuse([&] { decode_rom_capture(captured); });
    captured[16 + 0x300000] ^= 1;
    put(captured, 8, 4, 0xa0000000);
    refuse([&] { decode_rom_capture(captured); });
    put(captured, 8, 4, 0x80000000);
    captured.pop_back();
    refuse([&] { decode_rom_capture(captured); });
}
void native(const char* path) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    require(file && file.tellg() == gii_sh4a.flash_bytes, "Expected full private ROM");
    std::vector<u8> rom(gii_sh4a.flash_bytes);
    file.seekg(0);
    require(bool(file.read(reinterpret_cast<char*>(rom.data()), rom.size())), "Read private ROM");
    const auto abi = inspect_bfile_abi(rom);
    require(abi.verified_firmware, "Verified native dispatcher required");
    const std::array<StorageFile, 2> files{
        {{"E98BF.G1L", std::vector<u8>(777, 0x5a)}, {"E98BF.G1N", std::vector<u8>(1024, 0xa5)}}};
    const auto staged = Machine::stage_files_bfile(rom, files);
    require(std::equal(rom.begin(), rom.begin() + 0x250000, staged.begin()),
            "Bootcode and OS unchanged");
    Session reader(std::make_unique<Machine>(staged));
    for (const auto& f : files)
        require(reader.export_storage(f.name) == f.data, "Native Bfile cold readback");
    refuse([&] { Machine::stage_files_bfile(staged, files); });
    file.seekg(0);
    std::vector<u8> after(rom.size());
    require(bool(file.read(reinterpret_cast<char*>(after.data()), after.size())) && after == rom,
            "Original ROM unchanged");
    std::cout << "Native Bfile staging and duplicate rejection passed\n";
}
} // namespace
int main(int argc, char** argv) {
    try {
        synthetic();
        if (argc == 2)
            native(argv[1]);
        std::cout << "ROM capture and relocatable syscall dispatcher validation passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
