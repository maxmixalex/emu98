#include "emu98/session.hpp"

#include <algorithm>
#include <limits>
#include <set>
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

RomIdentity Session::baseline_identity() const {
    (void)machine();
    return identify_rom(baseline_);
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
struct StorageReader {
    std::unique_ptr<Machine> copy;
    std::vector<u8> post_boot;
};

void check_reader(const Machine& copy) {
    const auto nor = copy.nor_status();
    if (copy.cpu.illegal || copy.cpu.exceptions || !nor || nor->busy || nor->rejected)
        throw Fault("Storage reader encountered an unexpected CPU or NOR state");
}

StorageReader storage_reader(const Machine& source) {
    const auto flash = source.flash_image();
    const auto identity = identify_rom(flash);
    const bool legacy = identity.os_version == "02.02.0201";
    if (source.profile.id != gii_sh4a.id || !identity.reference_bootcode ||
        (!identity.reference_os && !legacy))
        throw Fault("Storage browser requires validated CASIOWIN 2.02 or 2.05 firmware");
    if (const auto nor = source.nor_status(); nor && nor->busy)
        throw Fault("Cannot inspect storage during a pending NOR operation");
    auto copy = std::make_unique<Machine>(flash, false, NorProfile{});
    copy->enable_usb();
    copy->run(25'000'000);
    check_reader(*copy);
    const auto booted = copy->flash_image();
    // The known 2.02 OS updates one metadata sector during cold boot. Never allow
    // those writes to escape the disposable clone or excuse writes during USB I/O.
    constexpr std::size_t metadata_begin = 0x270000, metadata_end = 0x280000;
    const bool unchanged = std::equal(flash.begin(), flash.end(), booted.begin());
    const bool metadata_only =
        legacy && std::equal(flash.begin(), flash.begin() + metadata_begin, booted.begin()) &&
        std::equal(flash.begin() + metadata_end, flash.end(), booted.begin() + metadata_end);
    if (!unchanged && !metadata_only)
        throw Fault("Storage reader changed unexpected flash during cold boot");
    std::vector<u8> post_boot(booted.begin(), booted.end());
    copy->usb_connect(true);
    copy->run(20'000'000);
    copy->key("F1");
    copy->run(12'000'000);
    copy->usb_host().enumerate();
    return {std::move(copy), std::move(post_boot)};
}

void finish_storage_read(StorageReader& reader) {
    auto& copy = *reader.copy;
    copy.usb_host().end();
    copy.usb_connect(false);
    copy.run(20'000'000);
    check_reader(copy);
    if (!std::equal(reader.post_boot.begin(), reader.post_boot.end(), copy.flash_image().begin()))
        throw Fault("Read-only storage transaction modified its disposable flash");
}
} // namespace

StorageCatalog Session::storage_catalog() const {
    auto reader = storage_reader(machine());
    StorageCatalog catalog{reader.copy->usb_host().list(), reader.copy->usb_host().free_bytes()};
    finish_storage_read(reader);
    return catalog;
}

std::vector<u8> Session::export_storage(const std::string& guest_path) const {
    auto files = export_storage_batch(std::span(&guest_path, 1));
    return std::move(files.front().data);
}

std::vector<StorageFile>
Session::export_storage_batch(std::span<const std::string> guest_paths) const {
    if (guest_paths.empty() || guest_paths.size() > export_file_limit)
        throw Fault("Storage export requires 1..64 files");
    const std::set<std::string_view> unique(guest_paths.begin(), guest_paths.end());
    if (unique.size() != guest_paths.size())
        throw Fault("Duplicate guest export path");
    auto reader = storage_reader(machine());
    std::vector<StorageFile> result;
    result.reserve(guest_paths.size());
    std::size_t total = 0;
    for (const auto& path : guest_paths) {
        auto bytes = reader.copy->usb_host().get(path);
        if (bytes.size() > export_byte_limit - total)
            throw Fault("Storage export exceeds 4 MiB aggregate limit");
        total += bytes.size();
        result.push_back({path, std::move(bytes)});
    }
    finish_storage_read(reader);
    return result;
}
} // namespace emu98
