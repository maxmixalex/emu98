#include "emu98/classpad_session.hpp"
#include <algorithm>
#include <charconv>

namespace emu98::classpad_bw {
namespace {
// USB Flash uses bulk-only SCSI. ClassPad II 02.01.7003 enumerates
// as 07cf:6103. The configuration and endpoints are checked below.
// All packets go through the function controller and the guest IRQ handler.
class FlashHost {
    ClassPadSession& session_;
    UsbController& device_;
    u32 tag_;
    std::vector<u8> descriptor(u16 type, u16 length) {
        device_.setup(0x80, 6, type, 0, length);
        session_.run(2000000);
        auto data = device_.take_in(0);
        session_.run(500000);
        device_.control_read_status();
        session_.run(500000);
        device_.finish_read_status();
        return data;
    }
    void send(std::span<const u8> packet) {
        for (unsigned i = 0; i < 200; ++i) {
            try {
                device_.bulk_out(1, packet);
                return;
            } catch (const UsbNak&) {
                session_.run(10000);
            }
        }
        throw Fault("USB Flash OUT timeout");
    }

  public:
    FlashHost(ClassPadSession& session, UsbController& device, u32 tag)
        : session_(session), device_(device), tag_(tag) {}
    u32 enumerate() {
        device_.reset_bus();
        session_.run(2000000);
        auto dev = descriptor(0x100, 18);
        if (dev.size() != 18 || dev[0] != 18 || dev[1] != 1 || dev[8] != 0xcf || dev[9] != 7 ||
            (dev[10] != 2 && !(session_.color() && dev[10] == 3)) || dev[11] != 0x61)
            throw Fault("Select USB Flash on the ClassPad");
        device_.setup(0, 5, 7, 0, 0);
        session_.run(1000000);
        auto config = descriptor(0x200, 64);
        if (config.size() != 32 || config[1] != 2 || config[5] != 1 || config[14] != 8 ||
            config[15] != 6 || config[16] != 0x50 || config[20] != 1 || config[27] != 0x82)
            throw Fault("Unsupported USB Flash configuration");
        device_.setup(0, 9, 1, 0, 0);
        session_.run(1000000);
        device_.control_write_status();
        session_.run(1000000);
        command(0x12, 36);            // INQUIRY
        command(0, 0);                // TEST UNIT READY
        command(3, 18);               // REQUEST SENSE
        auto info = command(0x25, 8); // READ CAPACITY(10)
        const auto be32 = [&](unsigned i) {
            return (u32(info[i]) << 24) | (u32(info[i + 1]) << 16) | (u32(info[i + 2]) << 8) |
                   info[i + 3];
        };
        if (be32(4) != 512 || be32(0) >= ClassPadSession::flash_bytes / 512)
            throw Fault("Invalid USB Flash geometry");
        // This firmware advertises LBAs beyond the FAT partition, where
        // reads may return a stale transfer buffer. Bound I/O by the MBR.
        const auto mbr = command(0x28, 512);
        const auto le32 = [&](unsigned i) {
            return u32(mbr[i]) | (u32(mbr[i + 1]) << 8) | (u32(mbr[i + 2]) << 16) |
                   (u32(mbr[i + 3]) << 24);
        };
        const auto first = le32(454), length = le32(458);
        if (mbr[510] != 0x55 || mbr[511] != 0xaa || !mbr[450] || !first || !length ||
            first > be32(0) || length > be32(0) + 1 - first)
            throw Fault("Invalid USB Flash partition");
        return first + length;
    }
    std::vector<u8> command(u8 opcode, u16 length, u32 sector = 0,
                            std::span<const u8> data_out = {}) {
        std::array<u8, 31> cbw{'U', 'S', 'B', 'C'};
        ++tag_;
        for (unsigned i = 0; i < 4; ++i)
            cbw[4 + i] = u8(tag_ >> (8 * i));
        cbw[8] = u8(length);
        cbw[9] = u8(length >> 8);
        cbw[12] = (opcode == 0x1b || opcode == 0x2a) ? 0 : 128;
        cbw[14] = opcode < 32 ? 6 : 10;
        cbw[15] = opcode;
        if (opcode == 0x12 || opcode == 3)
            cbw[19] = u8(length);
        if (opcode == 0x1b)
            cbw[19] = 2; // LOEJ, START=0
        if (opcode == 0x28 || opcode == 0x2a) {
            for (unsigned i = 0; i < 4; ++i)
                cbw[17 + i] = u8(sector >> (24 - 8 * i));
            cbw[23] = 1;
        }
        send(cbw);
        if (opcode == 0x2a) {
            while (!data_out.empty()) {
                session_.run(10000);
                send(data_out.first(64));
                data_out = data_out.subspan(64);
            }
            length = 0;
        }
        std::vector<u8> result;
        for (unsigned retry = 0; retry < 100; ++retry) {
            session_.run(50000);
            // The guest drops its pull-up on eject before the CSW is polled.
            if (opcode == 0x1b && !device_.ready())
                return {};
            try {
                const auto data = device_.take_in(4);
                if (result.size() == length) {
                    if (data.size() != 13 || data[0] != 'U' || data[1] != 'S' || data[2] != 'B' ||
                        data[3] != 'S' ||
                        !std::equal(cbw.begin() + 4, cbw.begin() + 8, data.begin() + 4) ||
                        !std::all_of(data.begin() + 8, data.end(), [](u8 b) { return b == 0; }))
                        throw Fault("USB Flash command status failed");
                    session_.run(50000);
                    return result;
                }
                if (data.empty() || data.size() > length - result.size())
                    throw Fault("Invalid USB Flash data packet");
                result.insert(result.end(), data.begin(), data.end());
            } catch (const UsbNak&) {
            }
        }
        throw Fault("USB Flash IN timeout");
    }
};
} // namespace

void ClassPadSession::usb_connect(bool attached) {
    if (board_->usb_attached() == attached)
        return;
    events_.push_back({board_->cpu().cycles, 'C', unsigned(attached), 0});
    board_->usb_connect(attached);
    sectors_ = 0;
}
u32 ClassPadSession::usb_enumerate() {
    usb_command('E', 0);
    return sectors_;
}
std::vector<u8> ClassPadSession::usb_read(u32 sector) {
    return usb_command('B', sector);
}
void ClassPadSession::usb_write(u32 sector, std::string_view hex) {
    usb_command('W', sector, hex);
}
void ClassPadSession::usb_eject() {
    usb_command('J', 0);
}
std::vector<u8> ClassPadSession::usb_command(char op, u32 sector, std::string_view hex) {
    if (!board_->usb_ready())
        throw Fault("Connect USB and select USB Flash first");
    if (!breakpoints.empty())
        throw Fault("Clear breakpoints before a USB transaction");
    if (op != 'E' && sector >= sectors_)
        throw Fault("USB Flash not enumerated or sector out of range");
    const auto cycle = board_->cpu().cycles;
    // Failed host requests must not leave a half-delivered transaction in
    // the controller or create an unreplayable state.
    auto backup = transferring_ ? nullptr : std::make_unique<Probe>(*board_);
    try {
        // Reserve eight distinct tags per event for the
        // enumeration sequence and keep them deterministic on snapshot replay.
        FlashHost host(*this, *board_->usb_, u32(events_.size()) * 8u);
        std::vector<u8> result;
        auto count = sectors_;
        if (op == 'E')
            count = host.enumerate();
        else if (op == 'B')
            result = host.command(0x28, 512, sector);
        else if (op == 'W') {
            std::array<u8, 512> bytes{};
            if (hex.size() != 2 * bytes.size())
                throw Fault("Expected 512 hex-encoded USB sector bytes");
            for (std::size_t i = 0; i < bytes.size(); ++i) {
                const auto* pos = hex.data() + 2 * i;
                auto parsed = std::from_chars(pos, pos + 2, bytes[i], 16);
                if (parsed.ec != std::errc{} || parsed.ptr != pos + 2)
                    throw Fault("Invalid USB sector hex");
            }
            host.command(0x2a, 512, sector, bytes);
        } else {
            host.command(0x1b, 0);
            count = 0;
        }
        events_.push_back({cycle, op, sector, 0, std::string(hex)});
        sectors_ = count;
        return result;
    } catch (...) {
        if (backup)
            board_.swap(backup);
        throw;
    }
}
} // namespace emu98::classpad_bw
