#include "emu98/session.hpp"
#include "../core/storage_usage.hpp"

#include <algorithm>
#include <iostream>
#include <utility>

using namespace emu98;
namespace {
void require(bool value, const char* message) {
    if (!value)
        throw Fault(message);
}

template <typename F> void rejects(F&& operation) {
    try {
        operation();
    } catch (const Fault&) {
        return;
    }
    throw Fault("Expected refusal");
}

std::vector<u8> fixture() {
    std::vector<u8> image(gii_sh4a.flash_bytes, u8{0xff});
    std::copy_n("CASIOWIN", 8, image.begin() + 0x10000);
    constexpr std::array<u8, 8> code{0xe0, 2, 0x70, 3, 0xaf, 0xfe, 0, 9};
    std::copy(code.begin(), code.end(), image.begin());
    return image;
}
void allocation_usage_test() {
    auto image = fixture();
    const auto put16 = [&](std::size_t offset, u32 value) {
        image[offset] = u8(value >> 8);
        image[offset + 1] = u8(value);
    };
    const auto put32 = [&](std::size_t offset, u32 value) {
        put16(offset, value >> 16);
        put16(offset + 2, value & 0xffffu);
    };
    constexpr u32 base = 0x270000, capacity = 1536u * 1024u;
    for (u32 i = 0; i < 25; ++i) {
        const auto pos = base + i * 32;
        put16(pos, 0x4200);
        put16(pos + 2, i + 1);
        put32(pos + 4, base + i * 65536);
        if (i < 2)
            put32(pos + 8, i ? 1u : 0x00ff0001u);
    }
    put32(base + 65536 - 32, 0x01000001);
    StorageCatalog catalog{{}, capacity, {}};
    require(detail::obsolete_storage_bytes(image, catalog) == u32{0}, "Empty Bfile table");
    const auto extent = [&](u32 offset, u32 parent, u32 start, u32 length) {
        put16(offset, 0x5130);
        put16(offset + 4, 0x0120);
        put16(offset + 6, parent);
        put16(offset + 10, 1);
        put16(offset + 12, 1);
        put16(offset + 14, 1);
        put16(offset + 16, start);
        put16(offset + 18, length - 1);
    };
    const auto first = base + 25 * 32;
    put16(first, 0x0120);
    put16(first + 2, 0);
    extent(first + 32, 7, 0, 8193);
    put16(first + 64, 0x5120);
    put16(first + 66, 7);
    extent(first + 96, 7, 8208, 777);
    catalog.entries.push_back({{}, "LIVE.BIN", 777});
    catalog.free_bytes = capacity - 8992;
    require(detail::obsolete_storage_bytes(image, catalog) == u32{8208},
            "Deleted record and reused file ID counted independently");
    // Map the original native catalog path, not just its length, to the
    // occupied physical block. Dead records can reuse the live file ID.
    constexpr std::string_view filename = "LIVE.BIN";
    for (std::size_t i = 0; i < filename.size(); ++i)
        put16(first + 64 + 8 + i * 2, u8(filename[i]));
    std::vector<u8> payload(777);
    for (std::size_t i = 0; i < payload.size(); ++i)
        payload[i] = u8(i * 37);
    std::ranges::copy(payload, image.begin() + base + 65536 + 8208);
    const auto contents = detail::storage_contents(image, catalog);
    require(contents && contents->at("LIVE.BIN") == payload,
            "Exact native file contents mapped to its physical extent");
    const auto view = detail::inspect_bfile(image);
    require(view && view->catalog.free_bytes == 23u * 65536 - 8208 - 784 &&
                view->files == *contents && view->catalog.obsolete_bytes == u32{8208},
            "Bfile read-only view includes dead allocation and rounds to 16 bytes");
    catalog.entries.front().name = "WRONG.BIN";
    require(!detail::storage_contents(image, catalog), "Reject mismatched native filename");
    catalog.entries.front().name = "LIVE.BIN";
    image[base + 65536 + 8208] ^= 1;
    const auto changed = detail::storage_contents(image, catalog);
    require(changed && *changed != *contents, "Detect same-size payload changes");
    image[base + 65536 + 8208] ^= 1;
    ++catalog.entries.front().size;
    require(!detail::obsolete_storage_bytes(image, catalog), "Reject inconsistent native sizes");
    --catalog.entries.front().size;
    put16(first + 96 + 16, 8192);
    require(!detail::obsolete_storage_bytes(image, catalog), "Reject overlapping extents");
    require(!detail::inspect_bfile(image), "Never export overlapping Bfile extents");
}
} // namespace

int main() {
    try {
        allocation_usage_test();
        require(projected_program_filename("\xe2\x88\x92\xe2\x88\x92ITOS00") ==
                        "_-__-_ITOS00.g1m" &&
                    projected_program_filename("--ITOS00") == "--ITOS00.g1m",
                "Projected filenames must distinguish native minus and ASCII hyphen");
        require(projected_program_filename(" SPHERE2") == "_s_SPHERE2.g1m" &&
                    projected_program_filename("NUM AI") == "NUM AI.g1m" &&
                    projected_program_filename("1  ") == "1 _s_.g1m",
                "Only the outermost spaces in projected program names are escaped");
        rejects([] { (void)projected_program_filename("123456789"); });
        const auto image = fixture();
        Session empty;
        require(!empty.loaded() && !empty.flash_modified(), "Empty session");
        rejects([&] { empty.run(1); });
        Session first(std::make_unique<Machine>(image));
        Session second(std::make_unique<Machine>(image));
        auto& m = first.machine();
        const auto before = m.status_json();
        const auto bytes = first.read_array(0xa0000000, 4);
        require(bytes == std::vector<u8>({0xe0, 2, 0x70, 3}), "Read-only array inspection");
        require(m.status_json() == before, "Inspector must not mutate machine");
        rejects([&] { first.read_array(0xffffffff, 2); });
        rejects([&] { first.read_array(0xa44b0000, 1); });
        m.set_breakpoint(0xa0000000);
        first.run(10);
        require(m.cpu.cycles == 0 && m.at_breakpoint(), "Execution stop");
        first.step_cycle();
        require(m.cpu.r[0] == 2 && m.cpu.cycles == 1 && m.breakpoint_address() == 0xa0000000u,
                "Step bypasses and restores breakpoint");
        first.step_cycle();
        require(m.cpu.r[0] == 5 && m.cpu.cycles == 2, "Second instruction");
        m.write(0x88001000, 4, 0x12345678);
        require(second.machine().peek(0x88001000, 4) == 0 && second.machine().cpu.cycles == 0,
                "Independent sessions");
        const auto state = m.status_json();
        const auto flash = sha256(m.flash_image());
        const std::array<StorageFile, 1> invalid{{{"TEST.G1L", {1, 2, 3}}}};
        // A structurally admitted synthetic image has no native USB firmware.
        // Exercise the bounded cold-read refusal here, not in the TSan runtime test.
        rejects([&] { first.export_storage("TEST.G1A"); });
        rejects([&] { first.import_storage(invalid); });
        rejects([&] { first.edit_storage(StorageEdit::optimize, {}, [] { return true; }); });
        rejects([&] { first.replace(nullptr); });
        require(first.machine().status_json() == state &&
                    sha256(first.machine().flash_image()) == flash,
                "Transactional refusal preserves session");
        first.restart();
        require(first.machine().cpu.cycles == 0 && !first.machine().breakpoint_address() &&
                    !first.flash_modified(),
                "Cold restart");
        first.mark_flash_saved();
        require(!first.flash_modified(), "Saved flash baseline");
        std::cout << "Independent session and inspection tests passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
