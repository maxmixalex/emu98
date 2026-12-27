// Opt-in owned-ROM test. Only synthetic files are exported; input ROMs are never written.
#include "emu98/session.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <fstream>
#include <iostream>

using namespace emu98;
namespace {
void require(bool condition, const char* message) {
    if (!condition)
        throw Fault(message);
}
std::vector<u8> load_rom(const char* path) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    require(file && file.tellg() == gii_sh4a.flash_bytes, "Expected a complete owned flash image");
    std::vector<u8> data(gii_sh4a.flash_bytes);
    file.seekg(0);
    require(bool(file.read(reinterpret_cast<char*>(data.data()), data.size())), "Read owned image");
    return data;
}
std::vector<u8> sample(std::size_t size, unsigned seed) {
    std::vector<u8> data(size);
    for (std::size_t i = 0; i < size; ++i)
        data[i] = u8(i * 53 + seed);
    return data;
}
void clean(const Machine& m) {
    const auto nor = m.nor_status();
    require(m.cpu.illegal == 0 && m.cpu.exceptions == 0 && nor && !nor->busy && !nor->rejected,
            "Unexpected native execution or NOR state");
}
void stage(Machine& m, const std::string& root, const std::string& nested,
           const std::vector<u8>& first, const std::vector<u8>& second) {
    m.enable_usb();
    m.run(40'000'000);
    m.usb_connect(true);
    m.run(20'000'000);
    m.key("F1");
    m.run(12'000'000);
    for (unsigned i = 0; i < 48 && !m.usb()->ready(); ++i)
        m.run(1'000'000);
    auto host = m.usb_host();
    host.enumerate();
    host.put(root, first);
    host.mkdir("E98BATCH");
    host.put(nested, second);
    host.put("E98EXTRA.BIN", first);
    host.end();
    m.usb_connect(false);
    m.run(20'000'000);
    clean(m);
}
template <class F> void refuse(F operation) {
    try {
        operation();
    } catch (const Fault&) {
        return;
    }
    throw Fault("Expected storage edit refusal");
}
void test(const char* path, bool rename_only) {
    const auto rom = load_rom(path);
    const auto identity = identify_rom(rom);
    require(identity.reference_bootcode &&
                (identity.os_version == "02.02.0201" || identity.os_version == "02.05.0201"),
            "Batch regression requires recognized 2.02 or 2.05 firmware");
    const std::string root = "E98BTCH.BIN", nested = "E98BATCH/E98BTCH.BIN";
    const auto first = sample(777, 17), second = sample(8193, 91);
    Machine staged(rom, false, NorProfile{});
    stage(staged, root, nested, first, second);
    const auto flash = staged.flash_image();
    require(std::equal(rom.begin(), rom.begin() + 0x250000, flash.begin()), "Boot/OS unchanged");
    Session browser(std::make_unique<Machine>(flash), rom);
    browser.run(40'000'000);
    const auto before = browser.save_snapshot();
    // Directory records have an empty filename, and must not be treated as files.
    const auto has_directory = [](const StorageCatalog& listing, const std::string& name) {
        return std::ranges::any_of(listing.entries, [&](const UsbEntry& entry) {
            return entry.directory == name && entry.name.empty() && entry.size == 0;
        });
    };
    if (rename_only) {
        // Targeted import and rename exercise both verified firmware versions.
        const std::vector<StorageFile> imports{{"E98BTCH.G1L", first}, {"E98RES.G1N", second}};
        auto initial = imports;
        initial.front().data = {0x00, 0xff, 0x42};
        browser.import_storage(initial, "E98BATCH");
        browser.run(40'000'000);
        const std::array<std::string, 1> approved{imports.front().name};
        browser.import_storage(std::span(imports).first(1), "E98BATCH", {}, approved);
        const std::array<std::string, 2> imported{"E98BATCH/E98BTCH.G1L", "E98BATCH/E98RES.G1N"};
        const auto readback = browser.export_storage_batch(imported);
        require(readback.size() == 2 && readback[0].data == first && readback[1].data == second &&
                    browser.export_storage(root) == first,
                "Targeted imports preserve directory and bytes");
        browser.run(40'000'000);
        const auto rename_checkpoint = browser.save_snapshot();
        const std::array<std::string, 2> collision{root, "E98EXTRA.BIN"};
        const std::array<std::string, 2> traversal{root, "../BAD.BIN"};
        const std::array<std::string, 2> cross_dir{root, "E98BATCH/OTHER.BIN"};
        const std::array<std::string, 2> bad_folder{"E98BATCH", "../BAD"};
        refuse([&] { browser.import_storage(imports, "E98BATCH"); });
        refuse([&] { browser.import_storage(imports, "MISSING"); });
        refuse([&] { browser.import_storage(imports, "../BAD"); });
        refuse([&] { browser.edit_storage(StorageEdit::rename_file, collision); });
        refuse([&] { browser.edit_storage(StorageEdit::rename_file, traversal); });
        refuse([&] { browser.edit_storage(StorageEdit::rename_file, cross_dir); });
        refuse([&] { browser.edit_storage(StorageEdit::rename_directory, bad_folder); });
        require(browser.save_snapshot() == rename_checkpoint,
                "Refused imports and renames preserve the complete session");
        const std::array<std::string, 2> rename_root{root, "E98NEW.BIN"};
        const auto new_root = browser.edit_storage(StorageEdit::rename_file, rename_root);
        require(std::ranges::none_of(new_root.entries,
                                     [&](const UsbEntry& entry) {
                                         return entry.directory.empty() && entry.name == root;
                                     }) &&
                    browser.export_storage(rename_root[1]) == first,
                "Root rename removes old name and preserves file bytes");
        const std::array<std::string, 2> rename_nested{nested, "E98BATCH/NEW.BIN"};
        browser.edit_storage(StorageEdit::rename_file, rename_nested);
        require(browser.export_storage(rename_nested[1]) == second, "Nested file rename");
        const std::array<std::string, 2> rename_folder{"E98BATCH", "E98REN"};
        const auto folder = browser.edit_storage(StorageEdit::rename_directory, rename_folder);
        require(has_directory(folder, rename_folder[1]) && !has_directory(folder, rename_folder[0]),
                "Folder rename persists without old directory");
        const std::array<std::string, 4> moved{"E98REN/NEW.BIN", "E98REN/E98BTCH.G1L",
                                               "E98REN/E98RES.G1N", "E98EXTRA.BIN"};
        const auto moved_files = browser.export_storage_batch(moved);
        require(moved_files[0].data == second && moved_files[1].data == first &&
                    moved_files[2].data == second && moved_files[3].data == first,
                "Folder rename preserves files and unrelated content");
        const std::array<std::string, 1> empty_dir{"E98TMP"};
        browser.edit_storage(StorageEdit::create_directory, empty_dir);
        const std::array<std::string, 2> rename_empty{"E98TMP", "E98TMP2"};
        const auto empty = browser.edit_storage(StorageEdit::rename_directory, rename_empty);
        require(has_directory(empty, rename_empty[1]) && !has_directory(empty, rename_empty[0]),
                "Empty directory rename persists");
        require(std::equal(rom.begin(), rom.begin() + 0x250000,
                           browser.machine().flash_image().begin()),
                "Rename and targeted import preserve Bootcode and OS");
        browser.load_snapshot(before);
        require(browser.save_snapshot() == before, "Pre-rename snapshot restores original state");
        std::cout << "Native targeted import and file/folder rename passed\n";
        require(load_rom(path) == rom, "Input ROM is unchanged");
        return;
    }
    const auto catalog = browser.storage_catalog();
    const auto contains = [&](const std::string& dir, std::size_t size) {
        return std::ranges::any_of(catalog.entries, [&](const UsbEntry& e) {
            return e.directory == dir && e.name == root && e.size == size;
        });
    };
    require(contains("", first.size()) && contains("E98BATCH", second.size()),
            "Native directory catalog contains both equal-named files");
    using Clock = std::chrono::steady_clock;
    const auto start = Clock::now();
    const auto a = browser.export_storage(root);
    const auto b = browser.export_storage(nested);
    const auto sequential = Clock::now() - start;
    const std::array<std::string, 2> paths{nested, root};
    const auto batch_start = Clock::now();
    const auto files = browser.export_storage_batch(paths);
    const auto batched = Clock::now() - batch_start;
    require(a == first && b == second && files.size() == 2 && files[0].name == nested &&
                files[0].data == second && files[1].name == root && files[1].data == first,
            "Native batch preserves directories, byte contents and requested order");
    require(browser.save_snapshot() == before, "Native batch preserves the whole live session");
    const std::array<std::string, 1> dir{"E98EMPTY"}, nonempty{"E98BATCH"};
    const auto cycles = browser.machine().cpu.cycles;
    const auto created = browser.edit_storage(StorageEdit::create_directory, dir);
    require(has_directory(created, dir.front()) && browser.machine().cpu.cycles > cycles,
            "Empty directory persists and successful edit does not reset the guest");
    require(browser.export_storage(root) == first && browser.export_storage(nested) == second,
            "Directory creation preserves both files");
    browser.run(40'000'000);
    const auto edit_checkpoint = browser.save_snapshot();
    const std::array<std::string, 2> missing{root, "E98MISS.BIN"};
    const std::array<std::string, 2> duplicate{root, root};
    const std::array<std::string, 1> unsafe{"../NO"};
    refuse([&] { browser.edit_storage(StorageEdit::create_directory, dir); });
    refuse([&] { browser.edit_storage(StorageEdit::delete_empty_directory, nonempty); });
    refuse([&] { browser.edit_storage(StorageEdit::delete_files, missing); });
    refuse([&] { browser.edit_storage(StorageEdit::delete_files, duplicate); });
    refuse([&] { browser.edit_storage(StorageEdit::create_directory, unsafe); });
    require(browser.save_snapshot() == edit_checkpoint, "Failed edits preserve complete state");
    const std::array<std::string, 2> delete_paths{nested, "E98EXTRA.BIN"};
    const auto deleted = browser.edit_storage(StorageEdit::delete_files, delete_paths);
    require(has_directory(deleted, nonempty.front()) &&
                std::ranges::none_of(
                    deleted.entries,
                    [&](const UsbEntry& entry) {
                        return (entry.directory == nonempty.front() && !entry.name.empty()) ||
                               (entry.directory.empty() && entry.name == "E98EXTRA.BIN");
                    }) &&
                browser.export_storage(root) == first,
            "Native file deletion preserves the parent directory and root file");
    const auto removed = browser.edit_storage(StorageEdit::delete_empty_directory, nonempty);
    require(!has_directory(removed, nonempty.front()) && has_directory(removed, dir.front()) &&
                browser.export_storage(root) == first,
            "Empty directory deletion preserves other entries");
    const std::array<std::string, 1> root_only{root};
    const auto final = browser.edit_storage(StorageEdit::delete_files, root_only);
    require(std::ranges::none_of(final.entries,
                                 [&](const UsbEntry& entry) {
                                     return entry.directory.empty() && entry.name == root;
                                 }) &&
                has_directory(final, dir.front()),
            "Root file deletion survives cold boot");
    require(
        std::equal(rom.begin(), rom.begin() + 0x250000, browser.machine().flash_image().begin()),
        "Native edits preserve Bootcode and OS");
    browser.load_snapshot(before);
    require(browser.save_snapshot() == before, "Pre-edit snapshot restores the original state");
    require(load_rom(path) == rom, "Input ROM is unchanged");
    std::cout << "Native directory and file management passed; cold persistence and rollback\n";
    std::cout << identity.os_version << " batch export passed; separate reads "
              << std::chrono::duration_cast<std::chrono::milliseconds>(sequential).count()
              << " ms, batch "
              << std::chrono::duration_cast<std::chrono::milliseconds>(batched).count() << " ms\n";
}
} // namespace
int main(int argc, char** argv) {
    try {
        require(argc == 2 || (argc == 3 && std::string_view(argv[2]) == "--rename"),
                "Pass one owned ROM and optional --rename");
        test(argv[1], argc == 3);
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
