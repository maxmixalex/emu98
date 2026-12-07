#include "emu98/session.hpp"

#include <limits>
#include <utility>

namespace emu98 {
Session::Session(std::unique_ptr<Machine> machine) {
    replace(std::move(machine));
}

Session::Session(std::unique_ptr<Machine> machine, std::span<const u8> baseline) {
    if (!machine || baseline.size() != machine->profile.flash_bytes)
        throw Fault("Invalid session flash baseline");
    baseline_.assign(baseline.begin(), baseline.end());
    saved_flash_digest_ = sha256(baseline_);
    machine_ = std::move(machine);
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
    const auto image = machine->flash_image();
    std::vector<u8> baseline(image.begin(), image.end());
    auto digest = sha256(baseline);
    baseline_ = std::move(baseline);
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
    const auto primary = m.breakpoint_address();
    const auto breakpoints = m.breakpoints();
    const auto restore = [&] {
        if (primary)
            m.set_breakpoint(*primary);
        for (auto address : breakpoints)
            m.add_breakpoint(address);
    };
    m.clear_breakpoint();
    try {
        m.run(1);
    } catch (...) {
        restore();
        throw;
    }
    restore();
}

std::vector<u8> Session::read_array(u32 address, std::size_t count) const {
    if (count == 0 || count > 4096 || u64(address) + count - 1 > std::numeric_limits<u32>::max())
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

std::vector<u8> Session::save_snapshot() const {
    return SnapshotCodec::save(machine(), baseline_);
}

void Session::load_snapshot(std::span<const u8> bytes) {
    // A failed decode never touches the current instance or the export baseline.
    if (machine().sd() || machine().usb())
        throw Fault("Disconnect and reopen attached media before restoring a snapshot");
    auto restored = SnapshotCodec::load(bytes, baseline_);
    machine_ = std::move(restored);
}

Session Session::fork() const {
    auto state = save_snapshot();
    return Session(SnapshotCodec::load(state, baseline_), baseline_);
}

std::string Session::baseline_digest() const {
    (void)machine();
    return sha256(baseline_);
}

void Session::import_storage(std::span<const StorageFile> files) {
    const auto& m = machine();
    if (m.nor_status() || m.sd() || m.usb())
        throw Fault("Staged desktop import requires compatibility NOR and no attached devices");
    auto image = Machine::stage_files(m.flash_image(), files);
    auto next = std::make_unique<Machine>(image, m.strict_mmio(), std::nullopt, m.profile.id);
    machine_ = std::move(next);
}
} // namespace emu98
