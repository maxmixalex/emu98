#include "emu98/classpad_bw.hpp"
#include "../core/classpad_volume.hpp"

#include <algorithm>
#include <iostream>
#include <map>
#include <set>

using namespace emu98;
using namespace emu98::classpad_bw;
namespace {
void require(bool ok, const char* message) {
    if (!ok)
        throw Fault(message);
}
template <class F> void rejects(F operation, const char* message) {
    try {
        operation();
    } catch (const Fault&) {
        return;
    }
    throw Fault(message);
}
void volume_test() {
    using Volume = emu98::classpad_bw::detail::FlashVolume;
    using Block = Volume::Block;
    std::vector<Block> disk(512, Block(512));
    auto put16 = [](Block& b, unsigned at, unsigned n) {
        b[at] = u8(n);
        b[at + 1] = u8(n >> 8);
    };
    auto& mbr = disk[0];
    auto& boot = disk[1];
    put16(mbr, 510, 0xaa55);
    put16(boot, 510, 0xaa55);
    mbr[450] = 1;
    put16(mbr, 454, 1);
    put16(mbr, 458, 511);
    put16(boot, 11, 512);
    boot[13] = 1;
    put16(boot, 14, 1);
    boot[16] = 2;
    put16(boot, 17, 32);
    put16(boot, 19, 511);
    boot[21] = 248;
    put16(boot, 22, 2);
    auto& fat = disk[2];
    fat[0] = 248;
    fat[1] = fat[2] = fat[3] = 255;
    fat[4] = 15;
    disk[4] = fat;
    std::copy_n("AUTOIM~1   ", 11, disk[6].begin());
    disk[6][11] = 16;
    disk[6][26] = 2;
    unsigned writes = 0;
    auto open = [&] {
        return Volume(
            u32(disk.size()), [&](u32 lba) { return disk.at(lba); },
            [&](u32 lba, const Block& b) {
                disk.at(lba) = b;
                ++writes;
            });
    };
    require(open().list("").entries.front().folder, "USB Flash subdirectory");
    const auto saved = disk[6];
    auto& root = disk[6];
    std::copy_n(saved.begin(), 32, root.begin() + 32);
    std::fill_n(root.begin(), 32, u8{});
    root[0] = 0x41;
    root[11] = 15;
    root[13] = 0x72;
    constexpr std::array<unsigned, 10> positions{1, 3, 5, 7, 9, 14, 16, 18, 20, 22};
    for (unsigned i = 0; i < positions.size(); ++i)
        root[positions[i]] = u8("AutoImport"[i]);
    require(open().list("").entries.front().display_name == u"AutoImport" &&
                open().list("autoimport").entries.empty(),
            "USB Flash long name");
    ++root[13];
    rejects([&] { open().list("autoimport"); }, "USB Flash invalid long name checksum");
    root = saved;
    Volume dropped(
        u32(disk.size()), [&](u32 index) { return disk.at(index); }, [](u32, const Block&) {});
    const std::array<StorageFile, 1> probe{{{"TEST", {42}}}};
    rejects([&] { dropped.put(probe, ""); }, "USB Flash dropped write");
    require(root == saved, "USB Flash readback precedes directory publication");
    std::vector<StorageFile> files{{"Hello.Txt", {1, 2, 3}}, {"CROSS.BIN", Block(341 * 512 + 3)}};
    for (unsigned i = 0; i < files.back().data.size(); ++i)
        files.back().data[i] = u8(i * 13);
    const auto before = open().list("").free_bytes;
    const auto after = open().put(files, "/");
    require(before - after.free_bytes == 343 * 512 && disk[2] == disk[4] && disk[3] == disk[5],
            "USB Flash FAT12 boundary and allocation");
    require(open().get("/cross.bin") == files.back().data, "USB Flash multi-sector FAT chain");
    open().put(std::span(files).first(1), "autoim~1");
    require(open().get("autoim~1/HELLO.txt") == files[0].data, "USB Flash nested path");
    const auto previous = writes;
    files[0].name = "NEW.TXT";
    rejects([&] { open().put(files, ""); }, "USB Flash overwrite");
    rejects([&] { open().put(files, "../"); }, "USB Flash invalid destination");
    files[1].name = "TOO_BIG.BIN";
    rejects([&] { open().put(files, ""); }, "USB Flash space refusal");
    files[1].name = "new.txt";
    rejects([&] { open().put(files, ""); }, "USB Flash batch collision");
    disk[4][1] = 0;
    rejects([&] { open(); }, "USB Flash split FAT");
    disk[4] = disk[2];
    disk[6][32 + 26] = 2;
    rejects([&] { open().put(std::span(files).first(1), ""); }, "USB Flash cross-link");
    disk[6][32 + 26] = 3;
    put16(disk[2], 4, 0x003f);
    disk[4] = disk[2];
    rejects([&] { open().get("HELLO.TXT"); }, "USB Flash FAT loop");
    require(writes == previous, "USB Flash preflight wrote media");
}
void color_volume_test() {
    using Volume = emu98::classpad_bw::detail::FlashVolume;
    using Block = Volume::Block;
    std::map<u32, Block> blocks;
    auto sector = [&](u32 lba) -> Block& { return blocks.try_emplace(lba, 512).first->second; };
    const auto put = [](Block& b, unsigned pos, unsigned value) {
        b[pos] = u8(value);
        b[pos + 1] = u8(value >> 8);
    };
    auto& mbr = sector(0);
    auto& b = sector(29);
    std::copy_n("Fugue FAT File System", 21, mbr.begin() + 32);
    mbr[450] = 0x0e;
    put(mbr, 454, 29);
    put(mbr, 458, 49503);
    put(mbr, 510, 0xaa55);
    put(b, 11, 512);
    b[13] = 8;
    put(b, 14, 1);
    b[16] = 2;
    put(b, 17, 512);
    put(b, 19, 49503);
    b[21] = 248;
    put(b, 22, 25);
    put(b, 510, 0xaa55);
    std::copy_n("FAT16   ", 8, b.begin() + 54);
    auto& fat = sector(30);
    put(fat, 0, 0xfff8);
    put(fat, 2, 0xffff);
    sector(55) = fat;
    auto open = [&] {
        return Volume(
            49532, [&](u32 lba) { return sector(lba); },
            [&](u32 lba, const Block& data) { sector(lba) = data; });
    };
    std::array<StorageFile, 1> batch{{{"HELLO.TXT", Block(5001, 0x2a)}}};
    const auto free = open().list("").free_bytes;
    open().put(batch, "");
    require(open().get("hello.txt") == batch[0].data && open().list("").free_bytes == free - 8192 &&
                fat == sector(55) && fat[4] == 3 && fat[5] == 0 && fat[6] == 255 && fat[7] == 255,
            "USB Flash FAT16 allocation and mirrors");
    put(fat, 6, 2);
    sector(55) = fat;
    rejects([&] { open().get("hello.txt"); }, "USB Flash FAT16 loop");
    put(b, 22, 2);
    rejects([&] { open(); }, "USB Flash FAT16 short table");
}
void frame_test() {
    Frame frame;
    frame.set_pixel(0, 0, true);
    frame.set_pixel(159, 239, true);
    frame.set_pixel(8, 0, true);
    require(frame.bytes.front() == 0x80 && frame.bytes[1] == 0x80 && frame.bytes.back() == 1 &&
                !frame.pixel(1, 0),
            "canonical framebuffer order");
    frame.set_pixel(0, 0, false);
    require(!frame.pixel(0, 0), "clear pixel");
    rejects([&] { frame.set_pixel(160, 0, true); }, "out of range pixel accepted");
    std::vector<u8> rows(24 * lcd_height);
    rows[0] = 1;
    rows[239 * 24 + 19] = 128;
    auto decoded = Frame::from_rows(rows, 24, true);
    require(decoded.pixel(0, 0) && decoded.pixel(159, 239) && !decoded.pixel(1, 0),
            "padded, reversed guest rows");
    auto inverted = Frame::from_rows(rows, 24, true, true);
    require(!inverted.pixel(0, 0) && inverted.pixel(1, 0), "inverted guest rows");
    rejects([&] { (void)Frame::from_rows(rows, 19); }, "short stride accepted");
    rejects([&] { (void)Frame::from_rows(std::span<const u8>(rows).first(30), 24); },
            "truncated framebuffer accepted");
}
void pen_test() {
    Digitizer pen, other;
    // Synthetic host geometry including an extra icon strip below the LCD.
    constexpr PanelRect panel{10, 20, 320, 540};
    require(!pen.press(panel, 9, 20) && !pen.move(panel, 100, 100), "outside/hover press");
    require(pen.press(panel, 10, 20) && pen.state().down && pen.state().x == 0 &&
                pen.state().y == 0,
            "top left contact");
    require(pen.sample(false, 10) == 0 && pen.sample(false, 10, true) == 1023, "ADC endpoints");
    require(!pen.press(panel, 20, 30) && !pen.move(panel, 10, 20), "duplicate contact");
    require(pen.move(panel, 329, 559) && pen.state().x == 65535 && pen.state().y == 65535,
            "icon strip and far corner");
    require(pen.sample(true, 12) == 4095 && !other.state().down, "ADC and instance isolation");
    require(pen.release(panel, 10000, -10000) && !pen.state().down && pen.state().x == 65535 &&
                pen.state().y == 0 && !pen.sample(true, 10),
            "release outside panel");
    require(pen.state().generation == 3 && !pen.release(panel, 10, 20), "ordered events");
    require(pen.contact(32768, 32768, true) && pen.sample(false, 10) == 512,
            "normalized headless input");
    require(pen.release({0, 0, 0, 0}, 0, 0) && !pen.state().down && pen.state().x == 32768,
            "lost capture");
    rejects([&] { (void)pen.sample(false, 17); }, "invalid ADC width");
    rejects([&] { (void)pen.press({0, 0, 1, 1}, 0, 0); }, "invalid panel");
}
void probe_test() {
    // MOV #0x7f,R0; MOV.L literal,R1; MOV.B R0,@R1; SLEEP.
    // MOV.L at 2 uses aligned (PC+4) + 4 = 8.
    constexpr std::array<u8, 12> code{0xe0, 0x7f, 0xd1, 0x01, 0x21, 0x00,
                                      0x00, 0x1b, 0xa8, 0x00, 0x00, 0x00};
    constexpr Map map{0, 0xa0000000, 0x08000000, 8192, 0xa8002000, false, {}};
    std::set<std::string_view> ids;
    for (const auto& info : models()) {
        ids.insert(info.id);
        require(model_info(info.id).model == info.model, "model lookup");
        Probe probe(info.model, code, map);
        require(probe.cpu().r[15] == 0xa8002000, "explicit stack");
        require(probe.run(2).stop == Stop::budget, "budget");
        const auto end = probe.run(10);
        require(end.stop == Stop::sleep && end.executed == 2 && probe.cpu().cycles == 4,
                "shared CPU native instruction execution");
        require(probe.capture(0x88000000).bytes.front() == 0x7f, "guest write and RAM alias");
        require(probe.run(2).executed == 0, "sleep is not execution");
        Probe isolated(info.model, code, map);
        require(isolated.capture(0x08000000).bytes.front() == 0, "independent RAM");
    }
    require(ids.size() == 7, "seven distinct ClassPad identities");
    rejects([&] { (void)model_info("classpad-400"); }, "unrelated model admitted");
    rejects([&] { Probe bad(Model::cp300, code, {0, 0xa0000000, 0, 8192, {}, false, {}}); },
            "overlapping regions");
    rejects(
        [&] { Probe bad(Model::cp300, code, {0, 0xa0000001, 0x08000000, 8192, {}, false, {}}); },
        "unaligned entry");
    // MOV.L literal,R1; MOV.L @R1,R0; literal at 4 = 0xffe00000.
    constexpr std::array<u8, 8> unknown{0xd1, 0x00, 0x60, 0x12, 0xff, 0xe0, 0x00, 0x00};
    Probe stopped(Model::cp300, unknown, map);
    const auto fault = stopped.run(9);
    require(fault.stop == Stop::bus && fault.executed == 1 && fault.instruction_pc == 0xa0000002 &&
                fault.bus && fault.bus->access == Access::read &&
                fault.bus->address == 0xffe00000 && fault.bus->width == 4,
            "first unknown MMIO diagnostic");
    require(stopped.run(9).executed == 0, "faulted instruction is never silently retried");
    constexpr std::array<u8, 8> rom_write{0xd1, 0x00, 0x21, 0x00, 0xa0, 0x00, 0x00, 0x00};
    Probe immutable(Model::cp330_plus, rom_write, map);
    const auto denied = immutable.run(9);
    require(denied.bus && denied.bus->access == Access::write &&
                denied.bus->reason == "ROM is read-only",
            "guest ROM write must stop");
}
void reset_hardware_test() {
    constexpr std::array<u8, 12> code{0xe0, 0x42, 0xd1, 0x01, 0x21, 0x02,
                                      0x00, 0x1b, 0xfe, 0xc1, 0x00, 0x00};
    constexpr Map map{0, 0xa0000000, 0x08000000, 8192, {}, true, {}};
    Probe probe(Model::cp330_plus, code, map);
    require(probe.run(10).stop == Stop::sleep, "BSC configuration write from guest");
    require(probe.read(0xfec10000, 4) == 0x42, "BSC readback");
    probe.write(0xff00001c, 4, 0x80b);
    require(probe.read(0xff00001c, 4) == 3, "CCR invalidation bits self-clear");
    probe.write(0xfd800ffc, 4, 0x11223344);
    require(probe.read(0xfd800ffd, 1) == 0x22 && probe.read(0xfd800ffe, 2) == 0x3344,
            "RS RAM big-endian access");
    // Drive strength is latched as a 16-bit PFC register, not GPIO data.
    probe.write(0xa4050186, 2, 0xabcd5555);
    probe.write(0xa4050190, 1, 0x123456a5);
    require(probe.read(0xa4050186, 2) == 0x5555 && probe.read(0xa4050190, 1) == 0xa5,
            "PFC configuration widths");
    rejects([&] { probe.write(0xa4050186, 4, 0); }, "unaligned/wrong PFC width");
    rejects([&] { probe.write(0xa40501f3, 1, 0); }, "unknown touch register not guessed");
    // RWDT uses keyed word writes and byte reads; it may remain disabled.
    probe.write(0xa4520004, 2, 0xa507);
    probe.write(0xa4520004, 2, 0x0001);
    probe.write(0xa4520000, 2, 0x5a3b);
    require(probe.read(0xa4520004, 1) == 7 && probe.read(0xa4520000, 1) == 0x3b,
            "keyed stopped watchdog");
    rejects([&] { probe.write(0xa4520004, 2, 0xa587); }, "active watchdog not fabricated");
    rejects([&] { probe.write(0xa4520004, 1, 0); }, "wrong watchdog width");
    Probe second(Model::cp330_plus, code, map);
    require(second.read(0xfd800ffc, 4) == 0, "RS RAM isolated per instance");
    rejects([&] { (void)second.read(0xa4050186, 2); }, "PFC reset not invented");
    rejects([&] { (void)second.read(0xfec10000, 4); }, "unknown register reset read");
    rejects([&] { second.write(0xfec10054, 4, 0); }, "unknown BSC register write");
    rejects([&] { second.write(0xfec10000, 2, 0); }, "wrong BSC access width");
    rejects([&] { Probe wrong(Model::cp330, code, map); }, "wrong SoC configuration");
    auto array_map = map;
    array_map.sh7305_reset = false;
    Probe strict(Model::cp330_plus, code, array_map);
    require(strict.run(10).stop == Stop::bus, "strict array-only probe remains available");
}
void reset_mmu_test() {
    // Guest LDTLB, MOV.L literal,R1, MOV.L @R1,R0, SLEEP.
    constexpr std::array<u8, 12> code{0x00, 0x38, 0xd1, 0x01, 0x60, 0x12,
                                      0x00, 0x1b, 0x01, 0x00, 0x00, 0x00};
    constexpr Map map{0, 0xa0000000, 0x08000000, 8192, {}, true, {}};
    const auto configure = [](Probe& probe) {
        probe.write(0xff000000, 4, 0x01000000);
        probe.write(0xff000004, 4, 0x08000174);
        probe.write(0xff000034, 4, 0);
        probe.write(0xff000010, 4, 4);
        require(probe.read(0xff000010, 4) == 0 && !probe.translation_enabled(),
                "MMUCR invalidate command self-clears");
        probe.write(0x08000000, 4, 0x12345678);
        probe.write(0xff000010, 4, 1);
    };
    Probe probe(Model::cp330_plus, code, map);
    configure(probe);
    require(probe.run(10).stop == Stop::sleep && probe.cpu().r[0] == 0x12345678,
            "guest LDTLB and virtual read use shared SH4 MMU");
    probe.write(0x01000000, 4, 0x87654321);
    require(probe.read(0xa8000000, 4) == 0x87654321, "translated write and P2 alias");
    probe.write(0xff000010, 4, 5);
    bool missed = false;
    try {
        (void)probe.read(0x01000000, 4);
    } catch (const MmuFault& fault) {
        missed = fault.va == 0x01000000 && fault.code == 0x40;
    }
    require(missed, "MMU invalidation removes guest mapping");
    Probe missing(Model::cp330_plus, code, map);
    configure(missing);
    missing.write(0xff000004, 4, 0); // no valid entry
    const auto fault = missing.run(10);
    require(fault.stop == Stop::cpu_fault && fault.detail.find("VA=0x1000000") != std::string::npos,
            "unhandled guest MMU fault stops with virtual address");
    // Clear BL in privileged mode and read a VA with no translation.
    constexpr std::array<u8, 16> miss_code{0xd0, 1, 0x40, 0x0e, 0xd1, 1, 0x60, 0x12,
                                           0x40, 0, 0,    0,    1,    0, 4,    0x20};
    Probe dispatch(Model::cp330_plus, miss_code, map);
    configure(dispatch);
    dispatch.write(0xff000000, 4, 0x42);
    const auto result = dispatch.run(4);
    require(result.stop == Stop::budget && dispatch.cpu().exceptions == 1 &&
                dispatch.cpu().pc == 0x400 && dispatch.cpu().spc == 0xa0000006 &&
                dispatch.read(0xff00000c, 4) == 0x01000420 &&
                dispatch.read(0xff000000, 4) == 0x01000442 && dispatch.read(0xff000024, 4) == 0x40,
            "guest TLB miss dispatch preserves ASID, VA and PC");
}

void ram_entry_test() {
    // Execute original bytes from writable RAM, with a PC-relative literal
    // and a P2-aliased RAM store, then stop in SLEEP.
    constexpr std::array<u8, 12> code{0xe0, 0x7f, 0xd1, 0x01, 0x21, 0x00,
                                      0x00, 0x1b, 0xac, 0x00, 0x10, 0x00};
    constexpr Map map{0, 0x8c000000, 0x0c000000, 8192, 0x8c002000, false, 0x8c000000};
    for (const auto model : {Model::cp300, Model::cp300_plus, Model::cp330}) {
        Probe probe(model, code, map);
        require(probe.run(10).stop == Stop::sleep && probe.cpu().cycles == 4,
                "native RAM-entry execution");
        require(probe.read(0x8c001000, 1) == 0x7f, "RAM image writes share physical alias");
        rejects([&] { (void)probe.read(0, 2); }, "no fake flash at zero");
        rejects([&] { probe.initialize_ram(0x8c000000, code); }, "no reload after execution");
    }
    auto entry = map;
    entry.entry_sr = 0x400000f0;
    rejects([&] { Probe wrong(Model::cp300, code, entry); }, "SR without SH7291 init");
    entry.sh7291_init = true;
    Probe initialized(Model::cp300, code, entry);
    require(initialized.cpu().sr == 0x400000f0, "Explicit SH7291 handoff SR");
    // RAM calls actual caller-supplied ROM instructions, not a service shim.
    constexpr std::array<u8, 12> caller{0xd1, 0x01, 0x41, 0x0b, 0x00, 0x09,
                                        0x00, 0x1b, 0xa0, 0x00, 0x00, 0x00};
    constexpr std::array<u8, 6> boot{0xe0, 0x42, 0x00, 0x0b, 0x00, 0x09};
    Probe attached(Model::cp300, caller, map);
    rejects([&] { attached.attach_boot_rom(0x0c000000, boot); }, "Boot ROM overlaps RAM");
    attached.attach_boot_rom(0, boot);
    require(attached.run(10).stop == Stop::sleep && attached.cpu().r[0] == 0x42,
            "actual ROM subroutine returns into RAM caller");
    rejects([&] { attached.write(0xa0000000, 2, 0); }, "Boot ROM remains read-only");
    rejects([&] { attached.attach_boot_rom(0, boot); }, "Boot ROM cannot be replaced");
    auto bad = map;
    bad.entry += 0x1000;
    rejects([&] { Probe probe(Model::cp300, code, bad); }, "entry outside loaded image");
    bad = map;
    bad.ram_load = 0x8c001ff8;
    rejects([&] { Probe probe(Model::cp300, code, bad); }, "image exceeds RAM");
}
void sh7291_init_test() {
    constexpr std::array<u8, 16> code{0xd1, 0x02, 0x60, 0x11, 0xcb, 0x03, 0x21, 0x01,
                                      0x00, 0x1b, 0x00, 0x09, 0xa4, 0x00, 0x00, 0x16};
    constexpr Map map{0, 0xa0000000, 0x0c000000, 8192, {}, false, {}, true};
    Probe probe(Model::cp300, code, map);
    require(probe.read(0xa4fd0000, 4) == 16 && probe.read(0xa4fd0014, 4) == 0x36db0600 &&
                probe.read(0xa4fd0034, 4) == 0x500,
            "SH7291 BSC reset");
    probe.write(0xa4fd0014, 4, 0x224a0200);
    probe.write(0xa4fd0034, 4, 0xd41);
    require(probe.read(0xa4fd0014, 4) == 0x224a0200 && probe.read(0xa4fd0034, 4) == 0xd41,
            "SH7291 CS5A timing");
    probe.write(0xa4fd0018, 4, 0x2000);
    probe.write(0xa4fd0038, 4, 0xffffffff);
    require(probe.read(0xa4fd0038, 4) == 0x171fc3 && probe.read(0xa4fd0034, 4) == 0xd41,
            "SH7291 memory type controls independent wait fields");
    probe.write(0xa4fd5440, 4, 0x4002);
    probe.write(0xffffff88, 1, 0xc0);
    probe.write(0xa40a0000, 1, 0x97);
    require(probe.read(0xffffff88, 1) == 0xc0 && probe.read(0xa40a0000, 1) == 0x97,
            "SH7291 standby latches");
    probe.write(0xa40a0008, 2, 0x5a42);
    require(probe.read(0xa40a0008, 1) == 0xe0, "SH7291 invalid clock key");
    probe.write(0xa40a0008, 2, 0xa500);
    probe.write(0xa40a000c, 2, 0x5a55);
    require(probe.read(0xa40a0008, 1) == 0 && probe.read(0xa40a000c, 1) == 0x55,
            "SH7291 clock keys");
    rejects([&] { probe.write(0xa40a0008, 1, 0x42); }, "UCLKCR byte write");
    require(probe.sdram_mode_address_bits(3) == 0x440, "SH7291 SDMR3 command");
    rejects([&] { probe.read(0xa4fd0014, 2); }, "BSC short read");
    rejects([&] { probe.read(0xa4fd5440, 2); }, "SDMR3 read");
    require(probe.read(0xa4000016, 2) == 0, "IPRC reset");
    require(probe.run(10).stop == Stop::sleep && probe.read(0xa4000016, 2) == 3,
            "guest read-modify-write IPRC");
    require(probe.read(0xa4000018, 2) == 0, "IPRD independent");
    for (u32 address : {0xa4000004u, 0xa4000006u, 0xa4000008u}) {
        require(probe.read(address, 1) == 0, "IRR no pending sources");
        probe.write(address, 1, 0xff);
        require(probe.read(address, 1) == 0, "IRR write cannot set a request");
        probe.write(address, 1, 0);
        require(probe.read(address, 1) == 0, "IRR clear while idle");
        rejects([&] { (void)probe.read(address, 2); }, "IRR width");
    }
    rejects([&] { probe.write(0xa4000016, 1, 0); }, "IPR width");
    require(probe.read(0xa4000088, 2) == 0x40, "ADC control reset");
    Probe second(Model::cp330, code, map);
    require(second.read(0xa4000016, 2) == 0, "IPR isolated");
    rejects([&] { Probe wrong(Model::cp330_plus, code, map); }, "SH7291 model gate");
}
void sh7291_gpio_test() {
    // Guest reads PHCR, then reads PHDR through ordinary MOV instructions.
    constexpr std::array<u8, 20> code{0xd1, 0x02, 0x60, 0x11, 0xd2, 0x02, 0x63, 0x20, 0x00, 0x1b,
                                      0x00, 0x09, 0xa4, 0x00, 0x01, 0x0e, 0xa4, 0x00, 0x01, 0x2e};
    constexpr Map map{0, 0xa0000000, 0x0c000000, 8192, {}, false, {}, true};
    Probe probe(Model::cp330, code, map);
    require(probe.read(0xa400010e, 2) == 0x3c00 && probe.read(0xa4000118, 2) == 0x20aa,
            "reference GPIO reset values");
    probe.write(0xa4050148, 1, 0xff);
    probe.write(0xa405015c, 1, 0xff);
    require(probe.read(0xa4050148, 1) == 0xf1 && probe.read(0xa405015c, 1) == 3,
            "SH7291 secondary pin fields");
    probe.write(0xa4000136, 1, 0xff);
    require(probe.read(0xa4000136, 1) == 0x3f, "SC serial port latch");
    probe.write(0xa4000116, 2, 0xffff);
    probe.gpio_inputs('S', 0x3f, 0x10);
    require(probe.read(0xa4000116, 2) == 0xfff && probe.read(0xa4000136, 1) == 0x10, "SC input");
    probe.write(0xa400010e, 2, 0xffff);
    require(probe.read(0xa400010e, 2) == 0x3fff, "PHCR reserved bits");
    rejects([&] { (void)probe.read(0xa400012e, 1); }, "unknown floating pin not fabricated");
    probe.gpio_inputs('H', 0x7f, 0x02);
    require(probe.run(10).stop == Stop::sleep && probe.cpu().r[0] == 0x3fff &&
                probe.cpu().r[3] == 2,
            "guest GPIO input and mode register read");
    probe.write(0xa400010e, 2, 0x1555);
    probe.write(0xa400012e, 1, 0xff);
    require(probe.read(0xa400012e, 1) == 0x7f, "GPIO output latch and valid pin mask");
    probe.gpio_inputs('M', 0x0f, 0);
    probe.write(0xa4000118, 2, 0xffff);
    require(probe.read(0xa4000118, 2) == 0x33ff, "PMCR valid bits");
    rejects([&] { probe.gpio_inputs('M', 0x20, 0); }, "nonexistent pin");
    probe.write(0xa4000114, 2, 0x55);
    probe.write(0xa4000134, 1, 0xff);
    require(probe.read(0xa4000134, 1) == 0, "PLDR has no output latch");
    probe.write(0xa4000114, 2, 0xaa);
    probe.gpio_inputs('L', 0xf, 0xa);
    probe.connect_pen_detect('L', 0, true);
    require(probe.read(0xa4000134, 1) == 0xb, "pen-up GPIO level");
    probe.digitizer().contact(12000, 42000, true);
    require(probe.read(0xa4000134, 1) == 0xa, "pen-down GPIO level");
    probe.digitizer().cancel();
    require(probe.read(0xa4000134, 1) == 0xb, "pen release GPIO level");
    rejects([&] { probe.connect_pen_detect('L', 4, false); }, "invalid pen wiring");
    probe.write(0xffffff84, 2, 0x5a42);
    probe.write(0xffffff86, 2, 0xa503);
    probe.write(0xffffff86, 2, 0x0000);
    require(probe.read(0xffffff84, 2) == 0x42 && probe.read(0xffffff86, 2) == 3,
            "SH7291 keyed stopped watchdog");
    probe.write(0xffffff86, 2, 0xa580);
    require(probe.read(0xffffff86, 1) == 0x80, "WDT active mode");
    probe.write(0xffffff86, 2, 0xa500);
    require(probe.read(0xffffff80, 2) == 0x1003, "SH7291 FRQCR reset");
    probe.write(0xffffff80, 2, 0xffff);
    require(probe.read(0xffffff80, 2) == 0x1333, "SH7291 FRQCR mask");
    probe.write(0xa4000010, 2, 0xffff);
    require(probe.read(0xa4000010, 2) == 0xefff, "ICR1 mask");
    Probe other(Model::cp330, code, map);
    require(other.read(0xa400010e, 2) == 0x3c00, "GPIO isolated");
    rejects([&] { (void)other.read(0xa400010e, 1); }, "GPIO wrong access width");
}
void timed_sh7291_test() {
    constexpr std::array<u8, 4> loop{0xaf, 0xfe, 0x00, 0x09};
    constexpr Map map{0, 0xa0000000, 0x0c000000, 8192, {}, false, {}, true};
    Probe probe(Model::cp300, loop, map);
    probe.write(0xffffff84, 2, 0x5afe);
    probe.write(0xffffff86, 2, 0xa581); // interval /4
    require(probe.run(7).stop == Stop::budget && probe.read(0xffffff84, 1) == 0xff &&
                probe.read(0xffffff86, 1) == 0x81,
            "interval WDT count");
    require(probe.run(1).stop == Stop::budget && probe.read(0xffffff84, 1) == 0 &&
                probe.read(0xffffff86, 1) == 0x89,
            "interval WDT overflow");
    probe.write(0xffffff86, 2, 0xa581);
    require(probe.read(0xffffff86, 1) == 0x81, "WDT overflow W0C");
    probe.write(0xffffff86, 2, 0xa500);
    probe.connect_pen_axis(0, false, false, 1023);
    probe.connect_pen_axis(1, true, true, 0);
    probe.digitizer().contact(16384, 49151, true);
    probe.write(0xa4000088, 2, 0x2011); // scan channels 0..1, divider 4
    require(probe.run(127).stop == Stop::budget && probe.read(0xa4000088, 2) == 0x2011,
            "ADC has nonzero conversion latency");
    require(probe.run(129).stop == Stop::budget && probe.read(0xa4000088, 2) == 0x8011 &&
                probe.read(0xa4000080, 2) == (256 << 6) && probe.read(0xa4000082, 2) == (256 << 6),
            "10-bit left-aligned pen scan");
    probe.digitizer().cancel();
    probe.write(0xa4000088, 2, 0x2000);
    require(probe.run(128).stop == Stop::budget && probe.read(0xa4000080, 2) == (1023 << 6),
            "explicit open-circuit analog level");
    // Guest starts a conversion, polls ADF through MOV.W, and reads ADDRA.
    constexpr std::array<u8, 32> poll{0xd1, 0x05, 0x90, 0x07, 0x21, 0x01, 0x60, 0x11,
                                      0x40, 0x11, 0x89, 0xfc, 0xd2, 0x03, 0x63, 0x21,
                                      0x00, 0x1b, 0x00, 0x09, 0x20, 0x00, 0x00, 0x00,
                                      0xa4, 0x00, 0x00, 0x88, 0xa4, 0x00, 0x00, 0x80};
    Probe guest_adc(Model::cp300, poll, map);
    guest_adc.connect_pen_axis(0, false, false, 0);
    guest_adc.digitizer().contact(32768, 0, true);
    const auto outcome = guest_adc.run(1000);
    require(outcome.stop == Stop::sleep && guest_adc.cpu().r[3] == 0xffff8000,
            "guest polls real ADF and loads left-aligned 10-bit sample");
    Probe missing(Model::cp330, loop, map);
    missing.write(0xa4000088, 2, 0x2002);
    require(missing.run(128).stop == Stop::cpu_fault,
            "unconnected analog input does not invent a voltage");
    Probe wdt_reset(Model::cp330, loop, map);
    wdt_reset.write(0xffffff84, 2, 0x5aff);
    wdt_reset.write(0xffffff86, 2, 0xa5c0);
    require(wdt_reset.run(2).stop == Stop::cpu_fault,
            "watchdog reset request is not silently ignored");
}
void sh7305_gpio_reference_test() {
    constexpr std::array<u8, 4> code{0xaf, 0xfe, 0x00, 0x09};
    Map map{0, 0xa0000000, 0x08000000, 8192, {}, true, {}};
    Probe strict(Model::cp330_plus, code, map);
    rejects([&] { (void)strict.read(0xa405010a, 2); }, "PFC reference must be opted in");
    map.sh7724_pfc = true;
    Probe unseeded(Model::cp330_plus, code, map);
    rejects([&] { (void)unseeded.read(0xa4050195, 1); }, "SH7305 pull reset remains unknown");
    map.pull_seed = u8{0xff};
    map.rtc_hz = 1280;
    Probe probe(Model::cp330_plus, code, map);
    require(probe.read(0xa4050195, 1) == 0xff, "explicit pull reset");
    probe.write(0xa4050195, 1, 0xc1);
    require(probe.read(0xa4050195, 1) == 0xc1 && probe.read(0xa4050194, 1) == 0xff,
            "pull latches are independent");
    require(probe.read(0xa413fec0, 1) == 0, "RTC initial phase");
    require(probe.run(9).stop == Stop::budget && probe.read(0xa413fec0, 1) == 0,
            "RTC before carry");
    require(probe.run(1).stop == Stop::budget && probe.read(0xa413fec0, 1) == 1,
            "RTC carries at 128 Hz");
    probe.write(0xa413fec0, 1, 0xff);
    require(probe.read(0xa413fec0, 1) == 1, "RTC divider is read-only");
    require(probe.run(1270).stop == Stop::budget && probe.read(0xa413fec0, 1) == 0,
            "RTC divider wraps each second");
    require(probe.read(0xa405010a, 2) == 0xaaaa && probe.read(0xa405010c, 2) == 0x0555 &&
                probe.read(0xa405012a, 1) == 0xff,
            "neighboring SoC PFC reset and pull-up");
    require(probe.read(0xa4050128, 1) == 0xc0, "Port E reference pull-down");
    probe.write(0xa405010c, 2, 0xffff);
    require(probe.read(0xa405010c, 2) == 0x0fff, "Port G reserved bits");
    probe.write(0xa405010a, 2, 0x5555);
    probe.write(0xa405012a, 1, 0xab);
    require(probe.read(0xa405012a, 1) == 0xab, "Port F output");
    probe.write(0xa405010a, 2, 0xffff);
    rejects([&] { (void)probe.read(0xa405012a, 1); }, "floating reference input");
    probe.gpio_inputs('F', 0xff, 0x42);
    probe.connect_pen_detect('F', 0, false);
    require(probe.read(0xa405012a, 1) == 0x42, "released pen");
    probe.digitizer().contact(123, 456, true);
    require(probe.read(0xa405012a, 1) == 0x43, "guest can read contact");
    probe.digitizer().cancel();
    require(probe.read(0xa405012a, 1) == 0x42, "release");
    map.sh7305_reset = false;
    rejects([&] { Probe bad(Model::cp330, code, map); }, "reference SoC mode gate");
}
void sdram_command_test() {
    constexpr std::array<u8, 4> code{0xaf, 0xfe, 0x00, 0x09};
    constexpr Map map{0, 0xa0000000, 0x08000000, 8192, {}, true, {}};
    Probe probe(Model::cp330_plus, code, map);
    require(!probe.sdram_mode_address_bits(3), "no invented SDRAM mode");
    probe.write(0xfec15040, 2, 0xffff);
    require(probe.sdram_mode_address_bits(3) == 0x40, "MRS is address encoded");
    probe.write(0xfec14060, 2, 0);
    require(probe.sdram_mode_address_bits(2) == 0x60 && probe.sdram_mode_address_bits(3) == 0x40,
            "separate SDRAM chip selects");
    rejects([&] { (void)probe.read(0xfec15040, 2); }, "MRS is not readable RAM");
    rejects([&] { probe.write(0xfec15040, 4, 0); }, "wrong MRS width");
    rejects([&] { probe.write(0xfec15002, 2, 0); }, "unsupported MRS mode");
    probe.write(0xfec10048, 4, 0xa55a0008);
    probe.write(0xfec10048, 4, 0x0);
    require(probe.read(0xfec10048, 4) == 8, "refresh control key not latched");
    probe.write(0xfec10050, 4, 0xa55a007c);
    require(probe.read(0xfec10050, 4) == 0x7c, "refresh constant");
}
void diagnostic_clock_test() {
    constexpr std::array<u8, 4> code{0xaf, 0xfe, 0x00, 0x09};
    auto map = Map{0, 0xa0000000, 0x08000000, 8192, {}, true, {}};
    Probe strict(Model::cp330_plus, code, map);
    require(strict.read(0xff000024, 4) == 0, "SH4A power-on reset event");
    strict.write(0xff000024, 4, 0xffffffff);
    require(strict.read(0xff000024, 4) == 0xfff, "EXPEVT reserved bits");
    rejects([&] { (void)strict.read(0xa4150024, 4); }, "unknown PLL reset not invented");
    map.pll_seed = 0x5000;
    map.frq_seed = 0x0f011112;
    Probe probe(Model::cp330_plus, code, map);
    require(probe.read(0xa4150024, 4) == 0x5000 && probe.read(0xa4150060, 4) == 0 &&
                probe.read(0xa4150000, 4) == 0x0f011112,
            "explicit PLL seed");
    probe.write(0xa4150050, 4, 0x123);
    require(probe.read(0xa4150060, 4) == 1, "clock transition busy");
    require(probe.run(32).stop == Stop::budget && probe.read(0xa4150060, 4) == 0,
            "clock transition completes in diagnostic time");
    probe.write(0xa4150000, 4, 0x8f011112);
    require(probe.read(0xa4150000, 4) == 0x0f011112 && probe.read(0xa4150060, 4) == 1,
            "FRQCR kick self-clear");
}
Map plus_map() {
    Map m{0, 0xa0000000, 0x08000000, 8192, {}, true, {}};
    m.rtc_hz = 32768;
    m.pclk_hz = 32768;
    return m;
}
// BRA to self with NOP slot, one model cycle per iteration.
constexpr std::array<u8, 4> loop{0xaf, 0xfe, 0x00, 0x09};
void color_panel_test() {
    ColorPanel panel;
    const auto range = [&](unsigned command, unsigned start, unsigned end) {
        panel.write(false, u16(command));
        for (auto x : {start, end}) {
            panel.write(true, u16(x >> 8));
            panel.write(true, u16(x & 255));
        }
    };
    range(0x2a, 39, 41);
    range(0x2b, 0, 1);
    panel.write(false, 0x2c);
    for (const auto pixel : {0xffff, 0xf800, 0x07e0, 0xffff, 0x001f, 0})
        panel.write(true, u16(pixel));
    const auto rgb = panel.rgb();
    require(rgb.size() == 320 * 528 * 3 && rgb[0] == 255 && rgb[1] == 0 && rgb[4] == 255 &&
                rgb[962] == 255,
            "RGB565 window and left margin");
    panel.write(true, 0);
    panel.write(true, 0);
    require(panel.pixels()[0] == 0 && panel.writes() == 8, "window wrap");
    panel.write(false, 0xc1);
    panel.write(true, 31);
    panel.write(false, 0xc1);
    require(panel.read() == 0 && panel.read() == 31, "LCD register dummy read");
    panel.write(false, 0xda);
    require(panel.read() == 0 && panel.read() == 0, "ClassPad II LCD ID1");
    rejects([&] { range(0x2b, 0, 640); }, "color bounds");
    auto map = plus_map();
    map.sh7724_pfc = true;
    map.pll_seed = 0x5000;
    map.frq_seed = 0;
    map.pull_seed = u8{0};
    for (const auto model : {Model::cp400, Model::cg500, Model::cp400e}) {
        Probe board(model, loop, map);
        board.write(0xa405011c, 2, 0x100);
        board.write(0xa405013c, 1, 0);
        board.write(0xb4000000, 2, 0x2c);
        board.write(0xa405013c, 1, 16);
        for (u32 i = 0; i < 16; ++i)
            board.write(0x88000000 + i * 2, 2, i + 1);
        board.write(0xfe008020, 4, 0x08000000);
        board.write(0xfe008024, 4, 0x14000000);
        board.write(0xfe008028, 4, 3);
        board.write(0xfe00802c, 4, 0x100403);
        require(board.panel_writes() == 0, "LCD DMA gated");
        board.write(0xfe008060, 2, 1);
        require(board.read(0xfe008028, 4) == 0 && (board.read(0xfe00802c, 4) & 2) &&
                    board.panel_writes() == 48 && board.color_panel().pixels()[0] == 9,
                "LCD DMA repeated source");
        board.write(0xa4470004, 1, 0x94);
        require((board.read(0xa4470008, 1) & 0x11) == 0x11, "IIC0 START");
        board.write(0xa4470000, 1, 0xfe);
        require(board.read(0xa4470008, 1) & 4, "absent IIC0 slave");
        board.write(0xa4470004, 1, 0x80);
        require((board.read(0xa4470008, 1) & 0xd0) == 0xc0, "idle IIC0 bus");
        rejects([&] { (void)board.panel_frame(); }, "color as monochrome");
    }
    ColorIic bus;
    u64 tick = 0;
    const auto send = [&](u8 value) {
        bus.write(0, value, tick);
        bus.write(2, 0, tick);
        require(!(bus.read(2, tick) & 3), "IIC0 byte in flight");
        tick = bus.deadline();
        require(bus.read(2, tick) == 0x13, "IIC0 byte complete");
    };
    const auto select = [&](u8 reg) {
        bus.write(1, 0x94, tick);
        send(0x80);
        send(reg);
    };
    const auto stop = [&] {
        bus.write(1, 0x90, tick);
        tick = bus.deadline();
        require(bus.read(2, tick) == 0xc3, "IIC0 STOP releases both lines");
    };
    const auto receive = [&](u8 reg) {
        select(reg);
        bus.write(1, 0x94, tick);
        send(0x81);
        bus.write(1, 0x81, tick);
        tick = bus.deadline();
        bus.write(1, 0xc0, tick);
        return bus.read(0, tick);
    };
    select(8);
    send(0xa6);
    stop();
    require(receive(8) == 0xa6, "IIC0 register round trip");
    select(0xa8);
    stop();
    require(receive(0x68) == 2, "IIC0 device ready");
    select(2);
    stop();
    require(receive(0x68) == 0, "IIC0 device reset");
    bus.contact(0, 65535);
    select(0x84);
    bus.write(1, 0x94, tick);
    send(0x81);
    bus.write(1, 0x81, tick);
    constexpr u8 packet[] = {0x20, 0xb0, 0xe3, 0x30, 0x50, 0, 0x70, 0, 0, 0, 0, 0, 0, 0, 0, 0};
    for (unsigned i = 0; i < std::size(packet); ++i) {
        tick = bus.deadline();
        require(bus.read(2, tick) == 0xc3, "IIC0 receive event");
        if (i + 1 == std::size(packet))
            bus.write(1, 0xc0, tick);
        require(bus.read(0, tick) == packet[i], "IIC0 pen sample");
    }
    require(bus.deadline() == ~u64{0}, "IIC0 final NACK");
}
void plus_buffer_test() {
    auto map = plus_map();
    std::vector<u8> source(0x40000, 0xff);
    map.nor_buffer_start = 0x20000;
    rejects([&] { Probe bad(Model::cp330_plus, source, map); }, "buffer without x16");
    map.nor_x16 = true;
    Probe p(Model::cp330_plus, source, map);
    const auto load = [&](u32 address) {
        p.write(0xa0000aaa, 2, 0xaa);
        p.write(0xa0000554, 2, 0x55);
        p.write(address, 2, 0x25);
    };
    rejects([&] { load(0x1fffe); }, "source must remain read-only");
    load(0x2001e);
    rejects([&] { p.write(0x20000, 2, 1); }, "program crosses line");
    load(0x20020);
    p.write(0x20000, 2, 1);
    p.write(0x20020, 2, 0xffffabcd);
    rejects([&] { p.write(0x20024, 2, 0x1234); }, "non-sequential program");
    load(0x20020);
    p.write(0x20000, 2, 0);
    p.write(0x20020, 2, 0);
    rejects([&] { p.write(0x20000, 2, 0x28); }, "wrong confirmation");
    load(0xa0020020);
    p.write(0x20000, 2, 1);
    p.write(0x20020, 2, 0xffffabcd);
    p.write(0x20022, 2, 0x1234);
    require(p.read(0x20020, 4) == 0xffffffff && !p.nor_programs(), "unconfirmed program leaked");
    p.write(0x20000, 2, 0x29);
    require(p.read(0x80020020, 4) == 0xabcd1234 && p.nor_programs() == 1, "confirmed program");
    load(0x20020);
    p.write(0x20000, 2, 0);
    p.write(0x20020, 2, 0xff00);
    p.write(0x20000, 2, 0x29);
    require(p.read(0x20020, 4) == 0xab001234 && source[0x20020] == 0xff,
            "NOR one-way programming in private copy");
}
void color_flash_test() {
    auto map = plus_map();
    map.s29gl512p = map.nor_x16 = true;
    map.nor_buffer_start = 0x1500000;
    std::vector<u8> source(0x4000000, 0xff);
    std::copy(loop.begin(), loop.end(), source.begin());
    source.at(0x3860000) = 0;
    source.at(0x1860000) = 0x42;
    Probe p(Model::cp400, source, map);
    const auto unlock = [&] {
        p.write(0xaaa, 2, 0xaa);
        p.write(0x554, 2, 0x55);
    };
    unlock();
    p.write(0xaaa, 2, 0x90);
    require(p.read(28, 2) == 0x2223, "GL512P reference ID");
    p.write(0, 2, 0xf0);
    p.write(0xaa, 2, 0x98);
    require(p.read(0x4e, 2) == 26 && p.read(0x5a, 2) == 255 && p.read(0x5c, 2) == 1,
            "512 x 128 KiB CFI geometry");
    p.write(0, 2, 0xf0);
    unlock();
    p.write(0xaaa, 2, 0x80);
    unlock();
    p.write(0xa3860000, 2, 0x30);
    require((p.read(0xa3860000, 2) & 0x88) == 8 && p.read(0xa1860000, 2) == 0x42ff,
            "DQ3 asserted, DQ7 clear only in selected upper sector");
    require(p.run(100000).stop == Stop::budget && p.read(0xa3860000, 2) == 0xffff &&
                source.at(0x3860000) == 0,
            "volatile sector erase completed");
}
void plus_flash_id_test() {
    auto map = plus_map();
    map.s29gl256p = map.nor_x16 = true;
    map.nor_buffer_start = 0x1000000;
    rejects([&] { Probe wrong(Model::cp330_plus, loop, map); }, "trial geometry size");
    std::vector<u8> source(0x2000000, 0xff);
    Probe p(Model::cp330_plus, source, map);
    p.write(0xaaa, 2, 0xaa);
    p.write(0x554, 2, 0x55);
    p.write(0xaaa, 2, 0x90);
    require(p.read(0xa0000000, 2) == 1 && p.read(2, 2) == 0x227e && p.read(28, 2) == 0x2222 &&
                p.read(30, 2) == 0x2201,
            "S29GL256P reference IDs");
    rejects([&] { p.read(4, 2); }, "unknown protection state");
    rejects([&] { p.fetch(0); }, "execute autoselect");
    p.write(0, 2, 0xf0);
    p.write(0xaa, 2, 0x98);
    require(p.read(0x4e, 2) == 25 && p.read(0x50, 2) == 2 && p.read(0x54, 2) == 6 &&
                p.read(0x5a, 2) == 255,
            "CFI geometry");
    p.write(0, 2, 0xf0);
    require(p.read(0x50, 2) == 0xffff, "array after query reset");
    const auto command = [&](u16 cmd) {
        p.write(0xaaa, 2, 0xaa);
        p.write(0x554, 2, 0x55);
        p.write(0xaaa, 2, cmd);
    };
    command(0xf0);
    command(0xa0);
    rejects([&] { p.write(0xfffffe, 2, 0); }, "single word in source");
    command(0xa0);
    p.write(0x1000000, 2, 0xf0);
    command(0x20);
    p.write(0, 2, 0xa0);
    p.write(0x1000002, 2, 0xabcd);
    p.write(0, 2, 0xa0);
    p.write(0x1020000, 2, 0x4321);
    p.write(0x1020002, 2, 0x90);
    p.write(0, 2, 0);
    require(p.read(0x1000000, 4) == 0x00f0abcd && p.nor_programs() == 3,
            "word and bypass programming");
    const auto erase = [&](u32 addr) {
        command(0x80);
        p.write(0xaaa, 2, 0xaa);
        p.write(0x554, 2, 0x55);
        p.write(addr, 2, 0x30);
    };
    rejects([&] { erase(0xfffffe); }, "erase in source");
    erase(0x1000000);
    require(p.read(0x1000000, 4) == 0xffffffff && p.read(0x1020000, 2) == 0x4321 &&
                p.nor_erases() == 1,
            "sector isolation");
}
void plus_bus_test() {
    auto map = plus_map();
    auto off = map;
    off.pclk_hz.reset();
    Probe strict(Model::cp330_plus, loop, off);
    rejects([&] { strict.read(0xfe200000, 4); }, "SPU used without explicit boot mode");
    rejects([&] { strict.read(0xa4080000, 2); }, "INTC used without explicit boot mode");
    require(strict.read(0xff2f0004, 4) == 31, "EXPMASK reset");
    strict.write(0xff2f0004, 4, 0xffffffe2);
    require(strict.read(0xff2f0004, 4) == 2, "EXPMASK reserved bits");
    rejects([&] { strict.write(0xff2f0004, 2, 0); }, "EXPMASK width");
    auto invalid = map;
    invalid.rtc_hz.reset();
    rejects([&] { Probe bad(Model::cp330_plus, loop, invalid); }, "missing RTC");
    map.nor_x16 = true;
    std::vector<u8> flash(4096, 0xff);
    Probe p(Model::cp330_plus, flash, map);
    rejects([&] { p.read(0xa4cb001c, 4); }, "BCD before first operation");
    p.write(0xa4cb0014, 4, 0x99999999);
    p.write(0xa4cb0018, 4, 1);
    p.write(0xa4cb0010, 2, 1);
    require(!p.read(0xa4cb001c, 4) && p.read(0xa4cb0000, 4) == 0x10040000, "BCD carry");
    p.write(0xa4cb0014, 4, 0x12);
    p.write(0xa4cb0010, 2, 3);
    require(p.read(0xa4cb001c, 4) == 0x14, "BCD chained addition");
    p.write(0xa4cb0014, 4, 0);
    p.write(0xa4cb0010, 2, 0);
    require(p.read(0xa4cb001c, 4) == 0x99999999, "BCD borrow");
    p.write(0xa4cb0014, 4, 0x100);
    p.write(0xa4cb0010, 2, 2);
    require(p.read(0xa4cb001c, 4) == 0x98, "BCD chained subtraction");
    rejects([&] { p.write(0xa4cb0010, 2, 8); }, "invalid BCD operation");
    p.write(0x80000004, 4, 0x12345678);
    require(p.read(0xa0000004, 4) == 0xffffffff && p.nor_idle_writes() == 1,
            "immutable read array");
    rejects([&] { p.write(0xaaa, 2, 0xaa); }, "flash unlock");
    rejects([&] { p.write(0xaa8, 4, 0xaa); }, "longword unlock");
    rejects([&] { p.write(0xaa, 2, 0x98); }, "CFI query");
    rejects([&] { p.write(4096, 4, 0); }, "store outside mapped NOR");
    for (u32 base : {0xfe200000u, 0xfe300000u}) {
        for (auto offset : {0u, 0x27ffcu, 0x40000u, 0x69ffcu, 0x80000u, 0x8bffcu}) {
            p.write(base + offset, 4, base + offset);
            require(p.read(base + offset, 4) == base + offset, "DSP memory boundary");
        }
        for (auto offset : {0x28000u, 0x6a000u, 0x8c000u})
            rejects([&] { p.read(base + offset, 1); }, "DSP gap");
    }
    require(p.read(0xfe200000, 4) == 0xfe200000, "DSP bank alias");
    for (u32 i = 0; i < 32; ++i)
        p.write(0xe5007000 + i, 1, i + 1);
    p.write(0xfe008070, 4, 0xe5007000);
    p.write(0xfe008074, 4, 0x08000020);
    p.write(0xfe008078, 4, 2);
    p.write(0xfe00807c, 4, 0x104423);
    require(p.read(0xfe00807c, 4) == 0x104421 && !p.read(0x88000020, 4),
            "DMA gated, TE not forgeable");
    p.write(0xfe008060, 2, 1);
    require(p.read(0xfe00807c, 4) == 0x104423 && !p.read(0xfe008078, 4) &&
                p.read(0xfe008074, 4) == 0x08000060,
            "DMA completion");
    for (u32 i = 0; i < 64; ++i)
        require(p.read(0x88000020 + i, 1) == 1 + i % 32, "DMA repeated fixed unit");
    p.write(0xfe008074, 4, 0x08001fe0);
    p.write(0xfe008078, 4, 2);
    rejects([&] { p.write(0xfe00807c, 4, 0x104421); }, "DMA range overflow");
    require(!p.read(0x88001fe0, 4), "no partial copy");
}
void sh7291_storage_test() {
    constexpr Map map{0, 0xa0000000, 0x0c000000, 8192, {}, false, {}, true};
    Probe p(Model::cp330, loop, map);
    constexpr u32 fl = 0xa44b0000;
    rejects([&] { (void)p.read(fl, 4); }, "Unattached NAND must not answer");
    rejects([&] { p.attach_nand_9873(std::vector<u8>(512)); }, "NAND without spare");
    std::vector<u8> media(32768 * 528, u8{0xff});
    media[528] = 0x5a;
    media[528 + 512] = 0x12;
    media[528 + 513] = 0x34;
    media.back() = 0x78;
    p.attach_nand_9873(std::move(media));
    p.write(fl, 4, 0x8009);
    const auto command = [&](u32 cmd, u32 mode, u32 address, u32 bytes) {
        p.write(fl + 44, 1, 0);
        p.write(fl + 8, 4, cmd);
        p.write(fl + 4, 4, mode);
        p.write(fl + 12, 4, address);
        p.write(fl + 20, 4, bytes);
        p.write(fl + 44, 1, 1);
        require(p.read(fl + 44, 1) == 2, "NAND transfer complete");
    };
    command(0xff, 0x10000, 0, 0);
    command(0x90, 0x110000, 0, 2);
    require(p.read(fl + 16, 4) == 0x7398, "NAND ID order");
    command(0x50, 0x61d0000, 256, 16);
    require(p.read(fl + 20, 4) == 0x40010 && p.read(fl + 36, 4) == 0x1234ffff &&
                p.read(fl + 20, 4) == 0x30010,
            "NAND spare area FIFO");
    p.write(fl + 24, 4, 0xc0000);
    rejects([&] { (void)p.read(fl + 36, 4); }, "NAND cleared FIFO");
    command(0, 0x61d0000, 256, 4);
    require(p.read(fl + 36, 4) == 0x5affffff, "NAND main data");
    command(0, 0x21d0002, 0, 0);
    require(p.read(fl + 20, 4) == 0x4800000, "Independent FIFO fill counts");
    for (unsigned i = 0; i < 128; ++i)
        require(p.read(fl + 36, 4) == 0xffffffff, "Page zero main area");
    for (unsigned i = 0; i < 4; ++i)
        require(p.read(fl + 40, 4) == 0xffffffff, "Page zero spare area");
    require(p.read(fl + 36, 4) == 0x5affffff && p.read(fl + 40, 4) == 0x1234ffff,
            "Sector FIFOs skip other area at page boundary");
    p.write(fl + 24, 4, 0xc0000);
    rejects([&] { command(0, 0x21d0002, 32767, 0); }, "NAND multi-page overflow");
    command(0x50, 0x61d0000, 0x7fff0c, 4);
    require(p.read(fl + 36, 4) == 0xffffff78, "NAND last page");
    rejects([&] { command(0x50, 0x61d0000, 0x7fff0d, 4); }, "NAND page overflow");
    rejects([&] { command(0, 0x61d0000, 0x800000, 4); }, "NAND beyond medium");
    rejects([&] { command(0x1080, 0x33f0000, 0, 512); }, "Read-only NAND");
    p.write(0xb4004000, 1, 19);
    p.write(0xb400c0ef, 1, 1);
    p.write(0xb4004000, 1, 0);
    p.write(0xb400c000, 1, 0x80);
    require(p.panel_writes() == 2 && p.panel_frame().pixel(0, 0) &&
                p.panel_frame().pixel(159, 239) && p.read(0xb400c000, 1) == 128,
            "SH7291 LCD corners");
    rejects([&] { p.write(0xb4004000, 1, 20); }, "LCD column overflow");
    rejects([&] { p.write(0xb400c0f0, 1, 0); }, "LCD row overflow");
    p.write(0xa4000074, 2, 3);
    p.write(0xa400007c, 2, 1);
    p.write(0xa4000070, 2, 1);
    p.run(1023);
    require(p.read(0xa4000074, 2) == 3 && p.read(0xa4000078, 2) == 1, "CMT before match");
    p.run(1);
    require(p.read(0xa4000074, 2) == 131 && p.read(0xa4000078, 2) == 0, "CMT reload");
    p.write(0xa4000070, 2, 0);
    p.write(0xa4000074, 2, 3);
    p.run(2000);
    require(p.read(0xa4000074, 2) == 3 && !p.read(0xa4000078, 2), "Stopped CMT");
}
void plus_clock_test() {
    Probe p(Model::cp330_plus, loop, plus_map());
    p.write(0xa4150030, 4, 0x4000);
    p.write(0xa44a0060, 2, 0x8005);
    p.write(0xa44a0068, 4, 2);
    rejects([&] { p.write(0xa44a0000, 2, 32); }, "CMT gate");
    p.write(0xa4150030, 4, 0);
    p.write(0xa44a0000, 2, 32);
    for (int i = 0; i < 63; ++i) {
        p.run(1);
        require(p.read(0xa44a0060, 2) == 0x2005 && p.read(0xa44a0064, 4) == u32(i + 1) / 32,
                "CMT fractional progress");
    }
    p.run(1);
    require(p.read(0xa44a0060, 2) == 0x8005, "compare match deadline");
    p.write(0xa44a0000, 2, 0);
    p.write(0xa44a0060, 2, 5);
    require(p.read(0xa44a0060, 2) == 5, "CMT W0C");
    p.write(0xa44d0034, 4, 3);
    p.write(0xa44d0038, 4, 1);
    p.write(0xa44d0030, 1, 1);
    p.run(7);
    require(p.read(0xa44d0038, 4) == 2 && p.read(0xa44d003c, 1) == 2, "ETMU reload and latch");
    p.write(0xa44d0030, 1, 0);
    p.write(0xa44d003c, 1, 0);
    p.write(0xa449000c, 4, 2);
    p.write(0xa4490004, 1, 1);
    p.run(12);
    require(!p.read(0xa44d003c, 1) && p.read(0xa44d0038, 4) == 2 && (p.read(0xa4490010, 2) & 256),
            "TMU divide-by-four");
    rejects([&] { p.read(0xa44d0030, 2); }, "wrong timer width");
    p.run(32768 * 65);
    require(p.read(0xa413fec2, 1) == 5 && p.read(0xa413fec4, 1) == 1 &&
                p.read(0xa413fedc, 1) == 128,
            "RTC BCD and carry");
    p.write(0xa413fedc, 1, 0);
    require(!p.read(0xa413fedc, 1), "RTC carry clear");
}
void plus_input_test() {
    Probe p(Model::cp330_plus, loop, plus_map());
    for (u32 offset : {0u, 4u, 8u, 12u, 16u, 0x34u, 0x70u, 0x78u})
        require(p.read(0xff000000 + offset, 4) == 0, "standby MMU context");
    p.write(0xff000008, 4, 0x88001000);
    require(p.read(0xff000008, 4) == 0x88001000, "TTB readback");
    p.write(0xa414001c, 2, 0x1000);
    p.usb_connect(true);
    require(p.usb_attached() && !p.usb_ready() && (p.read(0xa4140024, 1) & 0x40),
            "IRQ1 attach edge");
    p.write(0xa4140024, 1, 0);
    p.usb_connect(true);
    require(!p.read(0xa4140024, 1), "attached cable does not repeat edge");
    p.write(0xa414001c, 2, 0);
    p.usb_connect(false);
    require(!p.usb_attached() && (p.read(0xa4140024, 1) & 0x40), "IRQ1 detach edge");
    p.write(0xa4140024, 1, 0);
    p.key_matrix(7, 11, true);
    p.key_matrix(0, 10, true);
    rejects([&] { p.key_matrix(8, 0, true); }, "invalid scanner row");
    p.write(0xa44b001a, 2, 0x800);
    p.write(0xa44b000c, 2, 0x8000);
    p.write(0xa44b0010, 2, 0x800);
    p.run(31);
    require(p.read(0xa44b0012, 2) == 1 && !p.read(0xa44b0014, 2), "no instant scan");
    p.run(1);
    require(p.read(0xa44b0012, 2) == 2 && p.read(0xa44b0014, 2) == 2 &&
                p.read(0xa44b000a, 2) == 0x8000,
            "scan complete, masked column");
    p.write(0xa44b0014, 2, 2);
    require(!p.read(0xa44b0014, 2), "scanner W1C");
    p.write(0xa44b0010, 2, 0x200);
    p.key_matrix(7, 11, false);
    p.run(32);
    require(p.read(0xa44b0014, 2) == 2 && !p.read(0xa44b000a, 2), "release in automatic scan");
    require(p.read(0xa44b0012, 2) == 1, "masked contacts do not hold automatic scanner");
    p.key_matrix(7, 11, true);
    p.run(32);
    require(p.read(0xa44b0014, 2) == 10 && p.read(0xa44b000a, 2) == 0x8000, "KEYSC press edge");
    p.write(0xa44b0014, 2, 10);
    require(p.read(0xa44b0012, 2) == 2, "acknowledging edge does not release held key");
    p.key_matrix(7, 11, true);
    p.run(32);
    require(p.read(0xa44b0014, 2) == 2, "held key is not a second edge");
    p.connect_pen_axis(0, false, false, 34);
    p.connect_pen_axis(1, true, true, 56);
    p.adc_input(2, 453);
    p.adc_input(3, 1023);
    p.digitizer().contact(65535, 65535, true);
    p.write(0xa461008c, 2, 0x8000);
    p.write(0xa461008a, 2, 0x21cf);
    p.run(1023);
    require(!(p.read(0xa461008a, 2) & 0x8000), "ADC scan needs all four channels");
    p.run(1);
    require(p.read(0xa461008a, 2) == 0x81cf && p.read(0xa4610080, 2) == 0xffc0 &&
                !p.read(0xa4610082, 2) && p.read(0xa4610084, 2) == (453u << 6) &&
                p.read(0xa4610086, 2) == 0xffc0,
            "ADC results and polarity");
    p.digitizer().cancel();
    p.write(0xa461008a, 2, 0x1cf);
    p.write(0xa461008c, 2, 0);
    p.write(0xa4610088, 2, 0x2041);
    p.run(256);
    require(p.read(0xa4610082, 2) == (56u << 6), "released sample");
    rejects([&] { p.read(0xa4000082, 2); }, "no SH7291 ADC alias");
}
void plus_pen_test() {
    auto map = plus_map();
    map.sh7724_pfc = true;
    map.paired_pen = true;
    map.follow_sleep = true;
    Probe p(Model::cp330_plus, loop, map);
    p.adc_input(2, 453);
    p.write(0xa4050114, 2, 3);
    require(p.read(0xa4050134, 1) & 1, "PL0 released");
    p.digitizer().contact(0, 65535, true);
    p.write(0xa461008c, 2, 0x8000);
    p.write(0xa461008a, 2, 0x21cf);
    p.run(1024);
    require(!(p.read(0xa4050134, 1) & 1) && p.read(0xa4140024, 1) == 128, "PL0 and IRQ0 press");
    require(p.read(0xa4610080, 2) == 0xffc0 && !p.read(0xa4610082, 2) && !p.read(0xa4610084, 2) &&
                p.read(0xa4610086, 2) == 0xffc0,
            "complementary custom scan");
    p.write(0xa4140024, 1, 0);
    p.digitizer().contact(31000, 32000, true);
    p.write(0xa461008c, 2, 0);
    p.write(0xa4610088, 2, 0x2042);
    p.run(256);
    require(p.read(0xa4610084, 2) == (453u << 6) && !p.read(0xa4140024, 1),
            "drag preserves supply and does not retrigger IRQ0");
    p.digitizer().cancel();
    p.run(1);
    require((p.read(0xa4050134, 1) & 1) && !p.read(0xa4140024, 1), "release");
    p.digitizer().contact(32000, 33000, true);
    p.run(1);
    require(p.read(0xa4140024, 1) == 128, "new press IRQ0");

    // Sleep with BL set, then restore SR. IRQ entry must wait for LDC.
    std::vector<u8> code(0x604);
    constexpr std::array<u8, 12> start{0, 0x1b, 0xd0, 1, 0x40, 0x0e, 0, 9, 0x40, 0, 0, 0};
    std::copy(start.begin(), start.end(), code.begin());
    code[0x600] = 0xe1;
    code[0x601] = 42;
    code[0x603] = 0x1b;
    Probe wake(Model::cp330_plus, code, map);
    wake.write(0xa4140010, 4, 0xc0000000);
    wake.write(0xa4140064, 1, 128);
    require(wake.run(100).stop == Stop::sleep && wake.cpu().idle == 99, "sleep clock");
    wake.digitizer().contact(1, 1, true);
    wake.run(4);
    require(wake.cpu().interrupts == 1 && wake.cpu().spc == 0xa0000006 && wake.cpu().r[1] == 42 &&
                wake.read(0xff000028, 4) == 0x600,
            "external press wake and deferred vector");

    Probe clock(Model::cp330_plus, code, map);
    clock.write(0xa4080028, 2, 0xd000);
    clock.write(0xa40800e8, 1, 2);
    clock.write(0xa413fede, 1, 0x59);
    clock.run(16384);
    require(clock.cpu().sleeping && !clock.cpu().interrupts && clock.cpu().idle == 16383,
            "RTC deadline before delivery");
    clock.run(4);
    require(clock.cpu().interrupts == 1 && clock.read(0xff000028, 4) == 0xaa0, "RTC sleep wake");
}
void plus_display_test() {
    auto map = plus_map();
    map.sh7724_pfc = true;
    Probe p(Model::cp330_plus, loop, map);
    constexpr u32 port = 0xb4008000;
    p.write(0xa405011c, 2, 0x1d01);
    auto locate = [&](unsigned addr) {
        p.write(0xa405013c, 1, 0);
        p.write(port, 1, addr & 255);
        p.write(port, 1, addr >> 8);
        p.write(0xa405013c, 1, 16);
    };
    locate(9);
    p.write(port, 1, 255);
    p.write(port, 1, 0x80);
    p.write(port, 1, 1);
    locate(239 * 30 + 29);
    p.write(port, 1, 1);
    auto frame = p.panel_frame();
    require(p.panel_writes() == 4 && frame.pixel(0, 0) && !frame.pixel(1, 0) &&
                frame.pixel(15, 0) && frame.pixel(159, 239),
            "LCD window, stride and bit order");
    locate(10);
    (void)p.read(port, 1);
    require(p.read(port, 1) == 0x80 && p.read(port, 1) == 1, "LCD dummy read and increment");
    rejects([&] { p.write(port, 2, 0); }, "wrong LCD width");
    locate(65535);
    rejects([&] { p.write(port, 1, 255); }, "LCD overflow");
    Probe other(Model::cp330_plus, loop, map);
    require(!other.panel_writes() && !other.panel_frame().pixel(0, 0), "independent LCDs");
}
std::vector<u8> interrupt_fixture() {
    // Clear BL and IMASK in supervisor mode. Loop at 4 until the interrupt;
    // VBR+0x600 executes MOV #42,R1 then SLEEP in the interrupt bank.
    std::vector<u8> code(0x604);
    constexpr std::array<u8, 12> init{0xd0, 1, 0x40, 0x0e, 0xaf, 0xfe, 0, 9, 0x40, 0, 0, 0};
    std::copy(init.begin(), init.end(), code.begin());
    code[0x600] = 0xe1;
    code[0x601] = 42;
    code[0x603] = 0x1b;
    return code;
}
void sh7291_clock_test() {
    const auto code = interrupt_fixture();
    Map map{0, 0xa0000000, 0x0c000000, 8192, {}, false, {}, true};
    map.rtc_hz = 32768;
    Probe p(Model::cp330, code, map);
    rejects([&] { (void)p.read(0xa413fec0, 1); }, "No SH7305 RTC alias");
    rejects([&] { (void)p.read(0xa44c0034, 2); }, "RTCCOR width");
    rejects([&] { (void)p.read(0xa44d0030, 1); }, "No SH7305 ETMU alias");
    p.write(0xfffffede, 1, 0x59);
    p.run(16388);
    require(p.cpu().interrupts == 0 && p.read(0xfffffede, 1) == 0xd9 && p.read(0xfffffec0, 1) == 64,
            "SH7291 periodic latch while masked");
    p.write(0xfffffee2, 2, 13);
    require(p.run(10).stop == Stop::sleep && p.cpu().interrupts == 1 &&
                p.read(0xa4000000, 4) == 0x4a0 && p.read(0xffffffd8, 4) == 0x4a0 &&
                p.cpu().r[1] == 42,
            "SH7291 PRI vector");
    p.write(0xfffffede, 1, 0x59);
    require(p.read(0xfffffede, 1) == 0x59, "SH7291 periodic ack");
    Probe t(Model::cp300_plus, code, map);
    t.write(0xa44c0034, 4, 15);
    t.write(0xa44c0038, 4, 7);
    t.write(0xa44c003c, 1, 1);
    t.write(0xa44c0030, 1, 1);
    t.run(10);
    require(!t.cpu().interrupts && t.read(0xa44c0038, 4) == 13 && t.read(0xa44c003c, 1) == 3,
            "SH7291 auxiliary timer reload");
    t.write(0xa4080000, 2, 13);
    require(t.run(10).stop == Stop::sleep && t.cpu().interrupts == 1 &&
                t.read(0xa4000000, 4) == 0xf00 && t.cpu().r[1] == 42,
            "SH7291 auxiliary vector");
    t.write(0xa44c003c, 1, 1);
    require(t.read(0xa44c003c, 1) == 1, "SH7291 auxiliary timer ack");
    Probe tm(Model::cp330, code, map);
    tm.write(0xfffffea0, 4, 15);
    tm.write(0xfffffea4, 4, 3);
    tm.write(0xfffffea8, 2, 0x20);
    tm.write(0xfffffee2, 2, 0xc00);
    tm.write(0xfffffe92, 1, 2);
    require(tm.run(32).stop == Stop::sleep && tm.cpu().interrupts == 1 &&
                tm.read(0xa4000000, 4) == 0x420 && tm.read(0xfffffea8, 2) == 0x120,
            "SH7291 TMU1 IRQ");
    Probe analog(Model::cp300, loop, map);
    for (unsigned ch = 0; ch < 4; ++ch)
        analog.adc_input(ch, u16(100 + ch));
    analog.write(0xa400008a, 2, 0);
    analog.write(0xa400008c, 2, 0x8000);
    analog.write(0xa400008a, 2, 0x21cf);
    analog.run(1500);
    require(analog.read(0xa400008a, 2) == 0x81cf && analog.read(0xa4000086, 2) == (103 << 6),
            "SH7291 four-channel custom scan");
    analog.write(0xa4410004, 1, 41);
    require(analog.read(0xa4410004, 1) == 41 && (analog.read(0xa4410014, 2) & 0x60) == 0x60,
            "SH7291 SCIF2 register layout");
    Probe mapped(Model::cp330, loop, map);
    mapped.write(0xfffffff0, 4, 0x10000007);
    mapped.write(0xfffffff4, 4, 0x0c000174);
    mapped.write(0xffffffe0, 4, 1);
    mapped.load_tlb();
    mapped.write(0x10000044, 4, 0x12345678);
    require(mapped.read(0xac000044, 4) == 0x12345678 && mapped.read(0xf2000000, 4) == 0x10000107,
            "SH7291 LDTLB selects RAM and ASID");
    mapped.write(0xffffffe0, 4, 4);
    require(!mapped.translation_enabled() && !(mapped.read(0xf2000000, 4) & 256),
            "SH7291 TI and translation disable");
    Probe c(Model::cp300, code, map);
    c.write(0xfffffede, 1, 8);
    c.write(0xfffffec2, 1, 0x59);
    c.write(0xfffffede, 1, 11);
    c.run(32768);
    require(c.read(0xfffffec2, 1) == 0 && c.read(0xfffffec4, 1) == 1 &&
                c.read(0xfffffedc, 1) == 0x80,
            "SH7291 BCD calendar carry");
}
void plus_interrupt_test() {
    const auto code = interrupt_fixture();
    Probe p(Model::cp330_plus, code, plus_map());
    p.write(0xa4080028, 2, 0xd000);
    p.write(0xa413fede, 1, 0x59);
    p.run(16384);
    p.run(4);
    require(p.cpu().interrupts == 0 && p.read(0xa413fede, 1) == 0xd9, "masked RTC still latched");
    p.write(0xa40800e8, 1, 2);
    require(p.run(10).stop == Stop::sleep && p.cpu().interrupts == 1 && p.cpu().spc == 0xa0000004 &&
                p.cpu().r[1] == 42 && p.read(0xff000028, 4) == 0xaa0,
            "RTC interrupt entry after unmask");
    Probe adc(Model::cp330_plus, code, plus_map());
    adc.write(0xa4080004, 2, 0xc000);
    adc.write(0xa40800d0, 1, 8);
    adc.adc_input(2, 333);
    adc.write(0xa4610088, 2, 0x6042);
    require(adc.run(300).stop == Stop::sleep && adc.read(0xff000028, 4) == 0x560 &&
                adc.read(0xa4610084, 2) == (333u << 6),
            "ADC interrupt and result");
}
} // namespace
int main() {
    try {
        plus_buffer_test();
        plus_flash_id_test();
        color_flash_test();
        plus_bus_test();
        color_panel_test();
        plus_pen_test();
        plus_display_test();
        plus_interrupt_test();
        plus_input_test();
        plus_clock_test();
        volume_test();
        color_volume_test();
        frame_test();
        pen_test();
        probe_test();
        reset_hardware_test();
        reset_mmu_test();
        ram_entry_test();
        sh7291_init_test();
        sh7291_gpio_test();
        timed_sh7291_test();
        sh7291_clock_test();
        sh7291_storage_test();
        sh7305_gpio_reference_test();
        sdram_command_test();
        diagnostic_clock_test();
        std::cout
            << "ClassPad: seven model identities, native CPU port, LCD and pen tests passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
