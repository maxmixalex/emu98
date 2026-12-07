#include "emu98/session.hpp"

#include <limits>
#include <utility>

namespace emu98 {
Session::Session(std::unique_ptr<Machine> machine) {
    replace(std::move(machine));
}

Machine& Session::machine() {
    if (!machine_)
        throw Fault("No flash image is open");
    return *machine_;
}

const Machine& Session::machine() const {
    if (!machine_)
        throw Fault("No flash image is open");
    return *machine_;
}

void Session::replace(std::unique_ptr<Machine> machine) {
    if (!machine)
        throw Fault("Cannot open an empty machine");
    auto digest = sha256(machine->flash_image());
    machine_ = std::move(machine);
    saved_flash_digest_ = std::move(digest);
}

void Session::restart(std::optional<CutOutcome> cut) {
    auto next = machine().cold_restart(cut);
    machine_ = std::move(next);
}

void Session::run(u64 cycles) {
    machine().run(cycles);
}

void Session::step_cycle() {
    auto& m = machine();
    const auto breakpoint = m.breakpoint_address();
    m.clear_breakpoint();
    try {
        m.run(1);
    } catch (...) {
        if (breakpoint)
            m.set_breakpoint(*breakpoint);
        throw;
    }
    if (breakpoint)
        m.set_breakpoint(*breakpoint);
}

std::vector<u8> Session::read_array(u32 address, std::size_t count) const {
    if (count == 0 || count > 4096 ||
        u64(address) + count - 1 > std::numeric_limits<u32>::max())
        throw Fault("Memory inspection requires 1..4096 bytes without address wrap");
    const auto& m = machine();
    std::vector<u8> bytes;
    bytes.reserve(count);
    for (std::size_t i = 0; i < count; ++i)
        bytes.push_back(u8(m.peek(address + u32(i), 1)));
    return bytes;
}

bool Session::flash_modified() const {
    return loaded() && sha256(machine().flash_image()) != saved_flash_digest_;
}

void Session::mark_flash_saved() {
    saved_flash_digest_ = sha256(machine().flash_image());
}

void Session::import_storage(std::span<const StorageFile> files) {
    const auto& m = machine();
    if (m.nor_status() || m.sd() || m.usb())
        throw Fault("Staged desktop import requires compatibility NOR and no attached devices");
    auto image = Machine::stage_files(m.flash_image(), files);
    auto next = std::make_unique<Machine>(image, m.strict_mmio());
    machine_ = std::move(next);
}
} // namespace emu98
