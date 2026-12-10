#include "emu98/session.hpp"
#include <fstream>
#include <iostream>
#include <iterator>
using namespace emu98;
int main(int argc, char** argv) {
    try {
        if (argc != 2)
            throw Fault("Pass an owned 4 MiB ROM");
        std::ifstream f(argv[1], std::ios::binary);
        const std::vector<u8> rom((std::istreambuf_iterator<char>(f)), {});
        auto image = make_sd_image(16 * 1024 * 1024);
        const auto digest = sha256(image);
        for (bool writable : {false, true}) {
            Session s(std::make_unique<Machine>(rom));
            s.configure_sd(image, writable);
            s.run(30'000'000);
            const auto before = s.storage_catalog();
            const std::array<StorageFile, 1> files{{{"E98SD.BIN", std::vector<u8>(777, 0x55)}}};
            s.import_storage(files);
            if (s.export_storage(files[0].name) != files[0].data)
                throw Fault("readback mismatch");
            const std::array<std::string, 1> names{files[0].name};
            s.edit_storage(StorageEdit::delete_files, names);
            if (sha256(s.machine().sd()->image()) != digest ||
                s.machine().sd()->writable() != writable || s.machine().sd()->modified())
                throw Fault("SD card changed");
            const auto after = s.storage_catalog();
            if (after.entries.size() != before.entries.size())
                throw Fault("catalog size changed");
            std::cout << "PASS " << (writable ? "writable" : "read-only")
                      << " 16 MiB SD with native internal storage import/export/delete\n"
                      << std::flush;
        }
        return 0;
    } catch (std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
