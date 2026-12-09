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
    m.run(25'000'000);
    m.usb_connect(true);
    m.run(20'000'000);
    m.key("F1");
    m.run(12'000'000);
    auto host = m.usb_host();
    host.enumerate();
    host.put(root, first);
    host.mkdir("E98BATCH");
    host.put(nested, second);
    host.end();
    m.usb_connect(false);
    m.run(20'000'000);
    clean(m);
}
void test(const char* path) {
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
    browser.run(25'000'000);
    const auto before = browser.save_snapshot();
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
    require(load_rom(path) == rom, "Input ROM is unchanged");
    std::cout << identity.os_version << " batch export passed; separate reads "
              << std::chrono::duration_cast<std::chrono::milliseconds>(sequential).count()
              << " ms, batch "
              << std::chrono::duration_cast<std::chrono::milliseconds>(batched).count() << " ms\n";
}
} // namespace
int main(int argc, char** argv) {
    try {
        require(argc == 2, "Pass one owned ROM");
        test(argv[1]);
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
