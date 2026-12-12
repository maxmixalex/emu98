#include "emu98/session.hpp"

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
} // namespace

int main() {
    try {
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
