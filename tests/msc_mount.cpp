#include "../frontend/cli/msc_mount.hpp"
#include "emu98/msc_mount.hpp"
#include "emu98/sd_catalog.hpp"
#include "emu98/sd_file.hpp"
#include <algorithm>
#include <array>
#include <fstream>
#include <iostream>
#include <random>

using namespace emu98;
namespace {
void check(bool condition, const char* message) {
    if (!condition)
        throw Fault(message);
}
template <class F> void rejects(F f) {
    try {
        f();
    } catch (const Fault&) {
        return;
    }
    throw Fault("Expected refusal");
}
struct TempDir {
    std::filesystem::path path;
    TempDir() {
        const auto root = std::filesystem::temp_directory_path();
        std::random_device random;
        for (int i = 0; i < 10; ++i) {
            path = root / ("emu98-msc-mount-" + std::to_string(random()));
            if (std::filesystem::create_directory(path))
                return;
        }
        throw Fault("Could not create MSC mount test directory");
    }
    ~TempDir() {
        std::error_code ignored;
        std::filesystem::remove_all(path, ignored);
    }
};
void put(std::span<u8> data, std::size_t offset, u32 value, unsigned count) {
    for (unsigned i = 0; i < count; ++i)
        data[offset + i] = u8(value >> (8 * i));
}
std::vector<u8> fixture() {
    // Synthetic GIII-size partitioned FAT12 disk; no ROM or proprietary data.
    std::vector<u8> disk(6177 * 512);
    disk[510] = 0x55;
    disk[511] = 0xaa;
    disk[447] = 1;
    disk[448] = 1;
    disk[450] = 1;
    disk[452] = 28;
    disk[453] = 212;
    put(disk, 454, 29, 4);
    put(disk, 458, 6148, 4);
    auto boot = std::span(disk).subspan(29 * 512, 512);
    boot[0] = 0xeb;
    boot[1] = 0x3c;
    boot[2] = 0x90;
    std::copy_n("MSDOS5.0", 8, boot.begin() + 3);
    put(boot, 11, 512, 2);
    boot[13] = 8;
    put(boot, 14, 5, 2);
    boot[16] = 2;
    put(boot, 17, 512, 2);
    put(boot, 19, 6148, 2);
    boot[21] = 0xf8;
    put(boot, 22, 3, 2);
    put(boot, 24, 29, 2);
    put(boot, 26, 1, 2);
    put(boot, 28, 29, 4);
    boot[36] = 0x80;
    boot[38] = 0x29;
    std::copy_n("EMU98 TEST FAT12   ", 19, boot.begin() + 43);
    boot[510] = 0x55;
    boot[511] = 0xaa;
    for (const auto lba : {34u, 37u}) {
        disk[lba * 512] = 0xf8;
        disk[lba * 512 + 1] = 0xff;
        disk[lba * 512 + 2] = 0xff;
    }
    const std::array<SdEditRequest, 5> initial{{
        {SdEdit::create_directory, {u"@MainMem"}, {}, {}, {}},
        {SdEdit::import_file, {u"@MainMem", u"A.g1m"}, {}, {1, 2, 3}, {}},
        {SdEdit::create_directory, {u"Old"}, {}, {}, {}},
        {SdEdit::import_file, {u"Old", u"Child.txt"}, {}, {4, 5}, {}},
        {SdEdit::import_file, {u"Replace.txt"}, {}, {6, 7}, {}},
    }};
    return edit_fat_image(disk, initial);
}
std::vector<u8> get(std::span<const u8> disk, const std::vector<std::u16string>& path) {
    return read_fat_image_file(disk, path);
}
void reconcile(const std::vector<u8>& original, const std::filesystem::path& vhd) {
    check(merge_msc_mount_image(original, original) == original, "Unchanged mount must be a no-op");
    std::vector<SdEditRequest> many;
    for (u8 i = 0; i < 65; ++i) {
        const auto name = "F" + std::to_string(i) + ".TXT";
        many.push_back(
            {SdEdit::import_file, {std::u16string(name.begin(), name.end())}, {}, {i}, {}});
    }
    const auto batch = merge_msc_mount_image(original, edit_fat_image(original, many));
    check(get(batch, {u"F64.TXT"}) == std::vector<u8>{64}, "Mount omitted files after edit 64");
    const std::array<SdEditRequest, 8> host_edits{{
        {SdEdit::remove, {u"Old", u"Child.txt"}, {}, {}, 2},
        {SdEdit::remove, {u"Old"}, {}, {}, {}, true},
        {SdEdit::remove, {u"Replace.txt"}, {}, {}, 2},
        {SdEdit::import_file, {u"Replace.txt"}, {}, {8, 9, 10}, {}},
        {SdEdit::create_directory, {u"New Folder"}, {}, {}, {}},
        {SdEdit::import_file, {u"New Folder", u"long name.py"}, {}, {11, 12}, {}},
        {SdEdit::create_directory, {u"System Volume Information"}, {}, {}, {}},
        {SdEdit::import_file, {u"System Volume Information", u"IndexerVolumeGuid"}, {}, {13}, {}},
    }};
    auto edited = edit_fat_image(original, host_edits);
    edited[440] = 0xa5;           // Host MBR signature must never reach the guest.
    edited[29 * 512 + 39] = 0x5a; // Volume ID is host-only metadata as well.
    write_msc_mount_image(vhd, original);
    check(std::filesystem::file_size(vhd) == original.size() + 512, "Fixed VHD size");
    check(read_msc_mount_image(vhd, original.size()) == original, "Exact VHD round trip");
    rejects([&] { write_msc_mount_image(vhd, original); });
    rejects([&] { (void)FileSdImage::open(vhd, false); });
    {
        std::fstream host(vhd, std::ios::binary | std::ios::in | std::ios::out);
        host.write(reinterpret_cast<const char*>(edited.data()), std::streamsize(edited.size()));
        host.flush();
        check(bool(host), "Host staging disk edit");
    }
    const auto result = merge_msc_mount_image(original, read_msc_mount_image(vhd, original.size()));
    check(result[440] == original[440] && result[29 * 512 + 39] == original[29 * 512 + 39],
          "Guest geometry and volume metadata remain original");
    check(get(result, {u"@MainMem", u"A.g1m"}) == std::vector<u8>({1, 2, 3}),
          "Main Memory preserved");
    check(get(result, {u"Replace.txt"}) == std::vector<u8>({8, 9, 10}), "File replacement");
    check(get(result, {u"New Folder", u"long name.py"}) == std::vector<u8>({11, 12}),
          "New nested file");
    const auto entries = inspect_fat_image(result).entries;
    check(entries.size() == 3 && std::ranges::none_of(entries,
                                                      [](const auto& entry) {
                                                          return entry.name == u"Old" ||
                                                                 entry.name ==
                                                                     u"System Volume Information";
                                                      }),
          "Removed directory and filtered host-generated metadata");
    auto invalid = edited;
    invalid[454] ^= 1;
    rejects([&] { (void)merge_msc_mount_image(original, invalid); });
    invalid = edited;
    invalid[29 * 512 + 13] = 4;
    rejects([&] { (void)merge_msc_mount_image(original, invalid); });
    const SdEditRequest forbidden{SdEdit::remove, {u"@MainMem", u"A.g1m"}, {}, {}, 3};
    invalid = edit_fat_image(original, std::span(&forbidden, 1));
    rejects([&] { (void)merge_msc_mount_image(original, invalid); });
    rejects([&] { (void)merge_msc_mount_image(original, edited, [] { return true; }); });
    rejects([&] { (void)read_msc_mount_image(vhd, original.size() + 512); });
    // A damaged container is not a logical disk.
    {
        std::fstream host(vhd, std::ios::binary | std::ios::in | std::ios::out);
        host.seekp(std::streamoff(original.size()));
        host.put('x');
    }
    rejects([&] { (void)read_msc_mount_image(vhd, original.size()); });
}
void retry_mount(bool resume) {
    const auto original = fixture();
    std::filesystem::path staging;
    unsigned prompts = 0, errors = 0, attempts = 0;
    auto live = original;
    MscMountReview review;
    review.apply = [&](const std::vector<u8>& edited) {
        ++attempts;
        live = merge_msc_mount_image(original, edited);
    };
    review.retry = [&](const std::exception&) {
        ++errors;
        check(live == original && std::filesystem::exists(staging),
              "Verification failure must keep the guest intact and VHD available");
        check(errors <= 2, "Unexpected additional mount retry");
        return resume;
    };
    const auto result = edit_host_msc_disk(
        {}, original, true,
        [&](const auto& path) {
            ++prompts;
            constexpr auto geometry = 29 * 512 + 24;
            if (prompts == 1) {
                staging = path;
                const SdEditRequest add{SdEdit::import_file, {u"Saved.txt"}, {}, {42}, {}};
                const auto disk = read_msc_mount_image(path, original.size());
                auto edited = edit_fat_image(disk, std::span(&add, 1));
                edited[geometry] ^= 1;
                std::fstream file(path, std::ios::binary | std::ios::in | std::ios::out);
                file.write(reinterpret_cast<const char*>(edited.data()),
                           std::streamsize(edited.size()));
                if (resume)
                    file.put('x'); // First reject the VHD footer, before FAT validation.
                file.close();
                check(bool(file), "Write staged edits");
            } else {
                check(path == staging && prompts <= 3, "Retry must reopen the same VHD");
                const bool footer = prompts == 2;
                if (!footer) {
                    const auto disk = read_msc_mount_image(path, original.size());
                    check(get(disk, {u"Saved.txt"}) == std::vector<u8>{42},
                          "Unrelated edits survived failed verification");
                }
                std::fstream file(path, std::ios::binary | std::ios::in | std::ios::out);
                file.seekp(footer ? std::streamoff(original.size()) : std::streamoff(geometry));
                file.put(footer ? 'c' : char(original[geometry]));
                file.close();
                check(bool(file), "Correct staging disk");
            }
            return true;
        },
        u"Test", 1, review);
    check(!std::filesystem::exists(staging), "Staged VHD cleaned after retry or discard");
    if (resume)
        check(result && prompts == 3 && attempts == 2 && errors == 2 &&
                  get(live, {u"Saved.txt"}) == std::vector<u8>{42},
              "Both container and FAT validation can be corrected");
    else
        check(!result && prompts == 1 && attempts == 1 && errors == 1 && live == original,
              "Discard after failed validation preserves guest");
}
void mount_cycle(const std::filesystem::path& directory, bool manual) {
    const auto original = fixture();
    const auto edit = [&](const std::filesystem::path& path, bool apply) {
        bool called = false;
        auto result = edit_host_msc_disk(
            path, original, manual,
            [&](const auto& location) {
                check(!called, "Unexpected repeated mount callback");
                called = true;
                if (manual) {
                    check(location == std::filesystem::absolute(path), "Manual staging path");
                    const SdEditRequest request{
                        SdEdit::import_file, {u"Mount check.py"}, {}, {65, 66}, {}};
                    const auto staged = read_msc_mount_image(location, original.size());
                    const auto disk = edit_fat_image(staged, std::span(&request, 1));
                    std::fstream file(location, std::ios::binary | std::ios::in | std::ios::out);
                    file.write(reinterpret_cast<const char*>(disk.data()),
                               std::streamsize(disk.size()));
                    file.close();
                    check(bool(file), "Manual staged write");
                } else {
                    check(location == location.root_path() && location.has_root_name(),
                          "Native mount did not return a drive root");
                    std::ifstream marker(location / "Replace.txt", std::ios::binary);
                    check(marker.get() == 6 && marker.get() == 7 && marker.peek() == EOF,
                          "Windows did not mount our synthetic FAT12 volume");
                    marker.close();
                    const auto target = location / "Mount check.py";
                    check(!std::filesystem::exists(target), "Unexpected preexisting host file");
                    std::ofstream file(target, std::ios::binary);
                    file.write("AB", 2);
                    file.close();
                    check(bool(file), "Windows drive write failed");
                }
                return apply;
            },
            u"fx-9860GIII", 1);
        check(called && result.has_value() == apply, "Apply/discard decision");
        check(!std::filesystem::exists(path), "Staging VHD survived detachment");
        if (!apply)
            return;
        const auto& detached = *result;
        const std::string label = "9860GIII(1)";
        check(std::ranges::equal(std::span(detached).subspan(29 * 512 + 43, 11), label),
              "Boot record label preserves instance ID");
        bool found = false;
        for (std::size_t pos = 40 * 512; pos < 72 * 512 && detached[pos]; pos += 32)
            if (detached[pos + 11] == 8 && detached[pos] != 0xe5) {
                check(!found && std::ranges::equal(std::span(detached).subspan(pos, 11), label),
                      "Unexpected duplicate FAT label");
                found = true;
            }
        check(found, "Explorer reads the FAT root volume label");
        const auto merged = merge_msc_mount_image(original, detached);
        check(get(merged, {u"Mount check.py"}) == std::vector<u8>{65, 66} &&
                  get(merged, {u"@MainMem", u"A.g1m"}) == std::vector<u8>{1, 2, 3},
              "Mounted file data or protected directory changed");
    };
    edit(directory / "commit.vhd", true);
    edit(directory / "discard.vhd", false);
    if (manual) {
        const auto one = reserve_msc_mount_id();
        const auto two = reserve_msc_mount_id();
        check(*one != *two, "Two calculator instances shared a mount ID");
        for (const auto number : {*one, *two}) {
            const auto filename =
                std::filesystem::path(u"计算器") / (std::to_string(number) + ".vhd");
            std::filesystem::create_directories(directory / filename.parent_path());
            const auto edited = edit_host_msc_disk(
                directory / filename, original, true,
                [&](const auto& vhd) {
                    const auto staged = read_msc_mount_image(vhd, original.size());
                    const auto offset = 29 * 512 + 43;
                    const std::string label(staged.begin() + offset, staged.begin() + offset + 11);
                    const auto suffix = "(" + std::to_string(number) + ")";
                    check(label.find(suffix) != std::string::npos && label.front() != '(',
                          "A Unicode ROM name lost its instance suffix");
                    return true;
                },
                u"图形计算器", number);
            check(edited && *edited == original, "An untouched mount changed the calculator");
        }
        auto full = original;
        // Occupied root slots must never be sacrificed for a display name.
        constexpr std::size_t root = 40 * 512;
        for (std::size_t pos = root; pos < 72 * 512; pos += 32) {
            full[pos] = 'A';
            full[pos + 11] = 0x20;
        }
        const auto before = full;
        const std::array<u8, 11> tag{'T', 'E', 'S', 'T', '(', '9', ')', ' ', ' ', ' ', ' '};
        label_fat_image(full, tag);
        check(std::ranges::equal(std::span(full).subspan(root), std::span(before).subspan(root)),
              "A full FAT root lost a file to the host label");
        auto dbcs = original;
        std::size_t free_slot = root;
        while (free_slot < 72 * 512 && dbcs[free_slot] && dbcs[free_slot] != 0xe5)
            free_slot += 32;
        const std::array<u8, 11> oem{0xe5, 0x61, '(', '1', ')', ' ', ' ', ' ', ' ', ' ', ' '};
        label_fat_image(dbcs, oem);
        check(free_slot < 72 * 512 && dbcs[free_slot] == 5 && dbcs[free_slot + 1] == 0x61 &&
                  dbcs[29 * 512 + 43] == 0xe5,
              "An OEM lead byte must not mark the volume label as deleted");
        std::filesystem::path scratch;
        try {
            (void)edit_host_msc_disk(
                {}, original, true,
                [&](const auto& path) -> bool {
                    scratch = path;
                    check(std::filesystem::exists(path), "Missing staging image");
                    throw Fault("Cancelled");
                },
                u"failure", 42);
        } catch (const Fault&) {
        }
        check(!scratch.empty() && !std::filesystem::exists(scratch),
              "Temporary image survived an exception");
        const auto& first = original;
        const auto unchanged = edit_host_msc_disk(
            directory / "renamed.vhd", first, true,
            [&](const auto& vhd) {
                const auto staged = read_msc_mount_image(vhd, original.size());
                const auto label = std::span(staged).subspan(29 * 512 + 43, 11);
                check(std::ranges::equal(label, std::string_view("A(23)      ")),
                      "Hostile label characters were not removed");
                check(merge_msc_mount_image(first, staged) == first,
                      "Host label propagated to guest");
                return true;
            },
            u"a:/?*", 23);
        check(unchanged && *unchanged == first, "A label alone must never cause a writeback");
    }
}
} // namespace
int main(int argc, char** argv) {
    try {
        TempDir temp;
        if (argc == 2 && std::string_view(argv[1]) == "--windows-vhd") {
            mount_cycle(temp.path, false);
            std::cout << "Windows native VHD apply and discard passed\n";
            return 0;
        }
        check(argc == 1, "Unknown MSC test argument");
        mount_cycle(temp.path, true);
        retry_mount(false);
        retry_mount(true);
        reconcile(fixture(), temp.path / "staging.vhd");
        std::cout << "MSC mount fixed VHD, file reconciliation and atomic refusal tests passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
