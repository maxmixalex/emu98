#include "usb_msc.hpp"
#include "cg_storage.hpp"
#include "emu98/session.hpp"
#include "emu98/program_archive.hpp"
#include "emu98/storage_path.hpp"
#include "emu98/msc_mount.hpp"
#include <algorithm>
#include <map>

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
    if ((!uses_usb_mass_storage() && !profile.color_lcd) || !usb_ || has_debug_stops())
        throw Fault("Mass-storage host requires an enabled USB controller and debugger off");
    return UsbMassStorageHost(*this, *usb_);
}
void UsbMassStorageHost::run(u64 cycles) {
    m_.run(cycles);
    if (m_.at_breakpoint() || m_.cpu.illegal || m_.cpu.exceptions != exception_baseline_)
        throw Fault("Guest stopped or faulted during USB mass-storage transfer");
}
std::vector<u8> UsbMassStorageHost::packet(unsigned pipe) {
    const unsigned retries = m_.profile.color_lcd ? 5000 : 50000;
    for (unsigned i = 0; i < retries; ++i) {
        try {
            return u_.take_in(pipe);
        } catch (const UsbNak&) {
            run(m_.profile.color_lcd ? 20'000 : 2'000);
        }
    }
    throw Fault("USB mass-storage IN timeout");
}
std::vector<u8> UsbMassStorageHost::control_read(u8 bm, u8 request, u16 value, u16 index,
                                                 u16 length) {
    u_.setup(bm, request, value, index, length);
    run(m_.profile.color_lcd ? 2'000'000 : 100'000);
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
    run(m_.profile.color_lcd ? 500'000 : 100'000);
    u_.control_read_status();
    run(m_.profile.color_lcd ? 500'000 : 100'000);
    u_.finish_read_status();
    return data;
}
void UsbMassStorageHost::control_write(u8 request, u16 value) {
    u_.setup(0, request, value, 0, 0);
    run(m_.profile.color_lcd ? 1'000'000 : 100'000);
    if (request != 5) {
        u_.control_write_status();
        run(m_.profile.color_lcd ? 1'000'000 : 100'000);
    }
}
void UsbMassStorageHost::enumerate() {
    if (blocks_ || !u_.ready() || u_.byte_controller() || u_.active())
        throw Fault("USB mass-storage controller not ready for enumeration");
    u_.reset_bus();
    run(m_.profile.color_lcd ? 2'000'000 : 100'000);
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
            run(m_.profile.color_lcd ? 20'000 : 5'000);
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
    // FD10 1.00 rejects START STOP UNIT. With the volume read back
    // and the bulk endpoints idle, cable removal triggers its native
    // Update Main Memory / Complete sequence.
    const bool fd = m_.board == BoardVariant::fd10_pro;
    if (!fd) {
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
        // the committed files from the underlying storage.
        if (!acknowledged && u_.ready())
            throw Fault("USB mass-storage eject timeout");
    }
    run(100'000'000);
    m_.usb_connect(false);
    run(fd ? 120'000'000 : 60'000'000);
    for (unsigned i = 0; i < 40 && !m_.profile.color_lcd && !m_.storage_transfer_idle(); ++i)
        run(5'000'000);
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
void check_msc_source(const Machine& original) {
    if (original.examination_mode())
        throw Fault("Storage is unavailable during examination mode.");
    if (!original.uses_usb_mass_storage() || !original.usb() || original.usb()->attached() ||
        original.serial_attached() ||
        // A completed demand-TLB refill in an Add-in is not an active fault.
        // Require a privileged idle context and a recoverable last MMU event.
        // The transport itself permits no new exception.
        (original.cpu.exceptions &&
         (!(original.cpu.sr & MD) ||
          (original.cpu.last_exception != 0x40u && original.cpu.last_exception != 0x60u &&
           original.cpu.last_exception != 0x80u))) ||
        original.cpu.illegal || original.has_debug_stops() || original.deep_standby() ||
        (original.sd() && original.sd()->busy()) ||
        (!original.storage_transfer_idle() && !original.can_settle_usb_capture()) ||
        (original.nor_status() && original.nor_status()->busy))
        throw UsbStorageNotReady("USB capture requires a booted, detached, fault-free calculator");
}
std::optional<UsbMassStorageHost> try_open_msc(Machine& guest) {
    // Only advance the isolated copy. A paused interpreter can still be
    // returning to its shell, or EXIT can be returning from diagnostics.
    // Neither a timeout nor any new exception may bypass the real idle gate.
    const auto exceptions = guest.cpu.exceptions;
    const auto idle = [&] { return guest.storage_transfer_idle() && guest.lcd_display_enabled(); };
    for (unsigned i = 0; i < 120 && !idle(); ++i) {
        if (!guest.can_settle_usb_capture())
            break;
        guest.run(1'000'000);
        if (guest.cpu.exceptions != exceptions || guest.cpu.illegal)
            throw Fault("Guest fault while opening native USB storage");
    }
    check_msc_source(guest);
    if (!idle())
        throw UsbStorageNotReady("Return to the main menu and try again.");
    auto host = guest.usb_mass_storage_host();
    const auto previous_frame = guest.visible_lcd();
    guest.usb_connect(true);
    // Allow the guest to service VBUS before reacting to a pull-up left
    // over from an earlier connection. A reconnect can otherwise start
    // enumeration during the controller's detach/re-initialization window.
    constexpr u64 settle_cycles = 6'000'000;
    guest.run(settle_cycles);
    // The original OS presents a connection-mode prompt asynchronously.
    // After an Add-in returns, the prompt can appear substantially later
    // than the ordinary cold-boot case. Do not send F1 into the main menu.
    bool prompt = false;
    for (unsigned i = 0; i < 30 && !guest.usb()->ready(); ++i) {
        guest.run(10'000'000);
        if (guest.cpu.exceptions != exceptions || guest.cpu.illegal)
            throw Fault("Guest fault while opening native USB storage");
        if (guest.cpu.sleeping && guest.visible_lcd() != previous_frame) {
            prompt = true;
            break;
        }
    }
    if (!guest.usb()->ready() && prompt)
        guest.key("F1");
    for (unsigned i = 0; i < 60 && !guest.usb()->ready() && prompt; ++i)
        guest.run(5'000'000);
    // Debounce the pull-up before issuing the bus reset. In particular,
    // a transient ready bit does not mean endpoint zero can take a SETUP.
    if (guest.usb()->ready())
        guest.run(settle_cycles);
    if (guest.cpu.exceptions != exceptions || guest.cpu.illegal)
        throw Fault("Guest fault while opening native USB storage");
    if (!guest.usb()->ready())
        return std::nullopt;
    host.enumerate();
    return host;
}
UsbMassStorageHost open_msc(Machine& guest) {
    auto host = try_open_msc(guest);
    if (!host)
        throw UsbStorageNotReady(
            "Native USB storage is unavailable; acknowledge calculator prompts and retry");
    return *host;
}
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
void check_cg_source(const Machine& m) {
    if (!m.profile.color_lcd || !m.usb() || m.usb()->attached() || m.serial_attached() ||
        m.cpu.exceptions || m.cpu.illegal || m.has_debug_stops() || !m.storage_transfer_idle() ||
        !m.lcd_display_enabled())
        throw Fault("CG USB capture requires an idle, detached calculator with debugger off");
}
// Resolve copy sources against the same unmodified volume that will be edited.
template <class Sources, class Read>
std::vector<SdEditRequest> stage_usb_copies(std::span<const SdEditRequest> requests,
                                            const Sources& sources, const Read& read,
                                            const std::function<bool()>& cancelled) {
    if (sources.empty())
        return {};
    if (sources.size() != requests.size())
        throw Fault("Invalid USB copy request count");
    std::vector<SdEditRequest> staged(requests.begin(), requests.end());
    std::size_t total = 0;
    for (std::size_t i = 0; i < sources.size(); ++i) {
        if (cancelled && cancelled())
            throw Fault("Storage operation cancelled");
        if (staged[i].edit == SdEdit::create_directory)
            continue;
        auto data = read(sources[i].path);
        if (data.size() != sources[i].size)
            throw Fault("Storage copy source changed; refresh storage");
        if (data.size() > Session::export_byte_limit - total)
            throw Fault("Storage copy exceeds the transaction size limit");
        total += data.size();
        staged[i].bytes = std::move(data);
    }
    return staged;
}
// Compare file identities and bytes, not FAT allocation positions or timestamps.
// The native @MainMem projection is generated on each USB connection. It is
// reserved for the guest and never a target of this ordinary storage editor.
using Files = std::map<std::vector<std::u16string>, std::vector<u8>>;
// One cache per isolated USB connection. No sectors survive a reconnect.
// Fetch a bounded run on a miss so FAT12 two-byte reads share a transfer.
FatReader msc_reader(UsbMassStorageHost& host, const std::function<bool()>& cancelled = {}) {
    const auto size = std::size_t(host.blocks()) * block_bytes;
    return {size, [&host, cancelled, data = std::vector<u8>(size),
                   ready = std::vector<bool>(host.blocks())](std::size_t offset,
                                                             std::span<u8> bytes) mutable {
                if (offset > data.size() || bytes.size() > data.size() - offset)
                    throw Fault("USB mass-storage read outside logical disk");
                for (auto i = offset / block_bytes; i * block_bytes < offset + bytes.size(); ++i) {
                    if (ready[i])
                        continue;
                    if (cancelled && cancelled())
                        throw Fault("Storage operation cancelled");
                    const auto count = std::min<u32>(max_read_blocks, host.blocks() - u32(i));
                    const auto packet = host.read_blocks(u32(i), count);
                    std::ranges::copy(packet, data.data() + i * block_bytes);
                    std::fill_n(ready.begin() + std::ptrdiff_t(i), count, true);
                }
                std::copy_n(data.data() + offset, bytes.size(), bytes.begin());
            }};
}
void write_sector(UsbMassStorageHost& host, u32 lba, std::span<const u8> wanted) {
    host.write_block(lba, wanted);
    if (!std::ranges::equal(host.read_blocks(lba, 1), wanted))
        throw Fault("USB mass-storage sector write readback mismatch");
}
void commit_changes(UsbMassStorageHost& host, const FatReader& source,
                    const SdSectorChanges& changes, const std::function<bool()>& cancelled,
                    const std::function<void(StorageEditStage)>& observe = {}) {
    for (const auto& [lba, bytes] : changes) {
        if (cancelled && cancelled())
            throw Fault("Storage operation cancelled");
        if (lba >= host.blocks())
            throw Fault("FAT edit outside captured volume");
        SdSector old{};
        source.read(std::size_t(lba) * block_bytes, old);
        if (old != bytes)
            write_sector(host, u32(lba), bytes);
    }
    if (observe)
        observe(StorageEditStage::verifying);
    // Verify every changed sector after the last write with an empty cache.
    const auto after = msc_reader(host, cancelled);
    for (const auto& [lba, bytes] : changes) {
        SdSector actual{};
        after.read(std::size_t(lba) * block_bytes, actual);
        if (actual != bytes)
            throw Fault("USB mass-storage volume write readback mismatch");
    }
}
StorageCatalog catalog_from_volume(const FatImageCatalog& volume);
template <class Read>
void collect_files(Files& files, const Read& read, const std::vector<SdDirectoryEntry>& entries,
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
            collect_files(files, read, entry.children, next);
        } else if (!files.emplace(next, read(next)).second)
            throw Fault("Duplicate native FAT file");
    }
}
Files storage_contents(std::span<const u8> disk) {
    Files result;
    collect_files(
        result, [disk](const auto& path) { return read_fat_image_file(disk, path); },
        inspect_fat_image(disk).entries);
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
bool host_metadata_name(const std::u16string& name) {
    const auto lower = ascii_lower(name);
    return lower == u"system volume information" || lower == u"$recycle.bin";
}
// The host may write an MBR disk signature, timestamps and FAT bookkeeping.
// Do not permit repartitioning or a changed BPB geometry, even if the new
// disk happens to have readable files and an equal total capacity.
void check_mount_geometry(std::span<const u8> before, std::span<const u8> after) {
    if (before.size() < 512 || before.size() != after.size() || before.size() % 512)
        throw Fault("MSC staging disk geometry changed");
    const auto le16 = [](std::span<const u8> b, std::size_t pos) {
        return u32(b[pos]) | u32(b[pos + 1]) << 8;
    };
    const auto bpb = [&](std::span<const u8> b) {
        return (b[0] == 0xeb || b[0] == 0xe9) && le16(b, 11) == 512;
    };
    const auto first = before.first(512);
    std::size_t boot = 0;
    if (!bpb(first)) {
        if (!std::ranges::equal(first.subspan(446, 64), after.subspan(446, 64)))
            throw Fault("MSC staging partition table changed");
        bool found = false;
        for (std::size_t pos = 446; pos < 510; pos += 16) {
            const auto type = first[pos + 4];
            if (type != 1 && type != 4 && type != 6 && type != 0x0b && type != 0x0c && type != 0x0e)
                continue;
            const auto lba = little32(first.subspan(pos + 8, 4));
            if (!lba || lba >= before.size() / 512)
                throw Fault("Invalid MSC staging partition");
            boot = std::size_t(lba) * 512;
            found = true;
            break;
        }
        if (!found)
            throw Fault("No FAT partition in MSC staging disk");
    }
    const auto a = before.subspan(boot, 512);
    const auto b = after.subspan(boot, 512);
    const auto bytes = le16(a, 22) ? 25u : 41u;
    if (!bpb(a) || !bpb(b) || !std::ranges::equal(a.subspan(11, bytes), b.subspan(11, bytes)))
        throw Fault("MSC staging FAT geometry changed");
}
void verify_guest(const Machine& guest, std::span<const u8> firmware, u64 exception_baseline) {
    const auto nor = guest.nor_status();
    if (guest.cpu.exceptions != exception_baseline || guest.cpu.illegal || !nor || nor->busy ||
        nor->rejected || !std::ranges::equal(guest.flash_image().first(firmware.size()), firmware))
        throw Fault("native USB transaction changed firmware or encountered a guest fault");
}
} // namespace
// The OS log writes 15 data pages per erase block, followed by one page
// of 64-byte descriptors. Superseded pages can survive garbage collection.
// Rebuild the disk in logical order without ever writing the guest flash.
// Unknown layouts and ambiguous generations need independent native readback.
std::vector<u8> detail::msc_flash_volume(std::span<const u8> flash, std::size_t bytes) {
    constexpr std::size_t erase = 65536, page = 4096, slots = 15;
    if (!bytes || bytes > flash.size() || flash.size() % erase || bytes % block_bytes)
        return {};
    std::vector<u8> disk(bytes, 0xff);
    std::vector<std::optional<u32>> generations((bytes + page - 1) / page);
    for (std::size_t pos = 0; pos < flash.size(); pos += erase) {
        const auto block = flash.subspan(pos, erase);
        const auto meta = block.last(page);
        if (meta[0x5c0] != 0x22 || meta[0x5c1] != 0x0f)
            continue;
        const auto header = meta.subspan(slots * 64, 24);
        if (big32(header) != ~big32(header.subspan(4)) ||
            !std::ranges::equal(header.first(16), header.last(16)))
            return {};
        for (std::size_t i = 0; i < slots; ++i) {
            const auto tag = meta.subspan(i * 64, 8);
            if (tag[0] != 0x11 || tag[1] != 0x0f)
                continue;
            const auto number = std::size_t(tag[6]) * 256 + tag[7];
            if (number >= generations.size())
                continue; // The OS also maps private pages beyond the disk.
            const u32 generation = ~big32(tag.subspan(2));
            auto& current = generations[number];
            if (current && generation < *current)
                continue;
            const auto offset = number * page;
            const auto source = block.subspan(i * page, std::min(page, bytes - offset));
            auto target = std::span(disk).subspan(offset, source.size());
            if (current == generation && !std::ranges::equal(source, target))
                return {};
            current = generation;
            std::ranges::copy(source, target.begin());
        }
    }
    if (!generations.front() || disk[510] != 0x55 || disk[511] != 0xaa)
        return {};
    return disk;
}

// This is a narrow, program-only transaction. Raw mounts and ordinary file
// edits must still reject changes to @MainMem. Writing to its root would also
// make the OS create SAVE-F copies. Use the native PROGRAM directory.
void detail::write_msc_programs(const Machine& source, Machine& guest,
                                std::span<const StorageFile> removals,
                                std::span<const StorageFile> writes,
                                const std::function<bool()>& cancelled) {
    check_msc_source(source);
    auto host = open_msc(guest);
    const auto media = msc_reader(host, cancelled);
    const auto catalog = inspect_fat_media(media);
    const auto root = std::ranges::find(catalog.entries, u"@MainMem", &SdDirectoryEntry::name);
    if (root == catalog.entries.end() || !root->directory)
        throw Fault("Main memory program readback mismatch");
    const auto group = std::ranges::find(root->children, u"PROGRAM", &SdDirectoryEntry::name);
    std::vector<SdEditRequest> edits;
    const std::vector<std::u16string> folder{u"@MainMem", u"PROGRAM"};
    if (group == root->children.end()) {
        if (!removals.empty())
            throw Fault("Storage copy source changed; refresh storage");
        edits.push_back({SdEdit::create_directory, folder, {}, {}, {}});
    } else if (!group->directory)
        throw Fault("Main memory program readback mismatch");
    std::map<std::string, std::u16string> prior;
    for (const auto& old : removals) {
        // The OS may choose a different FAT spelling for native symbols.
        // Only delete an exact single-program archive including its payload.
        bool matched = false;
        for (const auto& entry : group->children) {
            if (entry.directory || old.data.size() != entry.size)
                continue;
            auto path = folder;
            path.push_back(entry.name);
            const auto data = read_fat_media_file(media, path);
            if (data.size() < 76 ||
                !std::ranges::equal(std::span(data).subspan(32), std::span(old.data).subspan(32)))
                continue;
            if (matched)
                throw Fault("Duplicate main memory program");
            matched = true;
            prior.emplace(old.name, entry.name);
            edits.push_back({SdEdit::remove, std::move(path), {}, {}, entry.size, false});
        }
        if (!matched)
            throw Fault("Storage copy source changed; refresh storage");
    }
    for (const auto& file : writes) {
        auto path = folder;
        const auto existing = prior.find(file.name);
        if (existing != prior.end())
            path.push_back(existing->second);
        else {
            // Keep the original eight-byte token field inside the G1M.
            // Only the external USB filename uses the OS's ASCII spelling.
            const auto programs = inspect_g1m_programs(file.data);
            if (programs.size() != 1)
                throw Fault("Invalid G1M program count");
            const auto alias = projected_program_filename(programs.front().name);
            path.emplace_back(alias.begin(), alias.end());
        }
        edits.push_back({SdEdit::import_file, std::move(path), {}, file.data, {}});
    }
    const auto changes = stage_fat_media(media, edits, cancelled);
    commit_changes(host, media, changes, cancelled);
    host.eject();
    verify_guest(guest, source.flash_image().first(giii_firmware_bytes), source.cpu.exceptions);
}
// The two fixed objects live at the root of the OS projection. Removing
// their FAT entries alone never deletes them. Restore only matching native
// records and verify a fresh projection from the guest after ejection.
void Session::restore_msc_records(std::span<const StorageFile> files,
                                  const std::function<bool()>& cancelled) {
    check_msc_source(machine());
    if (files.empty() || files.size() > 2 || machine().board == BoardVariant::fd10_pro)
        throw Fault("Invalid main memory program");
    auto staged = storage_fork();
    auto& guest = staged.machine();
    auto host = open_msc(guest);
    const auto media = msc_reader(host, cancelled);
    std::vector<SdEditRequest> edits;
    std::vector<std::string> paths;
    for (const auto& file : files) {
        if (!fixed_msc_record(file.name, file.data.size()) ||
            std::ranges::find(paths, file.name) != paths.end())
            throw Fault("Invalid or duplicate storage copy path");
        const auto path = fat_storage_path(file.name);
        if (!path)
            throw Fault("Invalid FAT storage path");
        const auto current = read_fat_media_file(media, *path);
        if (current.size() != file.data.size() ||
            !std::equal(current.begin(), current.begin() + 76, file.data.begin()))
            throw Fault("Storage copy source changed; refresh storage");
        paths.push_back(file.name);
        if (current == file.data)
            continue;
        edits.push_back({SdEdit::remove, *path, {}, {}, u32(current.size()), false});
        edits.push_back({SdEdit::import_file, *path, {}, file.data, {}});
    }
    if (edits.empty())
        return;
    const auto changes = stage_fat_media(media, edits, cancelled);
    commit_changes(host, media, changes, cancelled);
    host.eject();
    verify_guest(guest, machine().flash_image().first(giii_firmware_bytes),
                 machine().cpu.exceptions);
    if (cancelled && cancelled())
        throw Fault("Storage operation cancelled");
    // Dismiss the native disconnect notice on a verifier only. Do not press
    // keys in the session which the user resumes, or reuse the edited disk.
    auto verifier = staged.storage_fork();
    verifier.machine().key("EXIT");
    verifier.run(120'000'000);
    const auto readback = verifier.export_msc_files(paths, cancelled);
    for (std::size_t i = 0; i < files.size(); ++i)
        if (readback.at(i).name != files[i].name || readback[i].data != files[i].data)
            throw Fault("Main memory program readback mismatch");
    if (cancelled && cancelled())
        throw Fault("Storage operation cancelled");
    adopt_machine(std::move(staged.machine_));
}

std::vector<u8> merge_msc_mount_image(std::span<const u8> original, std::span<const u8> edited,
                                      const std::function<bool()>& cancelled) {
    check_mount_geometry(original, edited);
    // Validate allocation ownership (including file-chain overlaps) before
    // trusting a host-produced directory catalog.
    (void)edit_fat_image(edited, {}, cancelled);
    const auto before = storage_contents(original);
    auto after = storage_contents(edited);
    const auto check_cancelled = [&] {
        if (cancelled && cancelled())
            throw Fault("MSC mount cancelled");
    };
    // Windows creates these root directories on some attached volumes.
    // Ignore only newly generated directories, not pre-existing guest data
    // or an ordinary file bearing the same name.
    std::vector<std::u16string> ignored;
    for (const auto& [path, data] : after) {
        (void)data;
        if (path.size() == 2 && path.back().empty() && host_metadata_name(path.front()) &&
            std::ranges::none_of(before, [&](const auto& entry) {
                return ascii_lower(entry.first.front()) == ascii_lower(path.front());
            }))
            ignored.push_back(path.front());
    }
    std::erase_if(after, [&](const auto& entry) {
        return std::ranges::find(ignored, entry.first.front()) != ignored.end();
    });
    std::vector<SdEditRequest> requests;
    const auto add = [&](SdEditRequest request) {
        check_cancelled();
        if (requests.size() >= 64)
            throw Fault("MSC mount exceeds 64 file edits; split the changes");
        requests.push_back(std::move(request));
    };
    // Reverse path order removes children before their directory. A changed
    // file is replaced only because the user explicitly committed the mount.
    for (auto it = before.rbegin(); it != before.rend(); ++it) {
        check_cancelled();
        const auto& [path, data] = *it;
        const auto target = after.find(path);
        if (target != after.end() && target->second == data)
            continue;
        if (mainmem_name(path.front()))
            throw Fault("The native @MainMem projection is read-only");
        const bool directory = path.back().empty();
        auto target_path = path;
        if (directory)
            target_path.pop_back();
        add({SdEdit::remove,
             std::move(target_path),
             {},
             {},
             directory ? std::nullopt : std::optional<u32>(u32(data.size())),
             directory});
    }
    // Parent directory markers sort before their children.
    for (const auto& [path, data] : after) {
        check_cancelled();
        const auto source = before.find(path);
        if (source != before.end() && source->second == data)
            continue;
        if (mainmem_name(path.front()))
            throw Fault("The native @MainMem projection is read-only");
        const bool directory = path.back().empty();
        auto target_path = path;
        if (directory)
            target_path.pop_back();
        add({directory ? SdEdit::create_directory : SdEdit::import_file,
             std::move(target_path),
             {},
             data,
             {},
             {}});
    }
    if (requests.empty())
        return {original.begin(), original.end()};
    auto result = edit_fat_image(original, requests, cancelled);
    if (storage_contents(result) != after)
        throw Fault("MSC mount file reconciliation mismatch");
    return result;
}

// The OS builds @MainMem from live RAM. Reuse this private USB connection
// only when the source snapshot, including RAM and time, is byte-identical.
// A normal write can take ownership of the connection, but never shares
// its read cache. The private guest must be discarded on failure.
struct Session::MscProjection {
    std::vector<u8> state;
    // The host edits a copy. Keep the pristine disk and the paused native
    // connection together until commit, discard or a guest state change.
    std::vector<u8> mounted;
    std::unique_ptr<Machine> guest;
    UsbMassStorageHost host;
    FatReader reader;
    MscProjection(std::vector<u8> bytes, std::unique_ptr<Machine> copy)
        : state(std::move(bytes)), guest(std::move(copy)),
          host(is_cg100_family(guest->profile.id) ? open_cg_disk(*guest) : open_msc(*guest)),
          reader(msc_reader(host)) {}
};
const FatReader& Session::projected_storage() const {
    if (is_cg100_family(machine().profile.id))
        check_cg_source(machine());
    else
        check_msc_source(machine());
    auto state = save_snapshot();
    if (!projection_ || projection_->state != state) {
        projection_.reset();
        auto copy = SnapshotCodec::load_with_card(state, baseline_, machine().sd());
        if (copy->sd_ && copy->sd_->file_backed())
            copy->sd_->file_write_blocked_ = true;
        projection_ = std::make_shared<MscProjection>(std::move(state), std::move(copy));
    }
    return projection_->reader;
}
std::vector<u8>
Session::read_giii_usb_volume(const std::function<void(std::size_t, std::size_t)>& progress) const {
    if (!machine().uses_usb_mass_storage())
        throw Fault("Expected a GIII or FD10 USB volume");
    return read_usb_volume(progress);
}
std::vector<u8>
Session::read_usb_volume(const std::function<void(std::size_t, std::size_t)>& progress) const try {
    (void)projected_storage();
    const auto projection = projection_;
    const auto& source = projection->reader;
    const auto blocks = source.size / block_bytes;
    std::vector<u8> disk(source.size);
    if (progress)
        progress(0, blocks);
    for (std::size_t lba = 0; lba < blocks;) {
        const auto count = std::min<std::size_t>(max_read_blocks, blocks - lba);
        source.read(lba * block_bytes,
                    std::span(disk).subspan(lba * block_bytes, count * block_bytes));
        lba += count;
        if (progress)
            progress(lba, blocks);
    }
    projection->mounted = disk;
    return disk;
} catch (...) {
    projection_.reset();
    throw;
}
StorageCatalog Session::read_msc_catalog() const try {
    return catalog_from_volume(inspect_fat_media(projected_storage()));
} catch (...) {
    projection_.reset();
    throw;
}
std::vector<StorageFile> Session::export_msc_files(std::span<const std::string> paths,
                                                   const std::function<bool()>& cancelled) const
    try {
    const auto& projected = projected_storage();
    const FatReader reader{projected.size, [&](std::size_t offset, std::span<u8> bytes) {
                               if (cancelled && cancelled())
                                   throw Fault("Storage operation cancelled");
                               projected.read(offset, bytes);
                           }};
    std::vector<StorageFile> files;
    std::size_t total = 0;
    for (const auto& path : paths) {
        if (cancelled && cancelled())
            throw Fault("Storage operation cancelled");
        const auto parts = fat_storage_path(path);
        if (!parts)
            throw Fault("Invalid FAT storage path");
        auto data = read_fat_media_file(reader, *parts);
        if (data.size() > export_byte_limit - total)
            throw Fault("Storage export exceeds transaction size limit");
        total += data.size();
        files.push_back({path, std::move(data)});
    }
    return files;
} catch (...) {
    projection_.reset();
    throw;
}
StorageCatalog Session::edit_usb_storage(std::span<const SdEditRequest> requests,
                                         const std::function<bool()>& cancelled) {
    if (is_cg100_family(machine().profile.id)) {
        std::size_t total = 0;
        for (const auto& request : requests) {
            if (request.bytes.size() > export_byte_limit - total)
                throw Fault("Storage import exceeds the transaction size limit");
            total += request.bytes.size();
        }
        return edit_cg_filesystem(requests, cancelled);
    }
    return edit_giii_usb_storage(requests, cancelled);
}

StorageCatalog
Session::edit_usb_volume(const std::function<std::vector<u8>(std::span<const u8>)>& editor,
                         const std::function<bool()>& cancelled) {
    if (!is_cg100_family(machine().profile.id))
        return edit_giii_usb_volume(editor, cancelled);
    if (!editor)
        throw Fault("MSC mount editor missing");
    return edit_cg_filesystem({}, cancelled, {}, {}, editor);
}

StorageCatalog Session::edit_giii_usb_storage(std::span<const SdEditRequest> requests,
                                              const std::function<bool()>& cancelled) {
    return transact_giii_usb_storage(requests, {}, cancelled);
}

StorageCatalog
Session::edit_giii_usb_volume(const std::function<std::vector<u8>(std::span<const u8>)>& editor,
                              const std::function<bool()>& cancelled) {
    if (!editor)
        throw Fault("MSC mount editor missing");
    return transact_giii_usb_storage({}, {}, cancelled, {}, editor);
}

StorageCatalog Session::transact_giii_usb_storage(
    std::span<const SdEditRequest> requests, std::span<const MscCopySource> sources,
    const std::function<bool()>& cancelled, const std::function<void(StorageEditStage)>& observe,
    const std::function<std::vector<u8>(std::span<const u8>)>& editor) {
    if ((requests.empty() && !editor) || requests.size() > 64 || (editor && !requests.empty()) ||
        (!sources.empty() && sources.size() != requests.size()))
        throw Fault("Storage transaction requires 1..64 edits");
    check_msc_source(machine());
    for (const auto& request : requests)
        if (request.path.empty() || mainmem_name(request.path.front()) ||
            (request.path.size() == 1 && mainmem_name(request.new_name)))
            throw Fault("Main Memory USB projection is reserved for the native OS");
    const auto check_cancelled = [&] {
        if (cancelled && cancelled())
            throw Fault("Storage operation cancelled");
    };
    const auto progress = [&](std::size_t, std::size_t) { check_cancelled(); };
    check_cancelled();
    auto projection = std::move(projection_);
    if (projection && (projection.use_count() != 1 || projection->state != save_snapshot()))
        projection.reset();
    auto transaction = storage_fork();
    if (projection)
        transaction.machine_ = std::move(projection->guest);
    auto& guest = transaction.machine();
    const auto firmware = machine().flash_image().first(
        machine().board == BoardVariant::fd10_pro ? fd10_firmware_bytes : giii_firmware_bytes);
    auto host = projection ? projection->host : open_msc(guest);
    // Only a raw disk editor needs unallocated sectors.
    std::vector<u8> before;
    if (editor)
        before = projection && !projection->mounted.empty() ? std::move(projection->mounted)
                                                            : host.read_volume(progress);
    const auto source = msc_reader(host, cancelled);
    if (observe)
        observe(StorageEditStage::editing);
    check_cancelled();
    const auto staged = stage_usb_copies(
        requests, sources, [&](const auto& path) { return read_fat_media_file(source, path); },
        cancelled);
    if (!staged.empty())
        requests = staged;
    const auto flash_disk = [&] {
        return detail::msc_flash_volume(guest.flash_image().subspan(firmware.size()), source.size);
    };
    Files expected_files;
    StorageCatalog catalog;
    if (editor) {
        const auto expected = merge_msc_mount_image(before, editor(before), cancelled);
        check_cancelled();
        if (expected == before)
            return detail::msc_storage_catalog(before);
        catalog = detail::msc_storage_catalog(expected);
        expected_files = storage_contents(expected);
        // Reconciliation rebuilt every intended file on the original
        // capture. Verify the changed sectors with a fresh USB cache and
        // the complete persisted tree from independent NOR pages below.
        SdSectorChanges changes;
        for (u32 lba = 0; lba < host.blocks(); ++lba) {
            check_cancelled();
            const auto offset = std::size_t(lba) * block_bytes;
            const auto wanted = std::span(expected).subspan(offset, block_bytes);
            if (!std::ranges::equal(wanted, std::span(before).subspan(offset, block_bytes)))
                std::ranges::copy(wanted, changes[lba].begin());
        }
        const FatReader original{
            before.size(), [&before](std::size_t offset, std::span<u8> bytes) {
                std::ranges::copy(std::span(before).subspan(offset, bytes.size()), bytes.begin());
            }};
        commit_changes(host, original, changes, cancelled, observe);
    } else {
        const auto changes = stage_fat_media(source, requests, cancelled);
        // Overlay the staged USB sectors on the original on-flash volume.
        // This preserves the expected bytes of unchanged files without
        // downloading every file in the user's library over simulated USB.
        auto intended = flash_disk();
        if (intended.empty())
            intended = host.read_volume(progress);
        for (const auto& [lba, sector] : changes) {
            if (lba >= host.blocks())
                throw Fault("FAT edit outside captured volume");
            std::ranges::copy(sector, intended.data() + std::size_t(lba) * block_bytes);
        }
        expected_files = storage_contents(intended);
        commit_changes(host, source, changes, cancelled, observe);
        // Do not reuse the pre-write FAT cache. Enumerate the calculator's
        // final, verified volume before ejecting the device.
        catalog = catalog_from_volume(inspect_fat_media(msc_reader(host, cancelled)));
    }
    check_cancelled();
    host.eject();
    verify_guest(guest, firmware, machine().cpu.exceptions);
    check_cancelled();
    // The OS may detach without sending its final CSW. Check the actual
    // persistent file tree after detach, independently of the USB cache.
    // @MainMem is rebuilt from RAM on connection and is not a disk file.
    auto disk = flash_disk();
    if (disk.empty()) {
        auto reader = transaction.storage_fork();
        reader.machine().key("EXIT");
        reader.run(120'000'000);
        check_cancelled();
        disk = open_msc(reader.machine()).read_volume(progress);
        verify_guest(reader.machine(), firmware, machine().cpu.exceptions);
    }
    auto persisted = storage_contents(disk);
    const auto projected = [](const auto& entry) { return mainmem_name(entry.first.front()); };
    std::erase_if(expected_files, projected);
    std::erase_if(persisted, projected);
    if (expected_files != persisted)
        throw Fault("USB mass-storage volume write readback mismatch");
    check_cancelled();
    if (guest.sd_ && guest.sd_->present()) {
        if (guest.sd_->busy() || !machine().sd() ||
            guest.sd_->media_digest() != machine().sd()->media_digest())
            throw Fault("SD card changed during USB storage transaction");
        guest.sd_->file_write_blocked_ = false;
    }
    adopt_machine(std::move(transaction.machine_));
    return catalog;
}
StorageCatalog detail::msc_storage_catalog(std::span<const u8> disk) {
    return catalog_from_volume(inspect_fat_image(disk));
}
namespace {
StorageCatalog catalog_from_volume(const FatImageCatalog& volume) {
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
} // namespace

namespace {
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
void verify_cg_guest(const Machine& guest, std::span<const u8> firmware) {
    if (guest.cpu.exceptions || guest.cpu.illegal || !guest.unknown_mmio().empty() ||
        guest.nor_status() ||
        !std::ranges::equal(guest.flash_image().first(firmware.size()), firmware))
        throw Fault("CG USB transaction changed firmware or encountered a guest fault");
}
} // namespace
StorageCatalog Session::edit_cg_filesystem(
    std::span<const SdEditRequest> requests, const std::function<bool()>& cancelled,
    const std::function<void(StorageEditStage)>& observe, std::span<const MscCopySource> sources,
    const std::function<std::vector<u8>(std::span<const u8>)>& editor) {
    check_cg_source(machine());
    if ((requests.empty() && !editor) || requests.size() > 64 || (editor && !requests.empty()) ||
        (!sources.empty() && sources.size() != requests.size()))
        throw Fault("CG USB requires 1..64 edits");
    for (const auto& request : requests)
        if (request.path.empty() || mainmem_name(request.path.front()) ||
            (request.path.size() == 1 && mainmem_name(request.new_name)))
            throw Fault("Main Memory USB projection is reserved for the native OS");
    check_cancelled(cancelled);
    auto projection = std::move(projection_);
    if (projection && (projection.use_count() != 1 || projection->state != save_snapshot()))
        projection.reset();
    auto copy = fork();
    if (projection)
        copy.machine_ = std::move(projection->guest);
    auto& guest = copy.machine();
    const auto firmware = machine().flash_image().first(CgStorage::storage_begin);
    auto host = projection ? projection->host : open_cg_disk(guest);
    // A VHD editor needs the complete device, including unallocated sectors.
    // Reuse the pristine capture only for a byte-identical calculator snapshot.
    std::vector<u8> before;
    if (editor)
        before =
            projection && !projection->mounted.empty()
                ? std::move(projection->mounted)
                : host.read_volume([&](std::size_t, std::size_t) { check_cancelled(cancelled); });
    else
        before = read_allocated(host, cancelled);
    check_cancelled(cancelled);
    if (observe)
        observe(StorageEditStage::editing);
    const auto staged = stage_usb_copies(
        requests, sources, [&](const auto& path) { return read_fat_image_file(before, path); },
        cancelled);
    if (!staged.empty())
        requests = staged;
    const auto expected = editor ? merge_msc_mount_image(before, editor(before), cancelled)
                                 : edit_fat_image(before, requests, cancelled);
    check_cancelled(cancelled);
    if (editor && expected == before)
        return detail::msc_storage_catalog(before);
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
    verify_cg_guest(guest, firmware);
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
        verify_cg_guest(verification.machine(), firmware);
        auto catalog = detail::msc_storage_catalog(expected);
        check_cancelled(cancelled);
        adopt_machine(std::move(copy.machine_));
        return catalog;
    }
    throw Fault("CG cold boot could not enter native USB storage");
}
std::vector<u8>
Session::read_cg_usb_volume(const std::function<void(std::size_t, std::size_t)>& progress) const {
    check_cg_source(machine());
    auto copy = fork();
    auto host = open_cg_disk(copy.machine());
    auto disk = host.read_volume(progress);
    host.eject();
    return disk;
}
} // namespace emu98
