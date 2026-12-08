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
    if (machine().serial_attached())
        throw Fault("Disconnect the serial transport before restoring a state");
    const auto* sd = machine().sd();
    auto restored = SnapshotCodec::load(bytes, baseline_, sd ? sd->image() : std::span<const u8>{});
    machine_ = std::move(restored);
}

Session Session::fork() const {
    auto state = save_snapshot();
    const auto* sd = machine().sd();
    return Session(SnapshotCodec::load(state, baseline_, sd ? sd->image() : std::span<const u8>{}),
                   baseline_);
}

std::string Session::baseline_digest() const {
    (void)machine();
    return sha256(baseline_);
}

void Session::import_storage(std::span<const StorageFile> files) {
    const auto& m = machine();
    if (m.nor_status() || m.sd() || m.usb() || m.serial_attached())
        throw Fault("Staged desktop import requires compatibility NOR and no attached devices");
    auto image = Machine::stage_files(m.flash_image(), files);
    auto next = std::make_unique<Machine>(image, m.strict_mmio(), std::nullopt, m.profile.id);
    machine_ = std::move(next);
}
namespace {
std::unique_ptr<Machine> storage_reader(const Machine& source) {
    const auto flash = source.flash_image();
    constexpr std::string_view os_digest =
        "21e8993c44dab771fe8eafe57792461f83f70471607e4485806bcb8b63cf91da";
    if (source.profile.id != gii_sh4a.id || sha256(flash.subspan(0x10000, 0x240000)) != os_digest)
        throw Fault("Storage browser requires the validated CASIOWIN 2.05 firmware");
    if (const auto nor = source.nor_status(); nor && nor->busy)
        throw Fault("Cannot inspect storage during a pending NOR operation");
    auto copy = std::make_unique<Machine>(flash, false, NorProfile{});
    copy->enable_usb();
    copy->run(25'000'000);
    copy->usb_connect(true);
    copy->run(20'000'000);
    copy->key("F1");
    copy->run(12'000'000);
    copy->usb_host().enumerate();
    return copy;
}

void finish_storage_read(Machine& copy, std::span<const u8> original) {
    copy.usb_host().end();
    copy.usb_connect(false);
    copy.run(20'000'000);
    if (copy.cpu.illegal != 0 || copy.nor_status()->busy || copy.nor_status()->rejected != 0 ||
        !std::equal(original.begin(), original.end(), copy.flash_image().begin()))
        throw Fault("Read-only storage transaction modified its disposable flash");
}
} // namespace

StorageCatalog Session::storage_catalog() const {
    auto copy = storage_reader(machine());
    StorageCatalog catalog{copy->usb_host().list(), copy->usb_host().free_bytes()};
    finish_storage_read(*copy, machine().flash_image());
    return catalog;
}

std::vector<u8> Session::export_storage(const std::string& guest_path) const {
    auto copy = storage_reader(machine());
    auto bytes = copy->usb_host().get(guest_path);
    finish_storage_read(*copy, machine().flash_image());
    return bytes;
}
} // namespace emu98
