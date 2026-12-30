#include "native_storage.hpp"
#include "storage_usage.hpp"
#include "emu98/snapshot.hpp"
#include "emu98/g1a.hpp"
#include <algorithm>
#include <map>
#include <set>
namespace emu98 {
namespace {
using detail::uppercase_storage_name;
bool valid_name(const std::string& n) {
    auto dot = n.find('.');
    if (dot == std::string::npos || dot == 0 || dot > 8)
        return false;
    for (std::size_t i = 0; i < dot; ++i) {
        char c = n[i];
        if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_'))
            return false;
    }
    return detail::valid_storage_component(std::string_view(n).substr(dot + 1), 3);
}
void check_storage_machine(const Machine& copy) {
    const auto nor = copy.nor_status();
    if (copy.cpu.illegal || copy.cpu.exceptions || (nor && (nor->busy || nor->rejected)))
        throw Fault("Native storage encountered an unexpected CPU or NOR state");
}
void wait_usb_ready(Machine& machine, const std::function<bool()>& cancelled) {
    detail::storage_run(machine, 12'000'000, cancelled);
    for (unsigned i = 0; i < 48 && !machine.usb()->ready(); ++i)
        detail::storage_run(machine, 1'000'000, cancelled);
}
} // namespace

namespace detail {
static std::unique_ptr<Machine> boot_storage_copy(std::span<const u8> image, NorProfile nor,
                                                  const std::function<bool()>& cancelled) {
    if (!matches_profile(image, gii_sh4a))
        throw Fault("Native storage requires a structurally valid SH4A flash image");
    auto copy = std::make_unique<Machine>(image, false, std::move(nor));
    copy->enable_usb();
    boot_storage_idle(*copy, cancelled);
    check_storage_machine(*copy);
    const auto booted = copy->flash_image();
    // Native cold boot may normalize the storage metadata sector. Never allow
    // changes outside it, regardless of the boot/OS fingerprints. The catalog
    // and requested files are verified by the real native USB protocol.
    constexpr std::size_t metadata_begin = 0x270000, metadata_end = 0x280000;
    const bool unchanged = std::equal(image.begin(), image.end(), booted.begin());
    const bool metadata_only =
        std::equal(image.begin(), image.begin() + metadata_begin, booted.begin()) &&
        std::equal(image.begin() + metadata_end, image.end(), booted.begin() + metadata_end);
    if (!unchanged && !metadata_only)
        throw Fault("Native storage changed unexpected flash during cold boot");
    return copy;
}
NativeStorageTransaction open_native_storage(std::span<const u8> image, NorProfile nor,
                                             const std::function<bool()>& cancelled) {
    auto copy = boot_storage_copy(image, std::move(nor), cancelled);
    const auto booted = copy->flash_image();
    std::vector<u8> post_boot(booted.begin(), booted.end());
    copy->usb_connect(true);
    storage_run(*copy, 20'000'000, cancelled);
    copy->key("F1");
    wait_usb_ready(*copy, cancelled);
    auto host = copy->usb_host();
    host.set_cancel_check(cancelled);
    host.enumerate();
    return {std::move(copy), std::move(post_boot), false, {}, false, false, 0};
}
NativeStorageTransaction open_live_storage(std::unique_ptr<Machine> copy,
                                           const std::function<bool()>& cancelled, bool main_only) {
    const auto nor = copy->nor_status();
    if (!matches_profile(copy->flash_image(), gii_sh4a) ||
        (nor && (!main_only || nor->busy || nor->rejected || nor->mode != "array")) ||
        (copy->sd() && copy->sd()->busy()) || copy->serial_attached() ||
        !copy->storage_transfer_idle())
        throw Fault("Native file transfer requires an idle calculator, idle SD, and no "
                    "attached serial device or breakpoints");
    if (!copy->usb() || copy->usb()->attached())
        throw Fault("Native file transfer requires an initialized, disconnected USB controller; "
                    "reopen a legacy state before writing");
    const auto flash = copy->flash_image();
    std::vector<u8> before(flash.begin(), flash.end());
    const auto screen = copy->lcd;
    const auto* card = copy->sd();
    const auto card_digest = card ? card->media_digest() : std::string{};
    const bool card_writable = card && card->writable(), card_modified = card && card->modified();
    const u64 card_writes = card ? card->sectors_written() : 0;
    copy->usb_connect(true);
    storage_run(*copy, 20'000'000, cancelled);
    if (!copy->usb()->ready()) {
        // The original OS opens the connection-mode dialog on attach. In LINK's
        // communication menu, it instead expects RECV (F2). No OS memory is patched.
        // These key actions are confined to the disposable running-state fork;
        // an unsuccessful enumeration never touches the original session.
        const bool unchanged = copy->lcd == screen;
        // A cursor blink or an animation can change the screen without opening
        // the cable dialog. Retry the other native action on the exact pre-key
        // fork, never on a guest already altered by the failed action.
        const auto checkpoint = SnapshotCodec::save(*copy, before);
        copy->key(unchanged ? "F2" : "F1");
        wait_usb_ready(*copy, cancelled);
        if (!copy->usb()->ready()) {
            const auto* retry_card = copy->sd();
            copy = SnapshotCodec::load_with_card(checkpoint, before, retry_card);
            copy->key(unchanged ? "F1" : "F2");
            wait_usb_ready(*copy, cancelled);
        }
    }
    auto host = copy->usb_host();
    host.set_cancel_check(cancelled);
    host.enumerate();
    check_storage_machine(*copy);
    if (!std::equal(before.begin(), before.end(), copy->flash_image().begin()))
        throw Fault("Opening native file transfer modified flash unexpectedly");
    return {std::move(copy), std::move(before), true,       card_digest,
            card_writable,   card_modified,     card_writes};
}
void close_native_storage(NativeStorageTransaction& transaction, bool read_only,
                          const std::function<bool()>& cancelled) {
    auto& copy = *transaction.copy;
    auto host = copy.usb_host();
    host.set_cancel_check(cancelled);
    host.end();
    copy.usb_connect(false);
    storage_run(copy, 20'000'000, cancelled);
    if (transaction.live) {
        // Acknowledge the original LINK completion dialog. The guest stays in
        // its communication application, just as after a physical transfer.
        copy.key("EXIT");
        storage_run(copy, 12'000'000, cancelled);
        for (unsigned i = 0; i < 48 && !copy.storage_transfer_idle(); ++i)
            storage_run(copy, 1'000'000, cancelled);
        if (!copy.storage_transfer_idle() || copy.usb()->attached())
            throw Fault("Native file transfer did not return to a disconnected idle state");
    }
    check_storage_machine(copy);
    if (transaction.live) {
        const auto* card = copy.sd();
        if (card ? (card->busy() || card->media_digest() != transaction.sd_digest ||
                    card->writable() != transaction.sd_writable ||
                    card->modified() != transaction.sd_modified ||
                    card->sectors_written() != transaction.sd_writes)
                 : !transaction.sd_digest.empty())
            throw Fault("Native internal storage operation changed the SD card");
    }
    const auto flash = copy.flash_image();
    const auto end = transaction.post_boot.begin() + (read_only ? flash.size() : 0x250000);
    if (!std::equal(transaction.post_boot.begin(), end, flash.begin()))
        throw Fault(read_only ? "Read-only native storage changed disposable flash"
                              : "Native storage import modified Bootcode or OS");
}

namespace {
using Catalog = std::map<std::pair<std::string, std::string>, u32>;
Catalog catalog_map(const std::vector<UsbEntry>& entries) {
    Catalog result;
    for (const auto& entry : entries)
        result.emplace(std::pair{entry.directory, entry.name}, entry.size);
    return result;
}
} // namespace
void import_native_storage(NativeStorageTransaction& transaction,
                           std::span<const StorageFile> files, std::string_view directory,
                           const NorProfile& nor, const std::function<void(std::size_t)>& progress,
                           const std::function<bool()>& cancelled,
                           std::span<const std::string> replace_existing) {
    auto host = transaction.copy->usb_host();
    host.set_cancel_check(cancelled);
    auto expected = catalog_map(host.list());
    const std::string dir(directory);
    if (!dir.empty() && !expected.contains({dir, {}}))
        throw Fault("Import destination directory not found");
    const auto free = host.free_bytes();
    std::size_t bytes = 0;
    std::set<std::string> approved(replace_existing.begin(), replace_existing.end());
    std::vector<std::string> targets, removals;
    const auto full = [&](const std::string& name) {
        return dir.empty() ? name : dir + "/" + name;
    };
    const auto before = inspect_bfile(transaction.post_boot);
    for (const auto& file : files) {
        const auto name = uppercase_storage_name(file.name);
        auto dest = name;
        for (const auto& [path, size] : expected) {
            (void)size;
            if (uppercase_storage_name(path.first) == dir &&
                uppercase_storage_name(path.second) == name) {
                if (!approved.erase(path.second) || path.first != dir)
                    throw Fault("Refusing to overwrite " + full(name));
                dest = path.second;
                removals.push_back(full(dest));
            }
        }
        // Deleting an entry in the append-only Bfile system need not
        // reclaim its data sectors. Never count them as available space.
        if (bytes > free || file.data.size() > free - bytes)
            throw Fault("Native import exceeds available storage");
        bytes += file.data.size();
        expected.insert_or_assign({dir, dest}, u32(file.data.size()));
        targets.push_back(full(dest));
    }
    if (!approved.empty())
        throw Fault("Storage copy source changed; refresh storage");
    if (!std::equal(transaction.post_boot.begin(), transaction.post_boot.end(),
                    transaction.copy->flash_image().begin()))
        throw Fault("Native storage preflight changed disposable flash");
    for (const auto& path : removals)
        host.remove_file(path);
    for (std::size_t i = 0; i < files.size(); ++i) {
        host.put(targets[i], files[i].data);
        if (progress)
            progress(i + 1);
    }
    const auto entries = host.list();
    if (catalog_map(entries) != expected)
        throw Fault("Native import changed unexpected catalog entries");
    const auto contents =
        storage_contents(transaction.copy->flash_image(), StorageCatalog{entries, 0, {}});
    for (std::size_t i = 0; i < files.size(); ++i) {
        if (cancelled && cancelled())
            throw Fault("Storage operation cancelled");
        const auto& path = targets[i];
        if (contents ? contents->at(path) != files[i].data : host.get(path) != files[i].data)
            throw Fault("Native import readback mismatch");
    }
    detail::close_native_storage(transaction, false, cancelled);
    const auto staged = transaction.copy->flash_image();
    // Inspect the actual flash after LINK has flushed and disconnected.
    // A second boot is only needed for an unrecognised allocation format.
    if (auto view = inspect_bfile(staged)) {
        if (catalog_map(view->catalog.entries) != expected)
            throw Fault("Native import changed unexpected catalog entries");
        for (std::size_t i = 0; i < files.size(); ++i)
            if (view->files.at(targets[i]) != files[i].data)
                throw Fault("Native import readback mismatch");
        if (before)
            for (const auto& [name, data] : before->files)
                if (std::ranges::find(targets, name) == targets.end() &&
                    view->files.at(name) != data)
                    throw Fault("Native import readback mismatch");
        return;
    }
    auto reader = detail::open_native_storage(staged, nor, cancelled);
    auto verifier = reader.copy->usb_host();
    verifier.set_cancel_check(cancelled);
    if (catalog_map(verifier.list()) != expected)
        throw Fault("Native import catalog did not survive cold boot");
    for (std::size_t i = 0; i < files.size(); ++i)
        if (verifier.get(targets[i]) != files[i].data)
            throw Fault("Native import cold readback mismatch");
    detail::close_native_storage(reader, true, cancelled);
}
void validate_storage_import(std::span<const StorageFile> files, std::string_view directory,
                             std::size_t max_g1a_size) {
    if (!max_g1a_size || max_g1a_size > native_storage_capacity)
        throw Fault("invalid G1A research size limit");
    if (!directory.empty() && !detail::valid_storage_component(directory, 8))
        throw Fault("invalid native import directory");
    if (files.empty())
        throw Fault("Native import requires at least one file");
    std::set<std::string> seen;
    for (const auto& f : files) {
        auto n = uppercase_storage_name(f.name);
        if (!valid_name(n) || !seen.insert(n).second || f.data.empty() ||
            f.data.size() > (n.ends_with(".G1A") ? max_g1a_size : native_storage_capacity))
            throw Fault("invalid/duplicate native storage file: " + f.name);
        if (n.ends_with(".G1A"))
            (void)inspect_g1a(f.data);
    }
}
} // namespace detail
std::vector<u8> Machine::stage_files(std::span<const u8> image, std::span<const StorageFile> files,
                                     const NorProfile& nor, std::size_t max_g1a_size,
                                     std::string_view directory) {
    detail::validate_storage_import(files, directory, max_g1a_size);
    auto transaction = detail::open_native_storage(image, nor);
    detail::import_native_storage(transaction, files, directory, nor);
    const auto staged = transaction.copy->flash_image();
    return {staged.begin(), staged.end()};
}
} // namespace emu98
