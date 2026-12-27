#include "emu98/session.hpp"
#include "emu98/program_archive.hpp"
#include "native_storage.hpp"
#include "emu98/storage_path.hpp"
#include "sh3_storage.hpp"
#include "cg_storage.hpp"
#include "storage_usage.hpp"
#include "usb_msc.hpp"

#include <algorithm>
#include <limits>
#include <map>
#include <set>
#include <utility>

namespace emu98 {
namespace {
std::vector<std::u16string> msc_path(std::string_view path) {
    auto parsed = fat_storage_path(path);
    if (!parsed)
        throw Fault("Invalid FAT storage path");
    return std::move(*parsed);
}
bool fat_storage(const Machine& machine) {
    return machine.uses_usb_mass_storage() || is_cg100_family(machine.profile.id);
}
void require_legacy_storage(const Machine& machine) {
    if (machine.profile.color_lcd)
        throw Fault("CG storage requires the native color OS transport");
    if (machine.profile.id == giii_sh4a_research.id)
        throw Fault("This operation is not qualified for the GIII research runtime");
}
void prepare_usb(Machine& machine) {
    // The native OS initializes its USB controller during boot. The controller
    // is present from reset, but no cable is attached until a transfer.
    if (!machine.cpu.cycles && !machine.usb() &&
        matches_profile(machine.flash_image(), machine.profile))
        machine.enable_usb();
}
} // namespace
Session::Session(std::unique_ptr<Machine> machine) {
    replace(std::move(machine));
}

Session::Session(std::unique_ptr<Machine> machine, std::span<const u8> baseline) {
    if (!machine || baseline.size() != machine->profile.flash_bytes)
        throw Fault("Invalid session flash baseline");
    prepare_usb(*machine);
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
    if (machine_ && machine_->serial_attached())
        throw Fault("Disconnect serial transport before replacing a machine");
    if (machine_ && machine_->sd())
        machine_->sd()->flush_media();
    prepare_usb(*machine);
    const auto image = machine->flash_image();
    std::vector<u8> baseline(image.begin(), image.end());
    auto digest = sha256(baseline);
    projection_.reset();
    baseline_ = std::move(baseline);
    machine_ = std::move(machine);
    saved_flash_digest_ = std::move(digest);
    ++media_generation_;
}

void Session::adopt_machine(std::unique_ptr<Machine> next) {
    projection_.reset();
    if (machine().serial_attached())
        throw Fault("Disconnect serial transport before replacing machine state");
    next->watchpoints_ = std::move(machine().watchpoints_);
    next->conditional_breakpoints_ = std::move(machine().conditional_breakpoints_);
    // Freeze configuration is deliberately not carried across state replacement:
    // applying it here would silently alter restored guest RAM or CPU state. Native
    // BASIC debugger bindings also expire, as program storage may have changed.
    next->configure_trace(machine().trace_instructions_, machine().trace_ports_);
    next->configure_call_stack(machine().trace_calls_);
    machine_ = std::move(next);
    ++media_generation_;
}
void Session::restart(std::optional<CutOutcome> cut) {
    if (machine().serial_attached())
        throw Fault("Disconnect serial transport before restarting a machine");
    auto next = machine().cold_restart(cut);
    prepare_usb(*next);
    adopt_machine(std::move(next));
}

void Session::run(u64 cycles) {
    machine().run(cycles);
}

void Session::step_cycle() {
    auto& m = machine();
    m.suppress_instruction_breakpoints_ = true;
    m.clear_watchpoint_hit();
    try {
        m.run(1);
    } catch (...) {
        m.suppress_instruction_breakpoints_ = false;
        throw;
    }
    m.suppress_instruction_breakpoints_ = false;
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

void Session::configure_sd(std::span<const u8> image, bool writable) {
    require_legacy_storage(machine());
    if (machine().serial_attached() || (machine().usb() && machine().usb()->attached()) ||
        (machine().sd() && machine().sd()->busy()))
        throw Fault("Disconnect devices and finish SD transfers before changing the card");
    machine().configure_sd(image, writable);
    ++media_generation_;
}

void Session::configure_sparse_sd(SparseSdImage image, bool writable) {
    require_legacy_storage(machine());
    if (machine().serial_attached() || (machine().usb() && machine().usb()->attached()) ||
        (machine().sd() && machine().sd()->busy()))
        throw Fault("Disconnect devices and finish SD transfers before changing the card");
    machine().configure_sparse_sd(std::move(image), writable);
    ++media_generation_;
}
void Session::configure_file_sd(std::shared_ptr<FileSdImage> image) {
    require_legacy_storage(machine());
    if (machine().serial_attached() || (machine().usb() && machine().usb()->attached()) ||
        (machine().sd() && machine().sd()->busy()))
        throw Fault("Disconnect devices and finish SD transfers before changing the card");
    machine().configure_file_sd(std::move(image));
    ++media_generation_;
}
void Session::edit_sd(std::span<const SdEditRequest> requests,
                      const std::function<bool()>& cancelled,
                      const std::function<void(std::size_t)>& staged) {
    require_legacy_storage(machine());
    const auto& current = machine();
    if (!current.sd() || !current.sd()->present() || !current.sd()->writable() ||
        current.sd()->busy() || current.serial_attached() ||
        (current.usb() && current.usb()->attached()))
        throw Fault("SD editing requires idle writable media and disconnected links");
    if (requests.empty())
        return;
    auto& m = machine();
    edit_sd_files(*m.sd_, requests, cancelled, staged);
    ++media_generation_;
    try {
        m.reinsert_sd();
    } catch (const Fault& error) {
        throw Fault(
            std::string("SD files updated, but guest execution stopped during reinsertion: ") +
            error.what());
    }
}
std::vector<u8> Session::save_snapshot() const {
    return SnapshotCodec::save(machine(), baseline_);
}

void Session::load_snapshot(std::span<const u8> bytes) {
    // A failed decode never touches the current instance or the export baseline.
    if (machine().serial_attached())
        throw Fault("Disconnect the serial transport before restoring a state");
    const auto* sd = machine().sd();
    if (sd)
        sd->flush_media();
    auto restored = SnapshotCodec::load_with_card(bytes, baseline_, sd);
    if ((machine().profile.color_lcd || restored->profile.color_lcd) &&
        machine().profile.id != restored->profile.id)
        throw Fault("CG snapshot requires the same selected hardware profile");
    adopt_machine(std::move(restored));
}

Session Session::fork() const {
    if (machine().sd() && machine().sd()->file_backed())
        throw Fault("Eject the external SD image before creating an independent session fork");
    return storage_fork();
}
Session Session::storage_fork() const {
    auto state = save_snapshot();
    const auto* sd = machine().sd();
    Session branch;
    branch.machine_ = SnapshotCodec::load_with_card(state, baseline_, sd);
    if (sd && sd->file_backed())
        branch.machine_->sd_->file_write_blocked_ = true;
    branch.baseline_ = baseline_;
    branch.saved_flash_digest_ = sha256(baseline_);
    return branch;
}

std::string Session::baseline_digest() const {
    (void)machine();
    return sha256(baseline_);
}

RomIdentity Session::baseline_identity() const {
    const auto& profile = machine().profile;
    return profile.color_lcd ? identify_cg_rom(baseline_, profile) : identify_rom(baseline_);
}

std::unique_ptr<Machine> Session::storage_write_fork(bool main_only) const {
    if (machine().examination_mode())
        throw Fault("Storage is unavailable during examination mode.");
    require_legacy_storage(machine());
    const auto& source = machine();
    // External links are intentionally not restored by snapshots, so reject
    // attached transports before creating the transaction fork.
    if (!source.debug_freezes().empty())
        throw Fault("Clear frozen values before native file transfers");
    if (source.profile.architecture == CpuArchitecture::sh3) {
        if (!source.sh3_storage_idle())
            throw Fault("Native SH3 write requires a recognizable idle context and idle devices");
        auto fork = SnapshotCodec::load_with_card(save_snapshot(), baseline_, source.sd());
        if (fork->sd_ && fork->sd_->file_backed())
            fork->sd_->file_write_blocked_ = true;
        return fork;
    }
    const auto nor = source.nor_status();
    if (source.serial_attached() || (source.sd() && source.sd()->busy()) ||
        (nor && (!main_only || nor->busy || nor->rejected || nor->mode != "array")) ||
        !source.storage_transfer_idle() || (source.usb() && source.usb()->attached()))
        throw Fault("Pause at an idle screen and disconnect devices before a native file transfer");
    if (!source.usb())
        throw Fault("Legacy state has no initialized USB controller; save your data and reopen "
                    "the ROM before writing");
    const auto* card = source.sd();
    auto fork = SnapshotCodec::load_with_card(save_snapshot(), baseline_, card);
    if (fork->sd_ && fork->sd_->file_backed())
        fork->sd_->file_write_blocked_ = true;
    return fork;
}

namespace {
using FileContents = std::map<std::string, std::vector<u8>>;
std::string guest_path(const UsbEntry& entry) {
    return entry.directory.empty() ? entry.name : entry.directory + "/" + entry.name;
}
std::map<std::pair<std::string, std::string>, u32>
storage_index(const std::vector<UsbEntry>& entries) {
    std::map<std::pair<std::string, std::string>, u32> index;
    for (const auto& entry : entries)
        if (!index.emplace(std::pair{entry.directory, entry.name}, entry.size).second)
            throw Fault("Duplicate native catalog entry");
    return index;
}
FileContents sh3_file_contents(Sh3Storage& host) {
    FileContents result;
    std::size_t total = 0;
    for (const auto& entry : host.list()) {
        if (entry.name.empty())
            continue;
        if (entry.size > Session::export_byte_limit - total)
            throw Fault("SH3 storage catalog exceeds transaction limit");
        auto data = host.get(guest_path(entry));
        if (data.size() != entry.size || !result.emplace(guest_path(entry), std::move(data)).second)
            throw Fault("Invalid native SH3 file data");
        total += entry.size;
    }
    return result;
}
// All writable CG operations share the same root-only transaction boundary.
FileContents cg_file_contents(CgStorage& host, const std::function<bool()>& cancelled) {
    FileContents result;
    std::size_t total = 0;
    for (const auto& entry : host.list()) {
        if (cancelled && cancelled())
            throw Fault("Storage operation cancelled");
        if (entry.name.empty() || !entry.directory.empty())
            throw Fault("CG writes require root-only storage");
        constexpr std::size_t capacity = cg50.flash_bytes - CgStorage::storage_begin;
        if (entry.size > capacity - total)
            throw Fault("CG root exceeds physical storage capacity");
        auto data = host.get(entry.name);
        if (data.size() != entry.size ||
            !result.emplace(detail::uppercase_storage_name(entry.name), std::move(data)).second)
            throw Fault("Invalid CG native file data");
        total += entry.size;
    }
    return result;
}
void verify_cg_write(const Session& source, const Session& writer, const FileContents& expected,
                     const std::function<bool()>& cancelled) {
    const auto before = source.machine().flash_image();
    const auto after = writer.machine().flash_image();
    if (!std::equal(before.begin(), before.begin() + CgStorage::storage_begin, after.begin()))
        throw Fault("CG write modified boot, OS or system flash");
    // A separate reset-vector boot must be able to remount the resulting FTL.
    // The reader is discarded: boot-time normalization never leaks into the
    // running writer adopted by the caller.
    auto reader = writer.fork();
    reader.restart();
    for (unsigned chunk = 0; chunk < 40; ++chunk) {
        if (cancelled && cancelled())
            throw Fault("Storage operation cancelled");
        reader.run(50'000'000);
    }
    CgStorage verifier(reader.machine(), cancelled);
    const auto booted = sha256(reader.machine().flash_image());
    if (cg_file_contents(verifier, cancelled) != expected)
        throw Fault("CG write did not survive independent cold boot");
    verifier.close();
    if (sha256(reader.machine().flash_image()) != booted ||
        !std::equal(after.begin(), after.begin() + 0xb60000,
                    reader.machine().flash_image().begin()))
        throw Fault("CG cold readback unexpectedly modified flash or firmware");
}
void verify_sh3_write(Machine& writer, const Machine& source, const FileContents& expected,
                      const std::vector<UsbEntry>& expected_entries,
                      const std::function<bool()>& cancelled = {}) {
    if (!writer.sh3_storage_idle() ||
        !std::equal(source.flash_image().begin(), source.flash_image().begin() + 0x270000,
                    writer.flash_image().begin()))
        throw Fault("SH3 write changed boot/OS or left unsafe guest state");
    const auto* before = source.sd();
    const auto* after = writer.sd();
    if (bool(before) != bool(after) ||
        (before &&
         (before->capacity() != after->capacity() || before->writable() != after->writable() ||
          before->file_backed() != after->file_backed() ||
          before->modified() != after->modified() ||
          before->sectors_written() != after->sectors_written() ||
          before->media_digest() != after->media_digest())))
        throw Fault("Native SH3 internal storage transaction changed SD media");
    const auto flash = sha256(writer.flash_image());
    Sh3Storage check(writer);
    check.set_cancel_check(cancelled);
    if (storage_index(check.list()) != storage_index(expected_entries) ||
        sh3_file_contents(check) != expected)
        throw Fault("Native import readback mismatch");
    check.close();
    if (sha256(writer.flash_image()) != flash)
        throw Fault("SH3 readback modified native flash");
}
} // namespace
void Session::import_storage(std::span<const StorageFile> files, std::string_view directory,
                             const std::function<void(std::size_t)>& progress,
                             std::span<const std::string> replace_existing) {
    if (!machine().uses_usb_mass_storage() && !machine().profile.color_lcd)
        detail::validate_storage_import(files, directory, 128 * 1024);
    import_storage_files(files, directory, progress, {}, replace_existing);
}
void Session::import_storage_files(std::span<const StorageFile> files, std::string_view directory,
                                   const std::function<void(std::size_t)>& progress,
                                   const std::function<bool()>& cancelled,
                                   std::span<const std::string> replace_existing) {
    const auto check_cancelled = [&] {
        if (cancelled && cancelled())
            throw Fault("Storage operation cancelled");
    };
    check_cancelled();
    if (replace_existing.size() > files.size())
        throw Fault("Invalid storage edit count");
    std::set<std::string> approved(replace_existing.begin(), replace_existing.end());
    if (fat_storage(machine())) {
        if (files.empty() || files.size() > 16)
            throw Fault("USB import requires 1..16 files");
        std::vector<SdEditRequest> requests;
        std::size_t total = 0;
        for (const auto& file : files) {
            auto name = msc_path(file.name);
            if (name.size() != 1 || file.data.size() > export_byte_limit - total)
                throw Fault("Invalid USB import filename or aggregate size");
            total += file.data.size();
            auto path = directory.empty() ? std::vector<std::u16string>{} : msc_path(directory);
            const auto replaced = std::ranges::find_if(approved, [&](const auto& previous) {
                auto part = msc_path(previous);
                return part.size() == 1 && same_fat_name(part.front(), name.front());
            });
            if (replaced != approved.end()) {
                name = msc_path(*replaced);
                auto old = path;
                old.push_back(name.front());
                requests.push_back({SdEdit::remove, std::move(old), {}, {}, {}, false});
                approved.erase(replaced);
            }
            path.push_back(std::move(name.front()));
            requests.push_back({SdEdit::import_file, std::move(path), {}, file.data, {}});
        }
        if (!approved.empty())
            throw Fault("Storage copy source changed; refresh storage");
        (void)edit_usb_storage(requests, cancelled);
        if (progress)
            progress(files.size());
        return;
    }
    if (machine().profile.color_lcd) {
        CgStorage::validate_import(files, directory);
        if (machine().has_debug_stops() || machine().serial_attached())
            throw Fault("Disconnect debugger and serial transport before CG import");
        auto writer = fork();
        CgStorage host(writer.machine(), cancelled);
        auto expected = cg_file_contents(host, cancelled);
        for (const auto& previous : approved) {
            const auto name = detail::uppercase_storage_name(previous);
            if (!expected.erase(name) || std::ranges::none_of(files, [&](const auto& file) {
                    return detail::uppercase_storage_name(file.name) == name;
                }))
                throw Fault("Storage copy source changed; refresh storage");
            host.remove_file(previous);
        }
        std::size_t free = host.free_bytes();
        for (const auto& file : files) {
            const auto name = detail::uppercase_storage_name(file.name);
            if (!expected.emplace(name, file.data).second || file.data.size() > free)
                throw Fault("CG destination exists or not enough free space");
            free -= file.data.size();
        }
        std::size_t written = 0;
        for (const auto& file : files) {
            host.put(file.name, file.data);
            if (progress)
                progress(++written);
        }
        if (cg_file_contents(host, cancelled) != expected)
            throw Fault("CG import changed unexpected file data");
        host.refresh_addins();
        host.close();
        verify_cg_write(*this, writer, expected, cancelled);
        check_cancelled();
        adopt_machine(std::move(writer.machine_));
        return;
    }
    if (machine().profile.architecture == CpuArchitecture::sh3) {
        auto writer = storage_write_fork();
        Sh3Storage host(*writer);
        host.set_cancel_check(cancelled);
        auto expected = sh3_file_contents(host);
        auto entries = host.list();
        const std::string dir(directory);
        if (!dir.empty() && !storage_index(entries).contains({dir, {}}))
            throw Fault("SH3 import destination not found");
        std::size_t written = 0;
        for (const auto& file : files) {
            auto name = detail::uppercase_storage_name(file.name);
            for (const auto& entry : entries) {
                if (entry.directory != dir || detail::uppercase_storage_name(entry.name) != name)
                    continue;
                if (!approved.erase(entry.name))
                    throw Fault("SH3 destination exists or not enough free space");
                name = entry.name;
                const auto prior = guest_path(entry);
                host.remove_file(prior);
                expected.erase(prior);
                break;
            }
            std::erase_if(entries, [&](const auto& entry) {
                return entry.directory == dir && entry.name == name;
            });
            auto path = dir;
            if (!path.empty())
                path += '/';
            path += name;
            if (!expected.emplace(path, file.data).second || file.data.size() > host.free_bytes())
                throw Fault("SH3 destination exists or not enough free space");
            host.put(path, file.data);
            entries.push_back({dir, name, u32(file.data.size())});
            if (progress)
                progress(++written);
        }
        if (!approved.empty())
            throw Fault("Storage copy source changed; refresh storage");
        host.close();
        verify_sh3_write(*writer, machine(), expected, entries, cancelled);
        check_cancelled();
        if (writer->sd_)
            writer->sd_->file_write_blocked_ = false;
        adopt_machine(std::move(writer));
        return;
    }
    auto writer = detail::open_live_storage(storage_write_fork(), cancelled);
    detail::import_native_storage(writer, files, directory, {}, progress, cancelled,
                                  replace_existing);
    check_cancelled();
    if (writer.copy->sd_)
        writer.copy->sd_->file_write_blocked_ = false;
    adopt_machine(std::move(writer.copy));
}
namespace {
std::optional<detail::StorageView> bfile_view(const Machine& source) {
    if (source.examination_mode() || source.profile.id != gii_sh4a.id)
        return std::nullopt;
    if (const auto nor = source.nor_status();
        nor && (nor->busy || nor->rejected || nor->mode != "array"))
        return std::nullopt;
    return detail::inspect_bfile(source.flash_image());
}
detail::NativeStorageTransaction storage_reader(const Machine& source,
                                                const std::function<bool()>& cancelled = {}) {
    if (source.examination_mode())
        throw Fault("Storage is unavailable during examination mode.");
    if (source.profile.id != gii_sh4a.id)
        throw Fault("Storage browser requires the supported SH4A machine profile");
    if (const auto nor = source.nor_status(); nor && nor->busy)
        throw Fault("Cannot inspect storage during a pending NOR operation");
    return detail::open_native_storage(source.flash_image(), {}, cancelled);
}
} // namespace

namespace {
using EditIndex = std::map<std::pair<std::string, std::string>, u32>;
struct EditResult {
    EditIndex expected;
    std::vector<StorageFile> renamed;
};
template <class Host>
EditResult edit_native(Host& host, StorageEdit edit, std::span<const std::string> paths,
                       bool capture_optimization_contents = true) {
    using Catalog = std::map<std::pair<std::string, std::string>, u32>;
    const auto index = [](const std::vector<UsbEntry>& entries) {
        Catalog result;
        for (const auto& entry : entries)
            result.emplace(std::pair{entry.directory, entry.name}, entry.size);
        return result;
    };
    auto expected = index(host.list());
    // A rename is composed of native copy/readback/delete operations on this
    // disposable clone. No unverified guest rename ABI or direct FAT edits.
    std::vector<StorageFile> renamed;
    const auto occupied = [&](const std::string& dir, const std::string& name) {
        return std::ranges::any_of(expected, [&](const auto& entry) {
            return detail::uppercase_storage_name(entry.first.first) == dir &&
                   detail::uppercase_storage_name(entry.first.second) == name;
        });
    };
    if (edit == StorageEdit::rename_file || edit == StorageEdit::rename_directory) {
        using Path = std::pair<std::string, std::string>;
        std::vector<std::pair<Path, Path>> moves;
        if (edit == StorageEdit::rename_file) {
            const auto from_path = catalog_file_path(paths[0]);
            const auto to_path = catalog_file_path(paths[1]);
            if (!from_path || !to_path)
                throw Fault("Invalid guest rename path");
            const auto& from = *from_path;
            const auto& to = *to_path;
            // New names keep the creation policy, existing names are opaque catalog bytes.
            (void)detail::split_storage_path(to.second);
            if (from.first != to.first || !expected.contains(from) ||
                occupied(detail::uppercase_storage_name(to.first), to.second))
                throw Fault("Rename requires an existing file and an unused name in its directory");
            moves.emplace_back(from, to);
        } else {
            const auto& from = paths[0];
            const auto& to = paths[1];
            if (!decode_storage_component(from, 8) || !detail::valid_storage_component(to, 8) ||
                !expected.contains({from, {}}) || occupied(to, {}) || occupied({}, to))
                throw Fault("Rename requires an existing root folder and an unused folder name");
            for (const auto& entry : expected) {
                const auto& directory = entry.first.first;
                if (detail::uppercase_storage_name(directory) == to ||
                    directory.starts_with(from + "/"))
                    throw Fault("Destination exists or nested directories are unsupported");
                if (directory == from && !entry.first.second.empty())
                    moves.emplace_back(entry.first, Path{to, entry.first.second});
            }
        }
        if (moves.size() > Session::export_file_limit)
            throw Fault("Rename exceeds the 64-file transaction limit");
        const auto guest_path = [](const Path& path) {
            return path.first.empty() ? path.second : path.first + "/" + path.second;
        };
        // Read and bound all source bytes before the first write. Copy before
        // delete; each file must fit in the currently available storage.
        std::size_t total = 0;
        for (const auto& [from, to] : moves) {
            const auto old_path = guest_path(from);
            const auto new_path = guest_path(to);
            if (!catalog_file_path(old_path) || !catalog_file_path(new_path))
                throw Fault("Invalid guest rename path");
            const auto size = expected.at(from);
            if (!size || size > 768 * 1024 || size > Session::export_byte_limit - total)
                throw Fault("Unsupported file size in rename");
            auto data = host.get(old_path);
            if (data.size() != size)
                throw Fault("Rename source size mismatch");
            total += data.size();
            renamed.push_back({new_path, std::move(data)});
        }
        if (edit == StorageEdit::rename_directory) {
            host.mkdir(paths[1]);
            expected.emplace(Path{paths[1], {}}, 0);
        }
        for (std::size_t i = 0; i < moves.size(); ++i) {
            const auto& [from, to] = moves[i];
            const auto& file = renamed[i];
            if (file.data.size() > host.free_bytes())
                throw Fault("Not enough temporary storage for native rename");
            host.put(file.name, file.data);
            if (host.get(file.name) != file.data)
                throw Fault("Native rename readback mismatch");
            host.remove_file(guest_path(from));
            expected.erase(from);
            expected.emplace(to, u32(file.data.size()));
        }
        if (edit == StorageEdit::rename_directory) {
            host.remove_empty_directory(paths[0]);
            expected.erase({paths[0], {}});
        }
    } else if (edit == StorageEdit::optimize) {
        // The native optimizer may move every file. Capture every original byte
        // before editing. The outer transaction verifies the complete catalog and
        // contents on an independent cold boot before adopting the writer. An
        // additional live readback would repeat the same large USB transfers
        // without establishing persistence.
        if (capture_optimization_contents) {
            std::size_t total = 0;
            for (const auto& [path, size] : expected) {
                if (path.second.empty())
                    continue;
                if (!size || size > 768 * 1024 || size > Session::export_byte_limit - total)
                    throw Fault("Cannot safely verify all storage files for optimization");
                const auto guest =
                    path.first.empty() ? path.second : path.first + "/" + path.second;
                auto bytes = host.get(guest);
                if (bytes.size() != size)
                    throw Fault("Optimization source size mismatch");
                total += size;
                renamed.push_back({guest, std::move(bytes)});
            }
        }
        host.optimize_storage();
    } else if (edit == StorageEdit::create_directory) {
        const auto& name = paths.front();
        if (std::ranges::any_of(expected, [&](const auto& entry) {
                return entry.first.first == name ||
                       (entry.first.first.empty() && entry.first.second == name);
            }))
            throw Fault("Directory already exists");
        expected.emplace(std::pair{name, std::string{}}, 0);
        host.mkdir(name);
    } else if (edit == StorageEdit::delete_empty_directory) {
        const auto& name = paths.front();
        if (!expected.contains({name, {}}) || std::ranges::any_of(expected, [&](const auto& entry) {
                return entry.first.first == name && !entry.first.second.empty();
            }))
            throw Fault("Expected an existing empty directory");
        expected.erase({name, {}});
        host.remove_empty_directory(name);
    } else if (edit == StorageEdit::delete_files) {
        // Verify all targets exist before issuing any deletion command. A directory
        // marker is never a file, and folder deletion is deliberately non-recursive.
        for (const auto& path : paths) {
            const auto slash = path.find('/');
            const auto dir = slash == std::string::npos ? std::string{} : path.substr(0, slash);
            const auto name = slash == std::string::npos ? path : path.substr(slash + 1);
            if (name.empty() || !expected.erase({dir, name}))
                throw Fault("Storage edit target not found");
        }
        for (const auto& path : paths)
            host.remove_file(path);
    } else {
        throw Fault("Unsupported storage edit");
    }
    if (index(host.list()) != expected)
        throw Fault("Native storage edit changed unexpected catalog entries");
    return {std::move(expected), std::move(renamed)};
}
} // namespace
StorageCatalog Session::edit_storage(StorageEdit edit, std::span<const std::string> paths,
                                     const std::function<bool()>& cancelled,
                                     const std::function<void(StorageEditStage)>& observe) {
    const auto check_cancelled = [&] {
        if (cancelled && cancelled())
            throw Fault("Storage operation cancelled");
    };
    const auto stage = [&](StorageEditStage value) {
        if (observe)
            observe(value);
        check_cancelled();
    };
    stage(StorageEditStage::preparing);
    const bool renaming = edit == StorageEdit::rename_file || edit == StorageEdit::rename_directory;
    if (edit == StorageEdit::optimize
            ? !paths.empty()
            : (paths.empty() || paths.size() > export_file_limit ||
               (edit != StorageEdit::delete_files && paths.size() != (renaming ? 2u : 1u))))
        throw Fault("Invalid storage edit count");
    const std::set<std::string_view> unique(paths.begin(), paths.end());
    if (unique.size() != paths.size())
        throw Fault("Duplicate storage edit path");
    if (fat_storage(machine())) {
        if (edit == StorageEdit::optimize)
            throw Fault("FAT storage does not require native compaction");
        std::vector<SdEditRequest> requests;
        if (renaming) {
            auto source = msc_path(paths[0]);
            auto target = msc_path(paths[1]);
            if (source.size() != target.size() ||
                !std::equal(source.begin(), source.end() - 1, target.begin()))
                throw Fault("Rename must stay in the same directory");
            requests.push_back({SdEdit::rename,
                                std::move(source),
                                std::move(target.back()),
                                {},
                                {},
                                edit == StorageEdit::rename_directory});
        } else {
            for (const auto& path : paths)
                requests.push_back({edit == StorageEdit::create_directory ? SdEdit::create_directory
                                                                          : SdEdit::remove,
                                    msc_path(path),
                                    {},
                                    {},
                                    {},
                                    edit == StorageEdit::delete_empty_directory});
        }
        if (is_cg100_family(machine().profile.id))
            return edit_cg_filesystem(requests, cancelled, stage);
        return transact_giii_usb_storage(requests, {}, cancelled, stage);
    }
    if (machine().profile.color_lcd) {
        if (edit != StorageEdit::rename_file && edit != StorageEdit::delete_files)
            throw Fault("CG storage currently supports root file rename and deletion only");
        if (machine().has_debug_stops() || machine().serial_attached())
            throw Fault("Disconnect debugger and serial transport before CG edit");
        auto writer = fork();
        CgStorage host(writer.machine(), cancelled);
        auto expected = cg_file_contents(host, cancelled);
        stage(StorageEditStage::editing);
        if (edit == StorageEdit::rename_file) {
            const auto from = detail::uppercase_storage_name(paths[0]);
            const auto to = detail::uppercase_storage_name(paths[1]);
            const auto existing = expected.find(from);
            if (existing == expected.end() || expected.contains(to))
                throw Fault("CG rename requires an existing file and an unused name");
            StorageFile destination{paths[1], existing->second};
            CgStorage::validate_import(std::span(&destination, 1), {});
            if (destination.data.size() > host.free_bytes())
                throw Fault("Not enough free space for CG transactional rename");
            host.put(destination.name, destination.data);
            host.remove_file(paths[0]);
            expected.erase(existing);
            expected.emplace(to, std::move(destination.data));
        } else {
            // Validate every target, including case aliases, before deleting any.
            for (const auto& path : paths)
                if (!expected.erase(detail::uppercase_storage_name(path)))
                    throw Fault("CG deletion target not found or duplicated");
            for (const auto& path : paths)
                host.remove_file(path);
        }
        if (cg_file_contents(host, cancelled) != expected)
            throw Fault("CG edit changed unexpected file data");
        host.refresh_addins();
        StorageCatalog result{host.list(), host.free_bytes(), {}};
        host.close();
        stage(StorageEditStage::verifying);
        verify_cg_write(*this, writer, expected, cancelled);
        check_cancelled();
        adopt_machine(std::move(writer.machine_));
        return result;
    }
    if (machine().profile.architecture == CpuArchitecture::sh3) {
        auto writer = storage_write_fork();
        Sh3Storage host(*writer);
        host.set_cancel_check(cancelled);
        auto expected_bytes = sh3_file_contents(host);
        stage(StorageEditStage::editing);
        const auto [expected, renamed] = edit_native(host, edit, paths, false);
        // All unchanged source files must retain their original bytes. Renamed
        // files have already been checked by the generic native copy routine.
        for (auto it = expected_bytes.begin(); it != expected_bytes.end();) {
            const auto slash = it->first.find('/');
            const auto dir =
                slash == std::string::npos ? std::string{} : it->first.substr(0, slash);
            const auto name = slash == std::string::npos ? it->first : it->first.substr(slash + 1);
            if (!expected.contains({dir, name}))
                it = expected_bytes.erase(it);
            else
                ++it;
        }
        for (const auto& file : renamed)
            expected_bytes[file.name] = file.data;
        StorageCatalog result{host.list(), host.free_bytes(), {}};
        host.close();
        stage(StorageEditStage::verifying);
        verify_sh3_write(*writer, machine(), expected_bytes, result.entries, cancelled);
        check_cancelled();
        if (writer->sd_)
            writer->sd_->file_write_blocked_ = false;
        result.obsolete_bytes = detail::obsolete_storage_bytes(writer->flash_image(), result);
        adopt_machine(std::move(writer));
        if (edit == StorageEdit::optimize)
            result.reclaimable_bytes = 0;
        return result;
    }
    auto writer = detail::open_live_storage(storage_write_fork(), cancelled);
    auto host = writer.copy->usb_host();
    host.set_cancel_check(cancelled);
    stage(StorageEditStage::editing);
    // Avoid transferring the entire storage twice over simulated USB when the
    // validated Bfile allocation table can identify every native catalog path.
    // Native optimization, catalog verification and boot/OS/SD guards
    // remain unchanged. Unrecognized layouts retain the original USB path.
    const auto previous = detail::inspect_bfile(writer.post_boot);
    std::optional<detail::StorageContents> before_contents;
    if (edit == StorageEdit::optimize) {
        const StorageCatalog before{host.list(), host.free_bytes(), {}};
        before_contents = detail::storage_contents(writer.post_boot, before);
    }
    auto [expected, renamed] = edit_native(host, edit, paths, !before_contents);
    detail::close_native_storage(writer, false, cancelled);
    stage(StorageEditStage::verifying);
    const auto staged = writer.copy->flash_image();
    StorageCatalog catalog;
    if (auto view = detail::inspect_bfile(staged)) {
        catalog = std::move(view->catalog);
        if (storage_index(catalog.entries) != expected)
            throw Fault("Native storage edit changed unexpected catalog entries");
        if (before_contents && view->files != *before_contents)
            throw Fault("Native import readback mismatch");
        if (previous)
            for (const auto& [path, data] : view->files) {
                const auto old = previous->files.find(path);
                if (old != previous->files.end() && old->second != data)
                    throw Fault("Native import readback mismatch");
            }
        for (const auto& file : renamed)
            if (view->files.at(file.name) != file.data)
                throw Fault("Native import readback mismatch");
    } else {
        auto reader = detail::open_native_storage(staged, {}, cancelled);
        auto verifier = reader.copy->usb_host();
        verifier.set_cancel_check(cancelled);
        catalog = StorageCatalog{verifier.list(), verifier.free_bytes(), {}};
        if (storage_index(catalog.entries) != expected)
            throw Fault("Native storage edit catalog did not survive cold boot");
        if (before_contents) {
            const auto after_contents =
                detail::storage_contents(reader.copy->flash_image(), catalog);
            if (!after_contents || *after_contents != *before_contents) {
                // The fast parser could not establish equality. Verify every byte
                // using the native protocol against a fresh fork of the unchanged
                // source session before permitting any commit.
                auto source = detail::open_live_storage(storage_write_fork(), cancelled);
                auto original = source.copy->usb_host();
                original.set_cancel_check(cancelled);
                if (storage_index(original.list()) != expected)
                    throw Fault("Native optimization source catalog mismatch");
                for (const auto& entry : catalog.entries) {
                    if (entry.name.empty())
                        continue;
                    const auto path = guest_path(entry);
                    const auto bytes = original.get(path);
                    if (bytes.size() != entry.size || verifier.get(path) != bytes)
                        throw Fault("Native storage edit cold readback mismatch");
                }
                detail::close_native_storage(source, true, cancelled);
            }
        }
        for (const auto& file : renamed)
            if (verifier.get(file.name) != file.data)
                throw Fault("Native storage edit cold readback mismatch");
        detail::close_native_storage(reader, true, cancelled);
    }
    check_cancelled();
    if (writer.copy->sd_)
        writer.copy->sd_->file_write_blocked_ = false;
    catalog.obsolete_bytes = detail::obsolete_storage_bytes(writer.copy->flash_image(), catalog);
    adopt_machine(std::move(writer.copy));
    if (edit == StorageEdit::optimize)
        catalog.reclaimable_bytes = 0;
    return catalog;
}

void Session::exit_examination_mode() {
    const auto& original = machine();
    if (!original.examination_mode())
        throw Fault("Examination mode is not active.");
    if (original.serial_attached() || original.has_debug_stops() || !original.usb() ||
        original.usb()->attached() || (original.sd() && original.sd()->busy()))
        throw Fault("Pause at an idle screen and disconnect devices before a native file transfer");
    const bool giii = original.profile.id == giii_sh4a_research.id;
    const auto firmware = giii ? giii_firmware_bytes : 0x250000u;
    const auto snapshot = save_snapshot();
    const auto stage = [&] {
        auto staged = SnapshotCodec::load_with_card(snapshot, baseline_, original.sd());
        if (staged->sd_ && staged->sd_->file_backed())
            staged->sd_->file_write_blocked_ = true;
        if (staged->deep_standby()) {
            staged->key("AC/ON");
            staged->run(190'000'000);
        }
        for (unsigned i = 0; i < 120 && !staged->storage_transfer_idle(); ++i)
            staged->run(1'000'000);
        if (!staged->storage_transfer_idle() || !staged->lcd_display_enabled())
            throw Fault("Return to the main menu and try again.");
        return staged;
    };
    auto next = stage();
    if (giii) {
        // MENU toggles back to the last application if the menu is already
        // open. Probe the native LINK receiver on a disposable copy. If it
        // does not open, retry from the original state with MENU first.
        const auto receive = [](Machine& target) {
            for (const auto* key : {"E", "F4", "F2"}) {
                target.key(key);
                for (unsigned i = 0; i < 17; ++i) {
                    target.run(1'000'000);
                    if (target.storage_transfer_idle())
                        break;
                }
            }
            target.enable_serial();
            target.key("F2");
            // The OS enables the UART before it has finished drawing the
            // receive screen. Allow it to clear the FIFO and begin discovery.
            for (unsigned i = 0; i < 100 && !target.serial()->external_receiver_available(); ++i)
                target.run(200'000);
            target.run(3'000'000);
            return target.serial()->external_receiver_available();
        };
        if (!receive(*next)) {
            next = stage();
            next->key("MENU");
            next->run(50'000'000);
            if (!receive(*next))
                throw Fault("Return to the main menu and try again.");
        }
    }
    auto& guest = *next;
    if (giii) {
        detail::exit_serial_exam(guest);
        guest.serial_disconnect();
        // Wait for the OS confirmation screen without a fixed 280M-cycle pause.
        for (unsigned i = 0; i < 70; ++i) {
            guest.run(4'000'000);
            if (guest.storage_transfer_idle())
                break;
        }
    } else {
        // In exam mode a successful Protocol 7 handshake and disconnect
        // requests restoration. Asking for a directory here loses the pipe.
        // The calculator enters a key wait at the cable prompt, then
        // drops its USB pull-up after acknowledging Protocol 7 termination.
        // Advance through each transition instead of waiting out the timeout.
        const auto advance = [&](unsigned limit, const auto& completed) {
            for (unsigned i = 0; i < limit; ++i) {
                guest.run(1'000'000);
                if (completed())
                    break;
            }
        };
        guest.key("MENU");
        advance(35, [&] { return guest.storage_transfer_idle(); });
        const auto screen = guest.lcd;
        guest.usb_connect(true);
        advance(20, [&] {
            return guest.usb()->ready() || (guest.storage_transfer_idle() && guest.lcd != screen);
        });
        if (!guest.usb()->ready()) {
            guest.key("F1");
            advance(300, [&] { return guest.usb()->ready(); });
        }
        if (!guest.usb()->ready())
            throw Fault("Return to the main menu and try again.");
        auto host = guest.usb_host();
        host.enumerate();
        host.end();
        advance(120, [&] { return !guest.usb()->ready() && guest.storage_transfer_idle(); });
        guest.usb_connect(false);
        advance(90, [&] { return guest.storage_transfer_idle(); });
    }
    guest.key("EXIT");
    for (unsigned i = 0; i < 100; ++i) {
        guest.run(3'000'000);
        if (!guest.examination_mode() && guest.storage_transfer_idle())
            break;
    }
    if (guest.examination_mode() || !guest.storage_transfer_idle() ||
        !guest.lcd_display_enabled() || guest.serial_attached() || guest.usb()->attached() ||
        guest.cpu.illegal != original.cpu.illegal ||
        guest.cpu.exceptions != original.cpu.exceptions ||
        (guest.nor_status() && guest.nor_status()->busy) ||
        !std::ranges::equal(guest.flash_image().first(firmware),
                            original.flash_image().first(firmware)) ||
        (guest.sd() && (guest.sd()->busy() || !original.sd() ||
                        guest.sd()->media_digest() != original.sd()->media_digest())))
        throw Fault("Could not exit examination mode.");
    if (guest.sd_)
        guest.sd_->file_write_blocked_ = false;
    adopt_machine(std::move(next));
}

StorageCatalog Session::storage_catalog(bool measure_reclaimable) const {
    if (machine().examination_mode())
        throw Fault("Storage is unavailable during examination mode.");
    if (fat_storage(machine())) {
        auto result = read_msc_catalog();
        if (measure_reclaimable)
            result.reclaimable_bytes = 0;
        return result;
    }
    if (machine().profile.color_lcd) {
        if (machine().has_debug_stops() || machine().serial_attached())
            throw Fault("Disconnect debugger and serial transport before CG storage access");
        auto reader = fork();
        CgStorage host(reader.machine());
        StorageCatalog result{host.list(), host.free_bytes(), {}};
        host.close();
        if (!std::ranges::equal(reader.machine().flash_image(), machine().flash_image()))
            throw Fault("CG catalog unexpectedly modified flash");
        return result;
    }
    if (machine().profile.architecture == CpuArchitecture::sh3) {
        auto reader = open_sh3_storage_reader(machine());
        const auto booted = sha256(reader->flash_image());
        Sh3Storage host(*reader);
        StorageCatalog result{host.list(), host.free_bytes(), {}};
        host.close();
        if (sha256(reader->flash_image()) != booted)
            throw Fault("SH3 catalog unexpectedly modified flash");
        result.obsolete_bytes = detail::obsolete_storage_bytes(reader->flash_image(), result);
        if (measure_reclaimable) {
            try {
                Sh3Storage optimizer(*reader);
                optimizer.optimize_storage();
                const auto free_after = optimizer.free_bytes();
                if (free_after >= result.free_bytes &&
                    storage_index(optimizer.list()) == storage_index(result.entries))
                    result.reclaimable_bytes = free_after - result.free_bytes;
                optimizer.close();
            } catch (const std::exception&) {
                // This machine is disposable. Retain the original verified catalog
                // even when the firmware cannot measure reclaimable space.
                result.reclaimable_bytes.reset();
            }
        }
        return result;
    }
    if (!measure_reclaimable) {
        if (auto view = bfile_view(machine()))
            return std::move(view->catalog);
    }
    auto reader = storage_reader(machine());
    auto host = reader.copy->usb_host();
    StorageCatalog catalog{host.list(), host.free_bytes(), {}};
    catalog.obsolete_bytes = detail::obsolete_storage_bytes(reader.copy->flash_image(), catalog);
    if (measure_reclaimable) {
        try {
            host.optimize_storage();
            const auto free_after = host.free_bytes();
            if (free_after >= catalog.free_bytes &&
                storage_index(host.list()) == storage_index(catalog.entries))
                catalog.reclaimable_bytes = free_after - catalog.free_bytes;
            detail::close_native_storage(reader, false);
        } catch (const std::exception&) {
            catalog.reclaimable_bytes.reset();
        }
    } else {
        detail::close_native_storage(reader, true);
    }
    return catalog;
}

std::vector<u8> Session::export_storage(const std::string& guest_path) const {
    auto files = export_storage_batch(std::span(&guest_path, 1));
    return std::move(files.front().data);
}

namespace {
template <class Host>
std::vector<StorageFile> export_native(Host& host, std::span<const std::string> guest_paths) {
    const auto entries = host.list();
    std::vector<StorageFile> result;
    result.reserve(guest_paths.size());
    std::size_t total = 0;
    for (const auto& path : guest_paths) {
        const auto entry = std::ranges::find_if(entries, [&](const UsbEntry& file) {
            return !file.name.empty() &&
                   (file.directory.empty() ? file.name : file.directory + "/" + file.name) == path;
        });
        if (entry == entries.end())
            throw Fault("Storage export target not found");
        auto bytes = host.get(path);
        if (bytes.size() != entry->size)
            throw Fault("Storage export size mismatch");
        if (bytes.size() > Session::export_byte_limit - total)
            throw Fault("Storage export exceeds 4 MiB aggregate limit");
        total += bytes.size();
        result.push_back({path, std::move(bytes)});
    }
    return result;
}
} // namespace
std::vector<StorageFile>
Session::export_storage_batch(std::span<const std::string> guest_paths,
                              const std::function<bool()>& cancelled) const {
    if (guest_paths.empty() || guest_paths.size() > export_file_limit)
        throw Fault("Storage export requires 1..64 files");
    const std::set<std::string_view> unique(guest_paths.begin(), guest_paths.end());
    if (unique.size() != guest_paths.size())
        throw Fault("Duplicate guest export path");
    if (fat_storage(machine()))
        return export_msc_files(guest_paths, cancelled);
    if (machine().profile.color_lcd) {
        if (machine().has_debug_stops() || machine().serial_attached())
            throw Fault("Disconnect debugger and serial transport before CG storage access");
        auto reader = fork();
        CgStorage host(reader.machine(), cancelled);
        auto result = export_native(host, guest_paths);
        host.close();
        if (!std::ranges::equal(reader.machine().flash_image(), machine().flash_image()))
            throw Fault("CG export unexpectedly modified flash");
        return result;
    }
    if (machine().profile.architecture == CpuArchitecture::sh3) {
        auto reader = open_sh3_storage_reader(machine(), cancelled);
        const auto booted = sha256(reader->flash_image());
        Sh3Storage host(*reader);
        host.set_cancel_check(cancelled);
        auto result = export_native(host, guest_paths);
        host.close();
        if (sha256(reader->flash_image()) != booted)
            throw Fault("SH3 export unexpectedly modified flash");
        return result;
    }
    if (auto view = bfile_view(machine())) {
        std::vector<StorageFile> files;
        for (const auto& path : guest_paths) {
            if (cancelled && cancelled())
                throw Fault("Storage operation cancelled");
            auto it = view->files.find(path);
            if (it == view->files.end())
                break;
            files.push_back({path, std::move(it->second)});
        }
        if (files.size() == guest_paths.size())
            return files;
    }
    auto reader = storage_reader(machine(), cancelled);
    auto host = reader.copy->usb_host();
    host.set_cancel_check(cancelled);
    auto result = export_native(host, guest_paths);
    detail::close_native_storage(reader, true, cancelled);
    return result;
}

std::string detail::native_program_name(std::string_view text) {
    constexpr std::string_view minus = "\xe2\x88\x92";
    std::string name;
    while (!text.empty()) {
        if (name.size() == 8)
            throw Fault("Invalid main memory program");
        if (text.starts_with(minus)) {
            name.push_back('\x99');
            text.remove_prefix(minus.size());
        } else {
            if (u8(text.front()) < 32 || u8(text.front()) >= 127)
                throw Fault("Invalid main memory program");
            name.push_back(text.front());
            text.remove_prefix(1);
        }
    }
    return name;
}

std::string projected_program_filename(std::string_view utf8_name) {
    const auto name = detail::native_program_name(utf8_name);
    std::string filename;
    for (std::size_t i = 0; i < name.size(); ++i) {
        // PRGM's subtraction token and an ASCII hyphen have different
        // filenames in the OS-generated @MainMem/PROGRAM folder. Only
        // the first and last spaces are escaped, even in a run of spaces.
        if (u8(name[i]) == 0x99)
            filename += "_-_";
        else if (name[i] == ' ' && (i == 0 || i + 1 == name.size()))
            filename += "_s_";
        else
            filename += name[i];
    }
    return filename + ".g1m";
}

void Session::copy_storage_files(std::span<const StorageCopyRequest> requests,
                                 const std::function<bool()>& cancelled, ProgramConflict conflict) {
    if (requests.empty() || requests.size() > export_file_limit)
        throw Fault("Storage copy requires 1..64 files");
    const bool to_main = std::holds_alternative<MainMemoryPath>(requests.front().destination);
    const bool from_main = std::ranges::any_of(requests, [](const auto& request) {
        return std::holds_alternative<MainMemoryPath>(request.source);
    });
    if (machine().profile.color_lcd && (to_main || from_main))
        throw Fault("CG main memory copies are unavailable");
    const bool msc = fat_storage(machine());
    std::set<StoragePath> destinations;
    std::optional<StorageCatalog> previous;
    std::optional<std::vector<SdDirectoryEntry>> sd_entries;
    for (const auto& r : requests) {
        if ((r.directory && (r.replace_size || r.size || to_main || from_main)) ||
            (r.replace_size && to_main) || (!to_main && !destinations.insert(r.destination).second))
            throw Fault("Invalid or duplicate storage copy path");
        // An empty directory has no child file read to detect a stale clipboard.
        if (!r.directory)
            continue;
        if (cancelled && cancelled())
            throw Fault("Storage operation cancelled");
        if (const auto* path = std::get_if<std::string>(&r.source)) {
            if (!previous)
                previous = storage_catalog();
            if (path->empty() || std::ranges::none_of(previous->entries, [&](const UsbEntry& e) {
                    return e.name.empty() && e.directory == *path;
                }))
                throw Fault("Storage copy source changed; refresh storage");
        } else if (const auto* path_sd = std::get_if<std::vector<std::u16string>>(&r.source)) {
            const auto* media = machine().sd();
            if (!media || !media->present() || media->busy())
                throw Fault("Storage copy requires idle SD media and a writable destination");
            if (!sd_entries)
                sd_entries = read_sd_catalog(*media);
            const auto* children = &*sd_entries;
            for (const auto& component : *path_sd) {
                const auto it = std::ranges::find(*children, component, &SdDirectoryEntry::name);
                if (it == children->end() || !it->directory)
                    throw Fault("Storage copy source changed; refresh storage");
                children = &it->children;
            }
        }
    }
    const auto fat_action = [](const StorageCopyRequest& request) {
        return request.directory      ? SdEdit::create_directory
               : request.replace_size ? SdEdit::replace_file
                                      : SdEdit::import_file;
    };
    if (msc && !from_main && !to_main) {
        std::vector<MscCopySource> sources;
        std::set<std::string> unique_sources;
        std::size_t total = 0;
        std::vector<SdEditRequest> edits;
        for (const auto& request : requests) {
            if (cancelled && cancelled())
                throw Fault("Storage operation cancelled");
            const auto* source = std::get_if<std::string>(&request.source);
            const auto* destination = std::get_if<std::string>(&request.destination);
            if (!source || !destination || *source == *destination ||
                !unique_sources.insert(*source).second)
                throw Fault("USB copy requires distinct native storage paths");
            if (request.size > export_byte_limit - total)
                throw Fault("Storage copy exceeds the transaction size limit");
            total += request.size;
            sources.push_back({msc_path(*source), request.size});
            edits.push_back(
                {fat_action(request), msc_path(*destination), {}, {}, request.replace_size});
        }
        if (is_cg100_family(machine().profile.id))
            (void)edit_cg_filesystem(edits, cancelled, {}, sources);
        else
            (void)transact_giii_usb_storage(edits, sources, cancelled);
        return;
    }
    // Classic CG uses stock Bfile calls with longer, root-only ASCII names.
    // Keep the original spelling and let the same importer validate add-ins.
    if (machine().profile.color_lcd) {
        std::vector<std::string> sources;
        std::vector<std::string> replacements;
        for (const auto& request : requests) {
            const auto* source = std::get_if<std::string>(&request.source);
            const auto* target = std::get_if<std::string>(&request.destination);
            if (!source || !target || request.directory ||
                detail::uppercase_storage_name(*source) == detail::uppercase_storage_name(*target))
                throw Fault("CG copy requires distinct root files");
            sources.push_back(*source);
            if (request.replace_size) {
                if (!previous)
                    previous = storage_catalog();
                if (std::ranges::none_of(previous->entries, [&](const UsbEntry& entry) {
                        return entry.name == *target && entry.directory.empty() &&
                               entry.size == *request.replace_size;
                    }))
                    throw Fault("Storage copy source changed; refresh storage");
                replacements.push_back(*target);
            }
        }
        auto files = export_storage_batch(sources, cancelled);
        for (std::size_t i = 0; i < files.size(); ++i) {
            if (files[i].data.size() != requests[i].size)
                throw Fault("Storage copy source changed; refresh storage");
            files[i].name = std::get<std::string>(requests[i].destination);
        }
        import_storage_files(files, {}, {}, cancelled, replacements);
        return;
    }
    const auto check_cancelled = [&] {
        if (cancelled && cancelled())
            throw Fault("Storage operation cancelled");
    };
    if ((to_main || from_main) && machine().examination_mode())
        throw Fault("Storage is unavailable during examination mode.");
    const bool to_sd =
        std::holds_alternative<std::vector<std::u16string>>(requests.front().destination);
    const auto* card = machine().sd();
    const bool from_sd = std::ranges::any_of(requests, [](const auto& request) {
        return std::holds_alternative<std::vector<std::u16string>>(request.source);
    });
    if ((from_sd || to_sd) &&
        (!card || !card->present() || card->busy() || (to_sd && !card->writable())))
        throw Fault("Storage copy requires idle SD media and a writable destination");
    std::vector<std::string> native_sources;
    std::vector<std::string> native_names;
    std::set<StoragePath> sources;
    std::vector<std::string> directories;
    struct Batch {
        std::vector<StorageFile> files;
        std::vector<std::string> replacements;
    };
    std::map<std::string, Batch> batches;
    std::set<std::pair<std::string, std::string>> native_targets;
    std::size_t total = 0;
    for (const auto& request : requests) {
        check_cancelled();
        if (!sources.insert(request.source).second || request.source == request.destination ||
            to_main != std::holds_alternative<MainMemoryPath>(request.destination) ||
            to_sd != std::holds_alternative<std::vector<std::u16string>>(request.destination))
            throw Fault("Invalid or duplicate storage copy path");
        if (request.size > (to_sd ? copy_byte_limit : export_byte_limit) - total)
            throw Fault("Storage copy exceeds the transaction size limit");
        total += request.size;
        if (const auto* path = std::get_if<std::string>(&request.source)) {
            if (request.directory) {
                if (!msc && !decode_storage_component(*path, 8))
                    throw Fault("Invalid native storage copy source");
            } else {
                if (!msc &&
                    (!catalog_file_path(*path) || !request.size || request.size > 768 * 1024))
                    throw Fault("Invalid native storage copy source");
                native_sources.push_back(*path);
            }
        } else if (const auto* sd = std::get_if<std::vector<std::u16string>>(&request.source);
                   sd && sd->empty()) {
            throw Fault("Cannot copy a volume root");
        }
        if (to_main) {
            const auto& dest = std::get<MainMemoryPath>(request.destination);
            if (dest.category != "PROGRAM")
                throw Fault("Invalid main memory program");
            native_names.push_back(detail::native_program_name(dest.name));
        } else if (to_sd) {
            const auto& path = std::get<std::vector<std::u16string>>(request.destination);
            if (path.empty())
                throw Fault("Cannot copy to a volume root without a filename");
        } else if (msc) {
            const auto& target = std::get<std::string>(request.destination);
            (void)msc_path(target);
        } else {
            const auto& target = std::get<std::string>(request.destination);
            if (request.directory) {
                if (!detail::valid_storage_component(target, 8))
                    throw Fault("expected uppercase guest 8.3 path (one optional directory)");
                directories.push_back(target);
                continue;
            }
            if (!request.size || request.size > 768 * 1024)
                throw Fault("Native storage supports nonempty files up to 768 KiB");
            const auto [dir, name] =
                detail::split_storage_path(detail::uppercase_storage_name(target));
            if (!native_targets.emplace(dir, name).second)
                throw Fault("Invalid or duplicate storage copy path");
            if (request.replace_size) {
                if (!previous)
                    previous = storage_catalog();
                const auto actual = target.substr(dir.empty() ? 0 : dir.size() + 1);
                if (std::ranges::none_of(previous->entries, [&](const UsbEntry& e) {
                        return e.name == actual && e.directory == dir &&
                               e.size == *request.replace_size;
                    }))
                    throw Fault("Storage copy source changed; refresh storage");
                batches[dir].replacements.push_back(actual);
            }
        }
    }
    // Read from the unchanged source filesystem. Native exports operate on a
    // disposable machine, while SD streaming is read-only on the owner thread.
    auto native = native_sources.empty() ? std::vector<StorageFile>{}
                                         : export_storage_batch(native_sources, cancelled);
    auto ram = from_main ? main_memory_files() : std::vector<StorageFile>{};
    std::vector<StorageFile> flash_files;
    std::vector<SdEditRequest> sd_files;
    std::size_t native_index = 0;
    for (std::size_t i = 0; i < requests.size(); ++i) {
        check_cancelled();
        const auto& request = requests[i];
        if (request.directory) {
            if (to_sd)
                sd_files.push_back({SdEdit::create_directory,
                                    std::get<std::vector<std::u16string>>(request.destination),
                                    {},
                                    {},
                                    {}});
            continue;
        }
        std::vector<u8> data;
        if (const auto* path = std::get_if<std::string>(&request.source)) {
            auto& file = native.at(native_index++);
            if (file.name != *path || file.data.size() != request.size)
                throw Fault("Storage copy source changed; refresh storage");
            data = std::move(file.data);
        } else if (const auto* origin = std::get_if<MainMemoryPath>(&request.source)) {
            auto file = std::ranges::find_if(
                ram, [&](const auto& candidate) { return main_memory_path(candidate) == *origin; });
            if (file == ram.end() || file->data.size() != request.size)
                throw Fault("Storage copy source changed; refresh storage");
            data = std::move(file->data);
        } else {
            const auto& sd_path = std::get<std::vector<std::u16string>>(request.source);
            data.reserve(request.size);
            stream_sd_file(
                *card, sd_path, request.size,
                [&](std::span<const u8> chunk) {
                    data.insert(data.end(), chunk.begin(), chunk.end());
                },
                cancelled);
            if (data.size() != request.size)
                throw Fault("SD copy source size mismatch");
        }
        if (to_main) {
            const auto& name = native_names.at(i);
            if (!name.empty()) {
                // A single-program archive has one fixed-width name field.
                // Validate the original before touching it and the result again
                // in edit_main_programs before submitting any native transfer.
                if (inspect_g1m_programs(data).size() != 1)
                    throw Fault("Invalid G1M program count");
                std::fill_n(data.begin() + 60, 8, u8{0});
                std::ranges::copy(name, data.begin() + 60);
            }
            flash_files.push_back({name, std::move(data)});
        } else if (to_sd || msc)
            sd_files.push_back({fat_action(request),
                                to_sd ? std::get<std::vector<std::u16string>>(request.destination)
                                      : msc_path(std::get<std::string>(request.destination)),
                                {},
                                std::move(data),
                                request.replace_size});
        else {
            const auto [dir, name] = detail::split_storage_path(
                detail::uppercase_storage_name(std::get<std::string>(request.destination)));
            batches[dir].files.push_back({name, std::move(data)});
        }
    }
    check_cancelled();
    if (to_main)
        edit_main_programs(flash_files, false, conflict, {}, cancelled);
    else if (to_sd)
        edit_sd(sd_files, cancelled);
    else if (msc)
        (void)edit_giii_usb_storage(sd_files, cancelled);
    else {
        // Protocol 7 writes one native directory per transfer. Keep every
        // mkdir and each transfer private until the entire selection passes.
        if (directories.empty() && batches.size() == 1) {
            const auto& [directory, batch] = *batches.begin();
            import_storage_files(batch.files, directory, {}, cancelled, batch.replacements);
            return;
        }
        Session transaction;
        transaction.machine_ = storage_write_fork();
        transaction.baseline_ = baseline_;
        transaction.saved_flash_digest_ = saved_flash_digest_;
        for (const auto& directory : directories)
            transaction.edit_storage(StorageEdit::create_directory, std::span(&directory, 1),
                                     cancelled);
        for (const auto& [directory, batch] : batches)
            transaction.import_storage_files(batch.files, directory, {}, cancelled,
                                             batch.replacements);
        check_cancelled();
        adopt_machine(std::move(transaction.machine_));
    }
}
} // namespace emu98
