// Local-only owned-ROM regression. No private paths or catalog names are printed.
#include "emu98/session.hpp"
#include <array>
#include <chrono>
#include <fstream>
#include <iostream>
#include <iterator>

using namespace emu98;
namespace {
std::vector<u8> read_rom(const char* path) {
    std::ifstream file(path, std::ios::binary);
    if (!file)
        throw Fault("Cannot read owned ROM");
    std::vector<u8> bytes((std::istreambuf_iterator<char>(file)), {});
    if (bytes.size() != gii_sh4a.flash_bytes)
        throw Fault("Expected complete owned ROM");
    return bytes;
}
} // namespace
int main(int argc, char** argv) {
    try {
        if (argc != 2)
            throw Fault("Pass one owned ROM");
        const auto start = std::chrono::steady_clock::now();
        const auto progress = [&](const char* phase) {
            const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now() - start);
            std::cout << phase << " (" << elapsed.count() << " ms)\n" << std::flush;
        };
        const auto rom = read_rom(argv[1]);
        Session session(std::make_unique<Machine>(rom));
        session.run(25'000'000);
        const auto catalog = session.storage_catalog();
        if (!catalog.obsolete_bytes || catalog.reclaimable_bytes)
            throw Fault("Expected read-only Bfile allocation accounting");
        std::size_t exported = 0;
        for (const auto& entry : catalog.entries) {
            if (entry.name.empty() || !entry.size || entry.size > 768u * 1024u ||
                (entry.name.find('%') == std::string::npos &&
                 entry.directory.find('%') == std::string::npos))
                continue;
            const auto path =
                entry.directory.empty() ? entry.name : entry.directory + "/" + entry.name;
            if (session.export_storage(path).size() != entry.size)
                throw Fault("Encoded filename readback size mismatch");
            ++exported;
        }
        std::cout << "Encoded filename exports: " << exported << '\n' << std::flush;
        progress("Encoded exports complete");
        for (const auto* name : {"E98OPT.BIN", "E98OP2.BIN"}) {
            const std::array<StorageFile, 1> files{{{name, std::vector<u8>(777, 0x55)}}};
            session.import_storage(files);
            if (session.export_storage(name) != files[0].data)
                throw Fault("Repeat import data mismatch");
        }
        progress("Two consecutive generic imports verified");
        const std::array<std::string, 2> names{"E98OPT.BIN", "E98OP2.BIN"};
        session.edit_storage(StorageEdit::delete_files, names);
        const std::array<StorageFile, 1> survivor{{{"E98KEEP.BIN", std::vector<u8>(8193, 0x7b)}}};
        session.import_storage(survivor);
        progress("Deletion and survivor import complete");
        const auto baseline = session.save_snapshot();
        bool cancel = false, cancelled = false;
        try {
            session.edit_storage(
                StorageEdit::optimize, {}, [&] { return cancel; },
                [&](StorageEditStage stage) { cancel = stage == StorageEditStage::verifying; });
        } catch (const Fault&) {
            cancelled = cancel;
        }
        if (!cancelled || session.save_snapshot() != baseline)
            throw Fault("Cancellation did not preserve the complete original state");
        progress("Cancelled optimization preserved snapshot");
        const auto pending = session.storage_catalog();
        if (!pending.obsolete_bytes || *pending.obsolete_bytes < 1568u || pending.reclaimable_bytes)
            throw Fault("Deleted allocations were not reported by the read-only parser");
        const auto before = pending.free_bytes;
        const auto measured = session.storage_catalog(true);
        if (!measured.reclaimable_bytes || session.save_snapshot() != baseline)
            throw Fault("Explicit optimizer measurement changed the live session");
        const auto optimized = session.edit_storage(StorageEdit::optimize, {});
        const auto after = optimized.free_bytes;
        if (after - before != *measured.reclaimable_bytes)
            throw Fault("Measured gain differs from native optimization");
        progress("Cold-verified optimization complete");
        if (after < before || session.export_storage(survivor[0].name) != survivor[0].data)
            throw Fault("Optimization failed to preserve surviving data");
        std::cout
            << "Cancellation at cold verification preserved snapshot; surviving file verified\n";
        std::cout << "Native optimize verified: free before " << before << ", after " << after
                  << '\n';
        if (read_rom(argv[1]) != rom)
            throw Fault("Original ROM changed");
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
