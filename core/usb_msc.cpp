#include "usb_msc.hpp"
#include "emu98/session.hpp"
#include "emu98/storage_path.hpp"
#include "cg_storage.hpp"
#include <map>
#include <algorithm>

namespace emu98 {
namespace {
constexpr unsigned packet_bytes = 64, block_bytes = 512, max_read_blocks = 8;
constexpr u32 cbw_signature = 0x43425355, csw_signature = 0x53425355;
u32 little32(std::span<const u8> bytes) {
    return u32(bytes[0]) | u32(bytes[1]) << 8 | u32(bytes[2]) << 16 | u32(bytes[3]) << 24;
}
u32 big32(std::span<const u8> bytes) {
    return u32(bytes[0]) << 24 | u32(bytes[1]) << 16 | u32(bytes[2]) << 8 | u32(bytes[3]);
}
void put_le32(std::span<u8> bytes, u32 value) {
    for (unsigned i = 0; i < 4; ++i)
        bytes[i] = u8(value >> (8 * i));
}
} // namespace
namespace detail {
MscInterface parse_msc_configuration(std::span<const u8> data) {
    if (data.size() < 9 || data[0] != 9 || data[1] != 2 || !data[5] || data[4] != 1 ||
        (std::size_t(data[2]) | std::size_t(data[3]) << 8) != data.size())
        throw Fault("Invalid USB mass-storage configuration");
    MscInterface result{data[5], 0, 0, 0};
    bool matched = false;
    for (std::size_t pos = 9; pos < data.size();) {
        const auto len = data[pos];
        if (len < 2 || len > data.size() - pos)
            throw Fault("Invalid USB mass-storage descriptor length");
        auto d = data.subspan(pos, len);
        if (d[1] == 4) {
            if (len < 9 || matched || d[3] != 0 || d[4] != 2 || d[5] != 8 || d[6] != 6 ||
                d[7] != 0x50)
                throw Fault("Expected one SCSI Bulk-Only mass-storage interface");
            result.interface_number = d[2];
            matched = true;
        } else if (d[1] == 5) {
            if (!matched || len < 7 || (d[3] & 3) != 2 || d[4] != packet_bytes || d[5] != 0 ||
                (d[2] & 0x70) || !(d[2] & 15))
                throw Fault("Unsupported mass-storage bulk endpoint");
            auto& endpoint = d[2] & 0x80 ? result.in_endpoint : result.out_endpoint;
            if (endpoint)
                throw Fault("Duplicate mass-storage bulk endpoint");
            endpoint = d[2];
        }
        pos += len;
    }
    if (!matched || !result.in_endpoint || !result.out_endpoint)
        throw Fault("USB mass-storage endpoints missing");
    return result;
}
std::array<u8, 31> make_msc_cbw(u32 tag, u32 bytes, std::span<const u8> cdb, bool data_out) {
    if (cdb.empty() || cdb.size() > 16)
        throw Fault("Invalid SCSI command length");
    std::array<u8, 31> cbw{};
    auto out = std::span(cbw);
    put_le32(out.first(4), cbw_signature);
    put_le32(out.subspan(4, 4), tag);
    put_le32(out.subspan(8, 4), bytes);
    cbw[12] = bytes && !data_out ? 0x80 : 0;
    cbw[14] = u8(cdb.size());
    std::ranges::copy(cdb, cbw.begin() + 15);
    return cbw;
}
void validate_msc_csw(std::span<const u8> csw, u32 tag, u32 requested, u32 received) {
    if (csw.size() != 13 || little32(csw.first(4)) != csw_signature ||
        little32(csw.subspan(4, 4)) != tag || received > requested ||
        little32(csw.subspan(8, 4)) != requested - received || csw[12] != 0 ||
        received != requested)
        throw Fault("Incomplete or unsuccessful USB mass-storage command");
}
} // namespace detail

UsbMassStorageHost::UsbMassStorageHost(Machine& machine, UsbController& controller)
    : m_(machine), u_(controller), exception_baseline_(machine.cpu.exceptions) {}
UsbMassStorageHost Machine::usb_mass_storage_host() {
    if (!profile.color_lcd || !usb_ || has_debug_stops())
        throw Fault("Mass-storage host requires an enabled CG controller and debugger off");
    return UsbMassStorageHost(*this, *usb_);
}
void UsbMassStorageHost::run(u64 cycles) {
    m_.run(cycles);
    if (m_.at_breakpoint() || m_.cpu.illegal || m_.cpu.exceptions != exception_baseline_)
        throw Fault("Guest stopped or faulted during USB mass-storage transfer");
}
std::vector<u8> UsbMassStorageHost::packet(unsigned pipe) {
    for (unsigned i = 0; i < 5000; ++i) {
        try {
            return u_.take_in(pipe);
        } catch (const UsbNak&) {
            run(20'000);
        }
    }
    throw Fault("USB mass-storage IN timeout");
}
std::vector<u8> UsbMassStorageHost::control_read(u8 bm, u8 request, u16 value, u16 index,
                                                 u16 length) {
    u_.setup(bm, request, value, index, length);
    run(2'000'000);
    std::vector<u8> data;
    while (data.size() < length) {
        const auto part = packet(0);
        if (part.size() > length - data.size())
            throw Fault("Oversized USB control reply");
        data.insert(data.end(), part.begin(), part.end());
        if (part.size() < packet_bytes)
            break;
        run(20'000);
    }
    if (data.size() != length)
        throw Fault("Truncated USB control reply");
    run(500'000);
    u_.control_read_status();
    run(500'000);
    u_.finish_read_status();
    return data;
}
void UsbMassStorageHost::control_write(u8 request, u16 value) {
    u_.setup(0, request, value, 0, 0);
    run(1'000'000);
    if (request != 5) {
        u_.control_write_status();
        run(1'000'000);
    }
}
void UsbMassStorageHost::enumerate() {
    if (blocks_ || !u_.ready() || u_.byte_controller() || u_.active())
        throw Fault("USB mass-storage controller not ready for enumeration");
    u_.reset_bus();
    run(2'000'000);
    const auto device = control_read(0x80, 6, 0x100, 0, 18);
    if (device[0] != 18 || device[1] != 1 || device[7] != packet_bytes || device[8] != 0xcf ||
        device[9] != 7 || device[17] != 1)
        throw Fault("Unsupported native USB mass-storage device");
    control_write(5, 7);
    const auto header = control_read(0x80, 6, 0x200, 0, 9);
    const auto length = u16(u16(header[2]) | u16(header[3]) << 8);
    if (length < 32 || length > 1024)
        throw Fault("Invalid USB mass-storage configuration length");
    const auto iface = detail::parse_msc_configuration(control_read(0x80, 6, 0x200, 0, length));
    control_write(9, iface.configuration);
    if (u_.state_ != 0x30)
        throw Fault("USB mass-storage configuration did not complete");
    bool out = false;
    for (unsigned i = 1; i < u_.pipes_.size(); ++i) {
        const auto& pipe = u_.pipes_[i];
        const auto cfg = pipe.cfg & 0xc01fu;
        if (pipe.maxp != packet_bytes)
            continue;
        if (cfg == (0x4000u | iface.out_endpoint))
            out = true;
        if (cfg == (0x4010u | (iface.in_endpoint & 15u))) {
            if (in_pipe_)
                throw Fault("Ambiguous mass-storage IN pipe");
            in_pipe_ = i;
        }
    }
    if (!out || !in_pipe_)
        throw Fault("Native USB mass-storage pipe mapping missing");
    out_endpoint_ = iface.out_endpoint;
    if (control_read(0xa1, 0xfe, 0, iface.interface_number, 1).front() != 0)
        throw Fault("Multiple mass-storage LUNs are not supported");
    constexpr std::array<u8, 6> inquiry{0x12, 0, 0, 0, 36, 0};
    const auto identity = command(inquiry, 36);
    if ((identity[0] & 31) != 0 || !(identity[1] & 0x80))
        throw Fault("Expected a removable direct-access SCSI disk");
    constexpr std::array<u8, 6> ready{};
    (void)command(ready, 0);
    constexpr std::array<u8, 6> sense{3, 0, 0, 0, 18, 0};
    (void)command(sense, 18);
    constexpr std::array<u8, 10> capacity{0x25};
    const auto geometry = command(capacity, 8);
    const auto last = big32(std::span(geometry).first(4));
    if (big32(std::span(geometry).last(4)) != block_bytes ||
        last >= m_.profile.flash_bytes / block_bytes)
        throw Fault("Unsupported USB mass-storage capacity");
    blocks_ = last + 1;
}
void UsbMassStorageHost::send(std::span<const u8> data) {
    for (unsigned i = 0; i < 5000; ++i) {
        try {
            u_.bulk_out(out_endpoint_, data);
            run(20'000);
            return;
        } catch (const UsbNak&) {
            run(20'000);
        }
    }
    throw Fault("USB mass-storage OUT timeout");
}
std::vector<u8> UsbMassStorageHost::command(std::span<const u8> cdb, u32 bytes,
                                            std::span<const u8> outgoing) {
    if (!in_pipe_ || !out_endpoint_ || bytes > max_read_blocks * block_bytes ||
        (!outgoing.empty() && outgoing.size() != bytes))
        throw Fault("USB mass-storage command outside transport bounds");
    const auto tag = ++tag_;
    send(detail::make_msc_cbw(tag, bytes, cdb, !outgoing.empty()));
    while (!outgoing.empty()) {
        const auto n = std::min<std::size_t>(packet_bytes, outgoing.size());
        send(outgoing.first(n));
        outgoing = outgoing.subspan(n);
    }
    std::vector<u8> data;
    data.reserve(bytes);
    const bool data_out = cdb[0] == 0x2a;
    while (!data_out && data.size() < bytes) {
        const auto part = packet(in_pipe_);
        if (part.size() > bytes - data.size())
            throw Fault("Oversized USB mass-storage data packet");
        data.insert(data.end(), part.begin(), part.end());
        // A continuous-transfer FIFO can already own several packets.
        // Only advance the guest on NAK, when it must produce more data.
        // The final BEMP/CSW transition is handled by the same polling path.
        if (part.size() < packet_bytes)
            break;
    }
    const auto csw = packet(in_pipe_);
    detail::validate_msc_csw(csw, tag, bytes, data_out ? bytes : u32(data.size()));
    run(20'000);
    return data;
}
std::vector<u8> UsbMassStorageHost::read_blocks(u32 lba, unsigned count) {
    if (!blocks_ || !count || count > max_read_blocks || lba >= blocks_ || count > blocks_ - lba)
        throw Fault("USB mass-storage read outside logical disk");
    const std::array<u8, 10> cdb{0x28,    0, u8(lba >> 24),  u8(lba >> 16), u8(lba >> 8),
                                 u8(lba), 0, u8(count >> 8), u8(count),     0};
    return command(cdb, count * block_bytes);
}
void UsbMassStorageHost::write_block(u32 lba, std::span<const u8> bytes) {
    if (!blocks_ || lba >= blocks_ || bytes.size() != block_bytes)
        throw Fault("USB mass-storage write outside logical disk");
    const std::array<u8, 10> cdb{0x2a, 0, u8(lba >> 24), u8(lba >> 16), u8(lba >> 8), u8(lba), 0, 0,
                                 1,    0};
    (void)command(cdb, block_bytes, bytes);
}
void UsbMassStorageHost::eject() {
    if (!blocks_ || !u_.ready())
        throw Fault("USB mass-storage disk is not mounted");
    constexpr std::array<u8, 6> stop{0x1b, 0, 0, 0, 2, 0};
    const auto tag = ++tag_;
    send(detail::make_msc_cbw(tag, 0, stop));
    bool acknowledged = false;
    for (unsigned i = 0; i < 5000 && u_.ready(); ++i) {
        try {
            detail::validate_msc_csw(u_.take_in(in_pipe_), tag, 0, 0);
            acknowledged = true;
            break;
        } catch (const UsbNak&) {
            run(20'000);
        }
    }
    // A device-initiated disconnect specifically during eject is not treated
    // as a successful CSW. The enclosing transaction must still read back
    // the committed files after a cold restart.
    if (!acknowledged && u_.ready())
        throw Fault("USB mass-storage eject timeout");
    run(100'000'000);
    m_.usb_connect(false);
    run(60'000'000);
    if (u_.attached() || (m_.nor_status() && m_.nor_status()->busy))
        throw Fault("USB mass-storage eject did not settle");
    blocks_ = 0;
}
std::vector<u8>
UsbMassStorageHost::read_volume(const std::function<void(std::size_t, std::size_t)>& progress) {
    if (!blocks_)
        throw Fault("Enumerate the mass-storage device first");
    std::vector<u8> disk;
    disk.reserve(std::size_t(blocks_) * block_bytes);
    if (progress)
        progress(0, blocks_);
    for (u32 lba = 0; lba < blocks_;) {
        const auto count = std::min<u32>(max_read_blocks, blocks_ - lba);
        const auto data = read_blocks(lba, count);
        disk.insert(disk.end(), data.begin(), data.end());
        lba += count;
        if (progress)
            progress(lba, blocks_);
    }
    return disk;
}
namespace {
std::optional<UsbMassStorageHost> try_open_cg_disk(Machine& guest) {
    const auto exceptions = guest.cpu.exceptions;
    const auto initial = guest.lcd_generation;
    auto host = guest.usb_mass_storage_host();
    guest.usb_connect(true);
    // Select USB flash once the guest has drawn its connection prompt and gone idle.
    for (unsigned i = 0; i < 30 && !guest.usb()->ready(); ++i) {
        guest.run(10'000'000);
        if (guest.cpu.exceptions != exceptions || guest.cpu.illegal)
            throw Fault("Guest fault opening CG USB storage");
        if (i >= 4 && guest.cpu.sleeping && guest.lcd_generation != initial &&
            !guest.usb()->ready()) {
            guest.key(is_cg100_family(guest.profile.id) ? "1" : "F1");
            for (unsigned j = 0; j < 200 && !guest.usb()->ready(); ++j)
                guest.run(5'000'000);
            break;
        }
    }
    if (guest.cpu.exceptions != exceptions || guest.cpu.illegal)
        throw Fault("Guest fault selecting CG USB storage");
    if (!guest.usb()->ready())
        return std::nullopt;
    host.enumerate();
    return host;
}
UsbMassStorageHost open_cg_disk(Machine& guest) {
    if (auto host = try_open_cg_disk(guest))
        return *host;
    throw Fault("Native USB storage unavailable; return to an idle calculation screen and retry");
}
// Compare file identities and bytes, not FAT allocation positions or timestamps.
// The native @MainMem projection is generated on each USB connection. It is
// reserved for the guest and never a target of this ordinary storage editor.
using Files = std::map<std::vector<std::u16string>, std::vector<u8>>;
void collect_files(Files& files, std::span<const u8> disk,
                   const std::vector<SdDirectoryEntry>& entries,
                   const std::vector<std::u16string>& path = {}) {
    for (const auto& entry : entries) {
        auto next = path;
        next.push_back(entry.name);
        if (entry.directory) {
            // Distinguish even empty directories using a trailing empty component.
            auto marker = next;
            marker.emplace_back();
            if (!files.emplace(marker, std::vector<u8>{}).second)
                throw Fault("Duplicate native FAT directory");
            collect_files(files, disk, entry.children, next);
        } else if (!files.emplace(next, read_fat_image_file(disk, next)).second)
            throw Fault("Duplicate native FAT file");
    }
}
Files storage_contents(std::span<const u8> disk) {
    Files result;
    collect_files(result, disk, inspect_fat_image(disk).entries);
    return result;
}
std::u16string ascii_lower(std::u16string name) {
    for (auto& c : name)
        if (c >= u'A' && c <= u'Z')
            c = char16_t(c + (u'a' - u'A'));
    return name;
}
bool mainmem_name(const std::u16string& name) {
    return ascii_lower(name) == u"@mainmem";
}

void check_source(const Machine& m) {
    if (!m.profile.color_lcd || !m.usb() || m.usb()->attached() || m.serial_attached() ||
        m.cpu.exceptions || m.cpu.illegal || m.has_debug_stops() || !m.storage_transfer_idle() ||
        !m.lcd_display_enabled())
        throw Fault("CG USB capture requires an idle, detached calculator with debugger off");
}
void check_cancelled(const std::function<bool()>& cancelled) {
    if (cancelled && cancelled())
        throw Fault("CG USB storage operation cancelled");
}
// A catalog is not a raw export. Never return this sparse view as a disk
// image. Fetch both FAT copies and every allocated cluster, skip free LBAs.
std::vector<u8> read_allocated(UsbMassStorageHost& host, const std::function<bool()>& cancelled) {
    std::vector<u8> disk(std::size_t(host.blocks()) * block_bytes);
    std::vector<u8> loaded(host.blocks());
    const auto fetch = [&](u32 lba, u32 count) {
        check_cancelled(cancelled);
        const auto data = host.read_blocks(lba, count);
        std::ranges::copy(data, disk.begin() + std::ptrdiff_t(lba * block_bytes));
        std::fill_n(loaded.begin() + lba, count, u8(1));
    };
    fetch(0, 1);
    const auto boot = little32(std::span(disk).subspan(454, 4));
    if (!boot || boot >= host.blocks() || disk[510] != 0x55 || disk[511] != 0xaa)
        throw Fault("Expected a CG USB disk with a primary FAT partition");
    fetch(boot, 1);
    for (int pass = 0; pass < 2; ++pass) {
        const auto wanted = fat_image_sectors(disk);
        for (u32 i = 0; i < host.blocks();) {
            if (!wanted[i] || loaded[i]) {
                ++i;
                continue;
            }
            const auto start = i;
            while (i < host.blocks() && wanted[i] && !loaded[i] && i - start < max_read_blocks)
                ++i;
            fetch(start, i - start);
        }
    }
    return disk;
}
void verify_guest(const Machine& guest, std::span<const u8> firmware) {
    if (guest.cpu.exceptions || guest.cpu.illegal || !guest.unknown_mmio().empty() ||
        guest.nor_status() ||
        !std::ranges::equal(guest.flash_image().first(firmware.size()), firmware))
        throw Fault("CG USB transaction changed firmware or encountered a guest fault");
}
} // namespace
std::vector<u8> Session::read_cg_filesystem(const std::function<bool()>& cancelled) const {
    check_source(machine());
    check_cancelled(cancelled);
    auto copy = fork();
    auto host = open_cg_disk(copy.machine());
    return read_allocated(host, cancelled);
}
StorageCatalog Session::edit_cg_filesystem(std::span<const SdEditRequest> requests,
                                           const std::function<bool()>& cancelled,
                                           const std::function<void(StorageEditStage)>& observe) {
    check_source(machine());
    if (requests.empty() || requests.size() > 64)
        throw Fault("CG USB requires 1..64 edits");
    for (const auto& request : requests)
        if (request.path.empty() || mainmem_name(request.path.front()) ||
            (request.path.size() == 1 && mainmem_name(request.new_name)))
            throw Fault("Main Memory USB projection is reserved for the native OS");
    check_cancelled(cancelled);
    auto copy = fork();
    auto& guest = copy.machine();
    const auto firmware = machine().flash_image().first(CgStorage::storage_begin);
    auto host = open_cg_disk(guest);
    const auto before = read_allocated(host, cancelled);
    if (observe)
        observe(StorageEditStage::editing);
    const auto expected = edit_fat_image(before, requests, cancelled);
    const auto files = storage_contents(expected);
    const auto old_map = fat_image_sectors(before);
    const auto new_map = fat_image_sectors(expected);
    for (u32 lba = 0; lba < host.blocks(); ++lba) {
        check_cancelled(cancelled);
        const auto offset = std::size_t(lba) * block_bytes;
        const auto wanted = std::span(expected).subspan(offset, block_bytes);
        // Skipped free sectors contain unknown bytes on the device. Write
        // every newly allocated sector, even an all-zero final partial block.
        if (!new_map[lba] || (old_map[lba] && std::ranges::equal(wanted, std::span(before).subspan(
                                                                             offset, block_bytes))))
            continue;
        host.write_block(lba, wanted);
        if (!std::ranges::equal(host.read_blocks(lba, 1), wanted))
            throw Fault("CG USB sector write readback mismatch");
    }
    if (observe)
        observe(StorageEditStage::verifying);
    if (storage_contents(read_allocated(host, cancelled)) != files)
        throw Fault("CG USB live file readback mismatch");
    // Exercise cable removal only on the fork. A post-write START STOP
    // failure must never be interpreted as a successful SCSI eject.
    guest.run(60'000'000);
    guest.usb_connect(false);
    const auto settle = [&](Session& session) {
        for (unsigned i = 0; i < 40; ++i) {
            check_cancelled(cancelled);
            session.run(50'000'000);
        }
        for (unsigned i = 0; i < 50 && !session.machine().cpu.sleeping; ++i)
            session.run(1'000'000);
    };
    settle(copy);
    if (!guest.cpu.sleeping || guest.usb()->attached())
        throw Fault("CG USB disconnect did not settle");
    guest.key(is_cg100_family(guest.profile.id) ? "BACK" : "EXIT");
    guest.run(500'000'000);
    verify_guest(guest, firmware);
    auto cold = copy.fork();
    cold.restart();
    settle(cold);
    // Erased updater images can cold-start in the initial setup wizard.
    // Retry only an unavailable device, on a fresh verification fork. Never
    // retry a transport failure or change the user's language or settings.
    for (bool setup : {false, true}) {
        auto verification = cold.fork();
        if (setup) {
            const auto tap = [&](std::string_view key) {
                check_cancelled(cancelled);
                verification.machine().key(key);
                verification.run(50'000'000);
            };
            // International 02.20 has an extra Country tab. Older cg100
            // sessions may still contain the shared French updater image.
            if (cg_product_hint(verification.machine().flash_image()) == cg100.id)
                tap("NEXTTAB");
            for (const auto key : {"NEXTTAB", "NEXTTAB", "NEXTTAB", "OK", "OK", "NEXTTAB", "OK"})
                tap(key);
        }
        auto verifier = try_open_cg_disk(verification.machine());
        if (!verifier)
            continue;
        const auto persisted = read_allocated(*verifier, cancelled);
        // The OS creates a new @MainMem view from volatile variables and
        // settings at each mount. It was checked in full on the live disk.
        const auto ordinary = [](Files contents) {
            std::erase_if(contents,
                          [](const auto& entry) { return mainmem_name(entry.first.front()); });
            return contents;
        };
        if (ordinary(storage_contents(persisted)) != ordinary(files))
            throw Fault("CG USB files failed independent cold readback");
        verify_guest(verification.machine(), firmware);
        auto catalog = detail::msc_storage_catalog(expected);
        check_cancelled(cancelled);
        adopt_machine(std::move(copy.machine_));
        return catalog;
    }
    throw Fault("CG cold boot could not enter native USB storage");
}
StorageCatalog detail::msc_storage_catalog(std::span<const u8> disk) {
    const auto volume = inspect_fat_image(disk);
    StorageCatalog catalog;
    catalog.capacity_bytes = u32(volume.usage.capacity_bytes);
    catalog.free_bytes = u32(volume.usage.free_bytes);
    catalog.obsolete_bytes = 0;
    const auto flatten = [&](auto&& self, const std::vector<SdDirectoryEntry>& entries,
                             const std::string& directory) -> void {
        for (const auto& entry : entries) {
            const auto name = fat_storage_name(entry.name);
            auto path = directory;
            if (!path.empty())
                path += '/';
            path += name;
            if (!fat_storage_path(path))
                throw Fault("Invalid FAT catalog path");
            if (entry.directory) {
                catalog.entries.push_back({path, {}, 0});
                self(self, entry.children, path);
            } else
                catalog.entries.push_back({directory, name, entry.size});
        }
    };
    flatten(flatten, volume.entries, {});
    return catalog;
}
std::vector<u8>
Session::read_cg_usb_volume(const std::function<void(std::size_t, std::size_t)>& progress) const {
    check_source(machine());
    auto copy = fork();
    auto host = open_cg_disk(copy.machine());
    auto disk = host.read_volume(progress);
    host.eject();
    return disk;
}
} // namespace emu98
