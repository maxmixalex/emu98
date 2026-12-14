#include "usb_msc.hpp"
#include "emu98/session.hpp"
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
            if (len < 9 || matched || d[3] != 0 || d[4] != 2 || d[5] != 8 ||
                d[6] != 6 || d[7] != 0x50)
                throw Fault("Expected one SCSI Bulk-Only mass-storage interface");
            result.interface_number = d[2];
            matched = true;
        } else if (d[1] == 5) {
            if (!matched || len < 7 || (d[3] & 3) != 2 || d[4] != packet_bytes ||
                d[5] != 0 || (d[2] & 0x70) || !(d[2] & 15))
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
std::array<u8, 31> make_msc_cbw(u32 tag, u32 bytes, std::span<const u8> cdb) {
    if (cdb.empty() || cdb.size() > 16)
        throw Fault("Invalid SCSI command length");
    std::array<u8, 31> cbw{};
    auto out = std::span(cbw);
    put_le32(out.first(4), cbw_signature);
    put_le32(out.subspan(4, 4), tag);
    put_le32(out.subspan(8, 4), bytes);
    cbw[12] = bytes ? 0x80 : 0;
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

UsbMassStorageHost Machine::usb_mass_storage_host() {
    if (profile.id != giii_sh4a_research.id || !usb_ || has_debug_stops())
        throw Fault("Mass-storage host requires an enabled GIII controller and debugger off");
    return UsbMassStorageHost(*this, *usb_);
}
void UsbMassStorageHost::run(u64 cycles) {
    m_.run(cycles);
    if (m_.at_breakpoint() || m_.cpu.illegal || m_.cpu.exceptions)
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
    if (device[0] != 18 || device[1] != 1 || device[7] != packet_bytes ||
        device[8] != 0xcf || device[9] != 7 || device[17] != 1)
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
std::vector<u8> UsbMassStorageHost::command(std::span<const u8> cdb, u32 bytes) {
    if (!in_pipe_ || !out_endpoint_ || bytes > max_read_blocks * block_bytes)
        throw Fault("USB mass-storage command outside transport bounds");
    const auto tag = ++tag_;
    const auto cbw = detail::make_msc_cbw(tag, bytes, cdb);
    bool sent = false;
    for (unsigned i = 0; i < 5000; ++i) {
        try {
            u_.bulk_out(out_endpoint_, cbw);
            sent = true;
            break;
        } catch (const UsbNak&) {
            run(20'000);
        }
    }
    if (!sent)
        throw Fault("USB mass-storage OUT timeout");
    run(20'000);
    std::vector<u8> data;
    data.reserve(bytes);
    while (data.size() < bytes) {
        const auto part = packet(in_pipe_);
        if (part.size() > bytes - data.size())
            throw Fault("Oversized USB mass-storage data packet");
        data.insert(data.end(), part.begin(), part.end());
        run(20'000);
        if (part.size() < packet_bytes)
            break;
    }
    const auto csw = packet(in_pipe_);
    detail::validate_msc_csw(csw, tag, bytes, u32(data.size()));
    run(20'000);
    return data;
}
std::vector<u8> UsbMassStorageHost::read_blocks(u32 lba, unsigned count) {
    if (!blocks_ || !count || count > max_read_blocks || lba >= blocks_ ||
        count > blocks_ - lba)
        throw Fault("USB mass-storage read outside logical disk");
    const std::array<u8, 10> cdb{0x28, 0, u8(lba >> 24), u8(lba >> 16), u8(lba >> 8),
                                 u8(lba), 0, u8(count >> 8), u8(count), 0};
    return command(cdb, count * block_bytes);
}
std::vector<u8> UsbMassStorageHost::read_volume(
    const std::function<void(std::size_t, std::size_t)>& progress) {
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
std::vector<u8> Session::read_giii_usb_volume(
    const std::function<void(std::size_t, std::size_t)>& progress) const {
    const auto& original = machine();
    if (original.profile.id != giii_sh4a_research.id || !original.usb() ||
        original.usb()->attached() || original.serial_attached() || original.cpu.exceptions ||
        original.cpu.illegal || (original.nor_status() && original.nor_status()->busy))
        throw Fault("GIII USB capture requires a booted, detached, fault-free calculator");
    auto copy = fork();
    auto& guest = copy.machine();
    auto host = guest.usb_mass_storage_host();
    guest.usb_connect(true);
    guest.run(20'000'000);
    if (!guest.usb()->ready())
        guest.key("F1");
    for (unsigned i = 0; i < 60 && !guest.usb()->ready(); ++i)
        guest.run(5'000'000);
    host.enumerate();
    // The native OS may update its Main Memory export on USB connection.
    // All of those changes remain on the disposable fork.
    return host.read_volume(progress);
}
} // namespace emu98
