#include "emu98/machine.hpp"
#include "emu98/sd_catalog.hpp"
#include <algorithm>
#include <iostream>
using namespace emu98;
void check(bool c, const char* m) {
    if (!c)
        throw Fault(m);
}
template <class F> void fails(F f) {
    try {
        f();
    } catch (const Fault&) {
        return;
    }
    throw Fault("expected failure");
}
void captured_fat12() {
    // A small superfloppy with an odd FAT12 entry crossing a sector boundary.
    std::vector<u8> disk(512 * 512);
    const auto put16 = [&](std::size_t offset, u32 value) {
        disk[offset] = u8(value);
        disk[offset + 1] = u8(value >> 8);
    };
    disk[0] = 0xeb;
    put16(11, 512);
    disk[13] = 1;
    put16(14, 1);
    disk[16] = 2;
    put16(17, 16);
    put16(19, 512);
    disk[21] = 0xf8;
    put16(22, 2);
    disk[510] = 0x55;
    disk[511] = 0xaa;
    const auto set_fat = [&](unsigned cluster, u16 value) {
        const auto at = std::size_t(512 + cluster + cluster / 2);
        const auto before = u16(disk[at] | u16(disk[at + 1]) << 8);
        put16(at, cluster & 1u ? (before & 15u) | u32(value) << 4 : (before & 0xf000u) | value);
    };
    set_fat(0, 0xff8);
    set_fat(1, 0xfff);
    set_fat(341, 342);
    set_fat(342, 0xfff);
    std::copy_n(disk.begin() + 512, 1024, disk.begin() + 1536);
    constexpr std::size_t root = 5 * 512;
    std::copy_n("CHAIN   BIN", 11, disk.begin() + root);
    disk[root + 11] = 0x20;
    put16(root + 26, 341);
    put16(root + 28, 700);
    constexpr std::size_t first = (6 + 341 - 2) * 512;
    std::fill_n(disk.begin() + first, 512, u8{0x41});
    std::fill_n(disk.begin() + first + 512, 188, u8{0x42});
    const auto sectors = fat_image_sectors(disk);
    check(sectors.size() == 512 && std::ranges::count(sectors, u8(1)) == 8 &&
              sectors[first / 512] && sectors[first / 512 + 1] && !sectors[6],
          "Sparse FAT12 capture includes metadata and the allocated chain only");
    const auto catalog = inspect_fat_image(disk);
    check(catalog.entries.size() == 1 && catalog.entries[0].name == u"CHAIN.BIN" &&
              catalog.entries[0].size == 700 &&
              catalog.usage.free_bytes + 1024 == catalog.usage.capacity_bytes,
          "Captured FAT12 catalog and usage");
    const std::array<std::u16string, 1> path{u"CHAIN.BIN"};
    const auto data = read_fat_image_file(disk, path);
    check(data.size() == 700 &&
              std::ranges::all_of(std::span(data).first(512), [](u8 v) { return v == 0x41; }) &&
              std::ranges::all_of(std::span(data).last(188), [](u8 v) { return v == 0x42; }),
          "Packed FAT12 chain across FAT sector boundary");
    // USB metadata reads and file exports must never need a dump of all
    // unallocated space. Check FAT12 entries that cross a sector boundary.
    std::size_t total_read = 0;
    const FatReader source{disk.size(), [&](std::size_t offset, std::span<u8> out) {
                               check(offset <= disk.size() && out.size() <= disk.size() - offset,
                                     "Read outside disk");
                               check(offset + out.size() <= root + 512 ||
                                         (offset >= first && offset + out.size() <= first + 1024),
                                     "Unexpected free cluster read");
                               std::copy_n(disk.data() + offset, out.size(), out.data());
                               total_read += out.size();
                           }};
    const auto lazy = inspect_fat_media(source);
    check(lazy.entries.size() == 1 && lazy.entries.front().name == u"CHAIN.BIN" &&
              lazy.usage.free_bytes == catalog.usage.free_bytes &&
              read_fat_media_file(source, path) == data && total_read < disk.size() / 4,
          "On-demand FAT inspection and export");
    fails([&] { (void)inspect_fat_media({512, source.read}); });
    fails([&] { (void)inspect_fat_media({disk.size(), {}}); });
    const auto before = disk;
    const std::array<SdEditRequest, 3> edits{{
        {SdEdit::rename, {u"CHAIN.BIN"}, u"RENAMED.BIN", {}, 700},
        {SdEdit::create_directory, {u"Scripts"}, {}, {}, {}},
        {SdEdit::import_file, {u"Scripts", u"hello world.py"}, {}, {1, 2, 3}, {}},
    }};
    const auto edited = edit_fat_image(disk, edits);
    auto overlay = disk;
    total_read = 0;
    const FatReader editable{disk.size(), [&](std::size_t offset, std::span<u8> out) {
                                 check(offset <= disk.size() && out.size() <= disk.size() - offset,
                                       "On-demand edit bounds");
                                 total_read += out.size();
                                 std::copy_n(disk.data() + offset, out.size(), out.data());
                             }};
    for (const auto& [sector, contents] : stage_fat_media(editable, edits)) {
        check(sector < disk.size() / 512, "Changed sector in bounds");
        std::ranges::copy(contents, overlay.data() + sector * 512);
    }
    check(overlay == edited && total_read < disk.size() / 4,
          "On-demand edit identical to full FAT12 edit");
    fails([&] { (void)stage_fat_media(editable, edits, [] { return true; }); });
    check(disk == before, "FAT12 edit preserves captured source");
    const std::array<std::u16string, 1> renamed{u"RENAMED.BIN"};
    const std::array<std::u16string, 2> nested{u"Scripts", u"hello world.py"};
    check(read_fat_image_file(edited, renamed) == data &&
              read_fat_image_file(edited, nested) == std::vector<u8>({1, 2, 3}),
          "FAT12 edit, nested path and long filename");
    const std::array<SdEditRequest, 1> removal{{
        {SdEdit::remove, {u"RENAMED.BIN"}, {}, {}, 700},
    }};
    const std::array<SdEditRequest, 1> wrong_type{{
        {SdEdit::remove, {u"RENAMED.BIN"}, {}, {}, {}, true},
    }};
    fails([&] { (void)edit_fat_image(edited, wrong_type); });
    const auto removed = edit_fat_image(edited, removal);
    check(inspect_fat_image(removed).usage.free_bytes ==
              inspect_fat_image(edited).usage.free_bytes + 1024,
          "FAT12 deletion frees cross-sector allocation");
    check(std::ranges::equal(std::span(removed).subspan(512, 1024),
                             std::span(removed).subspan(1536, 1024)),
          "FAT12 mirrored allocation tables");
    fails([&] { (void)edit_fat_image(edited, edits); });
    fails([&] { (void)edit_fat_image(disk, edits, [] { return true; }); });
    set_fat(341, 341);
    fails([&] { (void)read_fat_image_file(disk, path); });
    fails([&] { (void)inspect_fat_image(std::span(disk).first(512)); });
}
void cg_fat12() {
    // Match the CG100 family's USB disk and partition extents. Only the
    // primary FAT12 partition is populated, with synthetic test files.
    constexpr u32 blocks = 32915, start = 29, sectors = 9309, spc = 4;
    constexpr u32 fat_sectors = 7, metadata = 1 + 2 * fat_sectors + 32;
    constexpr auto boot = start * 512;
    std::vector<u8> disk(blocks * 512);
    const auto put16 = [&](u32 offset, u16 value) {
        disk[offset] = u8(value);
        disk[offset + 1] = u8(value >> 8);
    };
    disk[450] = 1;
    put16(454, start);
    put16(458, sectors);
    put16(510, 0xaa55);
    disk[boot] = 0xeb;
    put16(boot + 11, 512);
    disk[boot + 13] = spc;
    put16(boot + 14, 1);
    disk[boot + 16] = 2;
    put16(boot + 17, 512);
    put16(boot + 19, sectors);
    disk[boot + 21] = 0xf8;
    put16(boot + 22, fat_sectors);
    put16(boot + 510, 0xaa55);
    for (u32 lba : {start + 1, start + 1 + fat_sectors}) {
        disk[lba * 512] = 0xf8;
        put16(lba * 512 + 1, 0xffff);
    }
    const auto capacity = (sectors - metadata) / spc * spc * 512;
    const FatReader reader{disk.size(), [&](std::size_t offset, std::span<u8> bytes) {
                               check(offset + bytes.size() <= (start + sectors) * 512,
                                     "CG metadata or export crossed the FAT partition");
                               std::copy_n(disk.data() + offset, bytes.size(), bytes.data());
                           }};
    check(inspect_fat_media(reader).usage.free_bytes == capacity &&
              inspect_fat_image(disk).usage.capacity_bytes == capacity,
          "CG USB capacity uses FAT geometry, not full NOR size");
    const std::vector<std::u16string> path{u"My scripts", u"Long file name.py"};
    const std::array<SdEditRequest, 2> edits{{
        {SdEdit::create_directory, {path.front()}, {}, {}, {}},
        {SdEdit::import_file, path, {}, {1, 2, 3}, {}},
    }};
    disk = edit_fat_image(disk, edits);
    check(read_fat_media_file(reader, path) == edits[1].bytes &&
              inspect_fat_media(reader).usage.free_bytes == capacity - 2 * spc * 512,
          "CG FAT directory and script visible to lazy USB reader");
    std::array<SdEditRequest, 1> replacement{{
        {SdEdit::replace_file, path, {}, std::vector<u8>(spc * 512 + 1, 0), 4},
    }};
    fails([&] { (void)edit_fat_image(disk, replacement); });
    replacement.front().expected_size = 3;
    const auto expected = edit_fat_image(disk, replacement);
    for (const auto& [lba, bytes] : stage_fat_media(reader, replacement))
        std::ranges::copy(bytes, disk.data() + lba * 512);
    const auto allocated = fat_image_sectors(disk);
    check(disk == expected && read_fat_media_file(reader, path) == replacement.front().bytes &&
              std::ranges::count(allocated, u8(1)) == start + metadata + 3 * spc,
          "CG size-checked replacement and sparse capture include zero-filled clusters");
}
void sparse_cards() {
    constexpr u64 mib = 1024 * 1024, gib = 1024 * mib;
    for (u64 size = 256 * mib; size <= 32 * gib; size *= 2) {
        auto media = SparseSdImage::formatted(size);
        std::array<u8, 512> mbr{}, boot{}, fat1{}, fat2{}, info{}, backup{};
        media.read(0, mbr);
        const auto le16 = [](const auto& data, unsigned off) {
            return u32(data[off]) | (u32(data[off + 1]) << 8);
        };
        const auto le32 = [&](const auto& data, unsigned off) {
            return le16(data, off) | (le16(data, off + 2) << 16);
        };
        const auto start = le32(mbr, 454);
        const auto sectors = le32(mbr, 458);
        media.read(u64(start) * 512, boot);
        const bool high = size > 2 * gib;
        const auto reserved = le16(boot, 14);
        const auto fat = high ? le32(boot, 36) : le16(boot, 22);
        const auto clusters = (sectors - reserved - 2 * fat - (high ? 0 : 32)) / boot[13];
        check(mbr[510] == 0x55 && mbr[511] == 0xaa && boot[510] == 0x55 && boot[511] == 0xaa &&
                  sectors + start == size / 512 && le32(boot, 32) == sectors && boot[16] == 2 &&
                  fat * (high ? 128u : 256u) >= clusters + 2 && media.pages().size() <= 6,
              "Sparse partition geometry and resident size");
        media.read(u64(start + reserved) * 512, fat1);
        media.read(u64(start + reserved + fat) * 512, fat2);
        check(fat1 == fat2, "FAT replicas");
        if (high) {
            media.read(u64(start + 1) * 512, info);
            media.read(u64(start + 6) * 512, backup);
            check(mbr[450] == 0x0c && clusters >= 65525 && le32(boot, 44) == 2 &&
                      le32(fat1, 8) == 0x0fffffff && le32(info, 488) == clusters - 1 &&
                      le32(info, 0) == 0x41615252 && le32(info, 484) == 0x61417272 &&
                      le32(info, 508) == 0xaa550000 && boot == backup,
                  "FAT32 root, FSInfo and backup");
        } else {
            check(clusters >= 4085 && clusters < 65525 && le16(fat1, 0) == 0xfff8,
                  "Large SDSC FAT16 geometry");
        }
        SdController card(media, true);
        const auto w = [&](u32 offset, u16 value) { card.write(offset, 2, value); };
        const auto r = [&](u32 offset) { return card.read(offset, 2); };
        const auto cmd = [&](u16 command, u32 arg) {
            w(4, u16(arg));
            w(6, u16(arg >> 16));
            w(0, command);
        };
        cmd(55, 0);
        cmd(41, 0);
        check((r(0xe) & 0xc000u) == (high ? 0u : 0x8000u), "SDSC/SDHC OCR negotiation");
        cmd(55, 0);
        cmd(41, 0x40000000);
        check((r(0xe) & 0xc000u) == (high ? 0xc000u : 0x8000u), "HCS/CCS negotiation");
        cmd(9, 0x10000);
        const auto csd_structure = r(0x1a) >> 6;
        if (high) {
            const u32 c_size = ((r(0x12) & 0x3fffu) << 8) | (r(0x10) >> 8);
            check(csd_structure == 1 && (u64(c_size) + 1) * 512 * 1024 == size,
                  "SDHC CSD v2 capacity");
        } else {
            const u32 c_size = ((r(0x14) & 3u) << 10) | (r(0x12) >> 6);
            const u32 read_len = (r(0x14) >> 8) & 0x0fu;
            const u32 mult = (r(0x10) >> 7) & 7u;
            check(csd_structure == 0 &&
                      (u64(c_size) + 1) * (u64{1} << (read_len + mult + 2)) == size,
                  "Large SDSC CSD v1 capacity");
        }
        cmd(7, 0x10000);
        w(0x26, 512);
        const auto last = high ? u32(size / 512 - 1) : u32(size - 512);
        cmd(24, last);
        for (unsigned i = 0; i < 256; ++i)
            w(0x30, u16(i ^ 0x55aa));
        check(card.sectors_written() == 1 && card.modified(), "Last sector write");
        cmd(17, last);
        for (unsigned i = 0; i < 256; ++i)
            check(r(0x30) == (i ^ 0x55aa), "Last sector round trip");
        cmd(17, high ? last + 1 : last + 512);
        check(r(0x1e) & 8, "Read beyond media refused");
        std::array<u8, 512> zero{};
        media.read(size - 512, zero);
        check(std::ranges::all_of(zero, [](u8 v) { return v == 0; }), "COW original unchanged");
        const auto* changed = card.sparse_image();
        check(changed && changed->digest() != media.digest(), "Changed sparse identity");
        auto clone = *changed;
        check(clone.write(size - 512, zero) && clone.digest() == media.digest(),
              "Clearing last nonzero page restores canonical identity");
    }
    fails([] { (void)SparseSdImage::formatted(3 * gib); });
    std::cout << "PASS sparse SDSC/SDHC geometry, negotiation, last-sector addressing, COW\n";
}
int main() {
    try {
        std::vector<u8> rom(gii_sh4a.flash_bytes, 0xff);
        std::copy_n("CASIOWIN", 8, rom.begin() + 0x10000);
        std::vector<u8> image(SdController::image_size);
        for (unsigned i = 0; i < 1024; ++i)
            image[i] = u8(i * 17 + 3);
        Machine m(rom, false, NorProfile{});
        fails([&] { m.attach_sd(std::span<const u8>(image).first(1)); });
        m.attach_sd(image);
        image[0] ^= 0xff;
        check(m.sd()->image()[0] == 3, "media copy");
        fails([&] { m.attach_sd({}); });
        auto w = [&](u32 a, u16 v) { m.write(SdController::base + a, 2, v); };
        auto r = [&](u32 a) { return m.read(SdController::base + a, 2); };
        w(0, 0);
        w(0, 55);
        w(0, 41);
        w(0, 2);
        w(0, 3);
        w(4, 0);
        w(6, 1);
        w(0, 7);
        w(4, 0);
        w(6, 0);
        w(0x26, 512);
        w(0, 17);
        check((r(0x1c) & 0x21) == 0x21 && (r(0x1e) & 0x100), "read ready");
        for (unsigned i = 0; i < 512; i += 2)
            check(r(0x30) == (u32(u8(i * 17 + 3)) << 8 | u8((i + 1) * 17 + 3)), "FIFO endian");
        check((r(0x1c) & 4) && !(r(0x1e) & 0x100), "read completion");
        fails([&] { r(0x30); });
        w(0xa, 2);
        w(0, 18);
        for (unsigned i = 0; i < 1024; i += 2)
            check(r(0x30) == (u32(u8(i * 17 + 3)) << 8 | u8((i + 1) * 17 + 3)), "multiple sectors");
        check(m.sd()->sectors_read() == 3, "read counts");
        w(0, 17);
        check(m.sd()->sectors_read() == 3, "Queued read is not a completed sector");
        (void)r(0x30);
        w(0, 12);
        check(!m.sd()->busy() && m.sd()->sectors_read() == 3,
              "Stop does not count a partially read sector");
        w(0xa, 2);
        w(0, 18);
        for (unsigned i = 0; i < 257; ++i)
            (void)r(0x30);
        check(m.sd()->sectors_read() == 4, "Only the completed sector is counted");
        w(0, 12);
        check(!m.sd()->busy() && m.sd()->sectors_read() == 4,
              "Multiblock stop preserves the completed-sector count");
        w(0, 24);
        check(r(0x1e) & 8, "write rejection");
        fails([&] { w(0x30, 0); });
        w(4, 0xff00);
        w(6, 0xffff);
        w(0, 17);
        check(r(0x1e) & 8, "out of range rejected");
        for (u32 i = 0; i < 1100; ++i) {
            w(4, u16(i));
            w(6, 0);
            w(0, 13);
        }
        check(m.sd()->trace().size() == 1024 && m.sd()->trace().front().arg == 76 &&
                  m.sd()->trace().back().arg == 1099,
              "Recent SD history retains final commands after long transfers");
        auto fresh = m.cold_restart();
        check(fresh->sd()->image()[0] == 3 && fresh->sd()->sectors_read() == 0 &&
                  fresh->sd()->trace().empty(),
              "restart card preserved and reset");
        Machine empty(rom, false, NorProfile{});
        constexpr u32 pint_status_d = 0xa40501fa;
        check(empty.read(pint_status_d, 1) & 1, "Empty socket detect before SDHI access");
        empty.attach_sd({});
        empty.write(SdController::base, 2, 8);
        check(!(empty.read(SdController::base + 0x1c, 2) & 0x20) &&
                  (empty.read(SdController::base + 0x1e, 2) & 0x40),
              "no card");
        check(empty.read(pint_status_d, 1) & 1, "Empty controller detect");
        empty.configure_sd(image, false);
        check(!(empty.read(pint_status_d, 1) & 1), "Read-only card asserts active-low detect");
        check(empty.read(SdController::base + 0x1c, 2) & 0x20, "SDHI sees inserted card");
        empty.configure_sd({}, false);
        check((empty.read(pint_status_d, 1) & 1) &&
                  !(empty.read(SdController::base + 0x1c, 2) & 0x20),
              "Ejection releases detect and clears SDHI card-present bit");
        empty.configure_sd(image, true);
        check(!(empty.read(pint_status_d, 1) & 1), "Reinsertion asserts detect again");
        // Verify a formatted image and writable block transactions, including
        // multi-block transfer and a stop in the middle of a sector.
        const auto formatted = make_sd_image();
        check(formatted.size() == SdController::image_size && formatted[510] == 0x55 &&
                  formatted[511] == 0xaa && formatted[32 * 512 + 510] == 0x55 &&
                  formatted[32 * 512 + 511] == 0xaa,
              "FAT16 MBR and boot signatures");
        for (const auto mib : {16u, 32u, 64u, 128u}) {
            const auto size = std::size_t(mib) * 1024 * 1024;
            const auto disk = make_sd_image(size);
            const auto le16 = [&](std::size_t offset) {
                return u32(disk[offset]) | (u32(disk[offset + 1]) << 8);
            };
            const auto le32 = [&](std::size_t offset) {
                return le16(offset) | (le16(offset + 2) << 16);
            };
            constexpr std::size_t boot = 32 * 512;
            const auto sectors = le16(boot + 19) ? le16(boot + 19) : le32(boot + 32);
            const auto clusters = (sectors - 1 - 2 * le16(boot + 22) - 32) / disk[boot + 13];
            check(disk.size() == size && sectors + 32 == size / 512 && le32(458) == sectors &&
                      clusters >= 4085 && clusters < 65525 && le16(boot + 22) * 256 >= clusters + 2,
                  "Variable FAT16 partition geometry");
            SdController card(disk);
            card.write(0, 2, 9);
            const auto csd_hi = card.read(0x14, 2);
            const auto csd_lo = card.read(0x12, 2);
            const auto c_size = ((csd_hi & 3u) << 10) | (csd_lo >> 6);
            check((c_size + 1) * 32768u == size, "CSD capacity matches image");
        }
        fails([] { (void)make_sd_image(1024); });
        Machine rw(rom, false, NorProfile{});
        rw.attach_sd(formatted, true);
        auto ww = [&](u32 a, u16 v) { rw.write(SdController::base + a, 2, v); };
        auto rr = [&](u32 a) { return rw.read(SdController::base + a, 2); };
        ww(0, 55);
        ww(0, 41);
        ww(4, 0);
        ww(6, 1);
        ww(0, 7);
        ww(6, 0);
        ww(4, 0x2000);
        ww(0x26, 512);
        ww(0, 24);
        check((rr(0x1c) & 0x80) && (rr(0x1e) & 0x280) == 0x280, "Writable card ready");
        for (unsigned i = 0; i < 256; ++i)
            ww(0x30, u16(0xa500u + i));
        check(rw.sd()->modified() && rw.sd()->sectors_written() == 1 && (rr(0x1c) & 4) &&
                  !(rr(0x1e) & 0x200),
              "Single sector write complete");
        ww(0, 17);
        for (unsigned i = 0; i < 256; ++i)
            check(rr(0x30) == 0xa500u + i, "Write then read exact data");
        ww(4, 0x2200);
        ww(0xa, 2);
        ww(0, 25);
        for (unsigned i = 0; i < 256; ++i)
            ww(0x30, 0xcafe);
        ww(0x30, 0x1234);
        ww(0, 12);
        check(rw.sd()->sectors_written() == 2 && rw.sd()->image()[0x2200] == 0xca &&
                  rw.sd()->image()[0x2400] == formatted[0x2400],
              "Stop discards partial block");
        auto rw_fresh = rw.cold_restart();
        check(rw_fresh->sd()->modified() && rw_fresh->sd()->writable() &&
                  std::ranges::equal(rw.sd()->image(), rw_fresh->sd()->image()),
              "Writable card persists across restart");
        rw_fresh->mark_sd_saved();
        check(!rw_fresh->sd()->modified(), "Export clears dirty state");
        sparse_cards();
        captured_fat12();
        cg_fat12();
        std::cout
            << "SDHI read-only, writable, FAT16, multiblock and interrupted write tests passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
