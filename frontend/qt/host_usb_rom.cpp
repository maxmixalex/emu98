#include "host_usb_rom.hpp"
#include "emu98/usb_rom_capture.hpp"
#include "emu98/usb.hpp"
#include "emu98/profile.hpp"
#include "../../tools/rom-dumper/native_wire.h"

#ifdef EMU98_HOST_USB
#include <libusb.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <memory>
#include <thread>
#endif

namespace emu98::desktop {
#ifdef EMU98_HOST_USB
namespace {
using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;
void check(int code, const char* operation) {
    if (code < 0)
        throw Fault(std::string(operation) + ": " + libusb_error_name(code));
}
struct Context {
    libusb_context* value = nullptr;
    Context() {
        check(libusb_init(&value), "Initialize USB");
    }
    ~Context() {
        libusb_exit(value);
    }
    Context(const Context&) = delete;
    Context& operator=(const Context&) = delete;
};
struct DeviceList {
    libusb_device** value = nullptr;
    ~DeviceList() {
        if (value)
            libusb_free_device_list(value, 1);
    }
};
enum class InterfaceKind : u8 { data_trans, capture };
struct PortPath {
    u8 bus = 0;
    std::vector<u8> ports;
    bool operator==(const PortPath&) const = default;
};
PortPath port_path(libusb_device* device) {
    std::array<u8, 8> path{};
    const int count = libusb_get_port_numbers(device, path.data(), int(path.size()));
    if (count <= 0)
        throw Fault("Cannot identify calculator USB port");
    return {libusb_get_bus_number(device), {path.begin(), path.begin() + count}};
}
struct Connection {
    libusb_device_handle* handle = nullptr;
    int interface_number = -1;
    u8 in = 0, out = 0;
    InterfaceKind kind = InterfaceKind::capture;
    PortPath port;
    ~Connection() {
        close();
    }
    void close() {
        if (handle) {
            if (interface_number >= 0)
                libusb_release_interface(handle, interface_number);
            libusb_close(handle);
            handle = nullptr;
            interface_number = -1;
        }
    }
};
// Only match normal DataTrans or the companion's FF-Bulk interface. Never
// detach a kernel driver, reset the device, or choose a different calculator
// during the switch from the original OS to the add-in.
bool connect_receiver(libusb_context* context, Connection& connection, bool allow_install,
                      const PortPath* required_port, bool allow_capture = true) {
    DeviceList list;
    const auto count = libusb_get_device_list(context, &list.value);
    if (count < 0)
        check(int(count), "Enumerate USB");
    libusb_device* device = nullptr;
    for (std::size_t i = 0; i < std::size_t(count); ++i) {
        libusb_device_descriptor descriptor{};
        if (libusb_get_device_descriptor(list.value[i], &descriptor) ||
            descriptor.idVendor != 0x07cf || descriptor.idProduct != 0x6101)
            continue;
        libusb_config_descriptor* config = nullptr;
        if (libusb_get_active_config_descriptor(list.value[i], &config))
            continue;
        const std::unique_ptr<libusb_config_descriptor, decltype(&libusb_free_config_descriptor)>
            guard(config, libusb_free_config_descriptor);
        for (unsigned j = 0; j < config->bNumInterfaces; ++j) {
            const auto& interface = config->interface[j];
            for (int k = 0; k < interface.num_altsetting; ++k) {
                const auto& alt = interface.altsetting[k];
                if (alt.bInterfaceClass != 0xff || alt.bAlternateSetting != 0)
                    continue;
                const bool capture = allow_capture && alt.bInterfaceSubClass == 0x77 &&
                                     alt.bInterfaceProtocol == 0 && alt.bNumEndpoints == 2;
                const bool normal = allow_install && alt.bInterfaceSubClass == 0 &&
                                    alt.bInterfaceProtocol == 0xff && alt.bNumEndpoints == 3;
                if (!capture && !normal)
                    continue;
                u8 in = 0, out = 0;
                unsigned bulk = 0;
                for (unsigned e = 0; e < alt.bNumEndpoints; ++e) {
                    const auto& ep = alt.endpoint[e];
                    if ((ep.bmAttributes & 3u) != LIBUSB_TRANSFER_TYPE_BULK ||
                        !(ep.bEndpointAddress & 0x0fu))
                        continue;
                    ++bulk;
                    if (ep.bEndpointAddress & LIBUSB_ENDPOINT_IN)
                        in = ep.bEndpointAddress;
                    else
                        out = ep.bEndpointAddress;
                }
                if (bulk != 2 || !in || !out || (normal && (in != 0x82 || out != 1)))
                    continue;
                auto port = port_path(list.value[i]);
                if (required_port && port != *required_port)
                    continue;
                if (device)
                    throw Fault("Disconnect other calculators before receiving a ROM");
                device = list.value[i];
                connection.interface_number = alt.bInterfaceNumber;
                connection.in = in;
                connection.out = out;
                connection.kind = capture ? InterfaceKind::capture : InterfaceKind::data_trans;
                connection.port = std::move(port);
            }
        }
    }
    if (!device)
        return false;
    const int number = connection.interface_number;
    connection.interface_number = -1;
    const int opened = libusb_open(device, &connection.handle);
    if (opened == LIBUSB_ERROR_NO_DEVICE) {
        connection.close();
        return false;
    }
    check(opened, "Open calculator (check WinUSB driver or USB permissions)");
    const int claimed = libusb_claim_interface(connection.handle, number);
    if (claimed == LIBUSB_ERROR_NO_DEVICE) {
        connection.close();
        return false;
    }
    check(claimed, "Claim calculator USB interface");
    connection.interface_number = number;
    return true;
}

class PhysicalP7 final : public Protocol7Host {
  public:
    PhysicalP7(Connection& connection, const UsbCaptureStatus& status)
        : connection_(connection), status_(status) {}
    void enable() {
        enable_interface();
        start();
    }
    // Both modes use the original CASIOWIN USB interface. The ordinary P7
    // initial check is read-only; only the companion returns the ROM header.
    std::vector<u8> probe() {
        enable_interface();
        send(e98_native_probe, 0);
        auto reply = receive_packet(E98_NATIVE_HEADER_SIZE);
        if (reply.front() != E98_NATIVE_ACK)
            return reply;
        while (reply.size() < E98_NATIVE_PROBE_SIZE) {
            const auto part = receive_packet(E98_NATIVE_PROBE_SIZE - reply.size());
            reply.insert(reply.end(), part.begin(), part.end());
        }
        auto expected = std::to_array(e98_native_probe);
        expected[0] = E98_NATIVE_ACK;
        if (!std::ranges::equal(reply, expected))
            throw Fault("Unexpected calculator transfer handshake");
        set_active(true);
        return {};
    }
    RomCapture receive_native(std::span<const u8> initial, UsbCaptureStatus& status) {
        deadline_ = Clock::now() + 30min;
        status.total = E98_CAPTURE_SIZE;
        status.bytes = 0;
        status.phase = UsbCapturePhase::receiving;
        return receive_native_rom(
            initial, [&](std::size_t remaining) { return receive_packet(remaining); },
            [&] {
                constexpr std::array<u8, 1> ack{E98_NATIVE_ACK};
                send(ack, 0);
            },
            [&](std::size_t bytes) { status.bytes = bytes; });
    }

  private:
    Connection& connection_;
    const UsbCaptureStatus& status_;
    bool active_ = false;
    Clock::time_point deadline_ = Clock::now() + 3min;
    void enable_interface() {
        check_transfer();
        check(libusb_control_transfer(connection_.handle, 0x41, 1, 0, 0, nullptr, 0, 1000),
              "Enable calculator data transfer");
    }
    void check_transfer() const {
        if (status_.cancelled)
            throw Fault("USB capture cancelled");
        if (Clock::now() >= deadline_)
            throw Fault("Calculator file transfer timed out");
    }
    bool active() const override {
        return active_;
    }
    void set_active(bool value) override {
        active_ = value;
    }
    void send(std::span<const u8> data, unsigned) override {
        check_transfer();
        int count = 0;
        // libusb's API uses a mutable buffer even for an OUT transfer.
        std::vector<u8> bytes(data.begin(), data.end());
        check(libusb_bulk_transfer(connection_.handle, connection_.out, bytes.data(),
                                   int(bytes.size()), &count, 2000),
              "Send calculator file data");
        if (count != int(bytes.size()))
            throw Fault("Incomplete calculator file transfer");
    }
    std::vector<u8> packet(unsigned) override {
        return receive_packet(2048);
    }
    std::vector<u8> receive_packet(std::size_t limit) {
        std::array<u8, 2048> buffer{};
        const auto length = (std::min)(limit, buffer.size());
        if (!length)
            throw Fault("Invalid USB receive length");
        const auto deadline = (std::min)(deadline_, Clock::now() + 10s);
        while (!status_.cancelled && Clock::now() < deadline) {
            int count = 0;
            const int result = libusb_bulk_transfer(connection_.handle, connection_.in,
                                                    buffer.data(), int(length), &count, 200);
            if (result != LIBUSB_ERROR_TIMEOUT)
                check(result, "Receive calculator file data");
            if (count < 0 || std::size_t(count) > length)
                throw Fault("Invalid USB transfer length");
            if (count)
                return {buffer.begin(), buffer.begin() + count};
        }
        throw Fault(status_.cancelled ? "USB capture cancelled"
                                      : "Calculator file transfer timed out");
    }
};
} // namespace
bool host_usb_available() noexcept {
    return true;
}
RomCapture receive_usb_rom(UsbCaptureStatus& status, std::span<const u8> companion) {
    if (status.cancelled)
        throw Fault("USB capture cancelled");
    status.ports.clear();
    status.device_family.clear();
    status.verified_companion.clear();
    Context context;
    Connection connection;
    const auto wait = [&](bool allow_install, const PortPath* port) {
        const auto deadline = Clock::now() + 5min;
        while (!status.cancelled && Clock::now() < deadline) {
            if (connect_receiver(context.value, connection, allow_install, port))
                break;
            std::this_thread::sleep_for(100ms);
        }
        if (!connection.handle || status.cancelled)
            throw Fault(status.cancelled ? "USB capture cancelled"
                                         : "Calculator connection timed out");
    };
    wait(true, nullptr);
    if (connection.kind == InterfaceKind::data_trans) {
        status.phase = UsbCapturePhase::checking;
        PhysicalP7 host(connection, status);
        const auto initial = host.probe();
        if (!initial.empty())
            return host.receive_native(initial, status);
        if (!companion.empty()) {
            status.device_family = host.prepare_rom_dumper(
                companion,
                [&](RomDumperStage stage) {
                    status.bytes = 0;
                    status.total = stage == RomDumperStage::checking ? 0 : companion.size();
                    switch (stage) {
                    case RomDumperStage::checking:
                        status.phase = UsbCapturePhase::checking;
                        break;
                    case RomDumperStage::installing:
                        status.phase = UsbCapturePhase::installing;
                        break;
                    case RomDumperStage::verifying:
                        status.phase = UsbCapturePhase::verifying;
                        break;
                    }
                },
                [&](std::size_t done, std::size_t total) {
                    status.total = total;
                    status.bytes = done;
                });
            status.verified_companion.assign(companion.begin(), companion.end());
        }
        host.end();
        const auto port = connection.port;
        status.bus = port.bus;
        status.ports = port.ports;
        connection.close();
        status.total = 0;
        status.bytes = 0;
        status.phase = UsbCapturePhase::launch;
        const auto deadline = Clock::now() + 5min;
        while (!status.cancelled && Clock::now() < deadline) {
            if (connect_receiver(context.value, connection, true, &port)) {
                if (connection.kind == InterfaceKind::capture)
                    break; // Legacy FF-Bulk companion.
                PhysicalP7 candidate(connection, status);
                std::vector<u8> reply;
                bool native = false;
                try {
                    reply = candidate.probe();
                    native = !reply.empty();
                    if (!native)
                        candidate.end(); // Still in ordinary DataTrans mode.
                } catch (const Fault&) {
                    // The calculator can disconnect/re-enumerate while launching.
                    if (status.cancelled)
                        throw;
                }
                if (native)
                    return candidate.receive_native(reply, status);
                connection.close();
            }
            std::this_thread::sleep_for(250ms);
        }
        if (!connection.handle || status.cancelled)
            throw Fault(status.cancelled ? "USB capture cancelled"
                                         : "Dump program connection timed out");
    }
    status.bytes = 0;
    status.total = gii_sh4a.flash_bytes + capture_overhead;
    status.phase = UsbCapturePhase::receiving;
    const auto deadline = Clock::now() + 5min;
    UsbRomStream stream;
    // Request a multiple of full-/high-speed bulk packet size. Preserve partial
    // reads on timeout and never treat transport short reads as end of capture.
    std::array<u8, 4096> buffer{};
    while (!status.cancelled && Clock::now() < deadline) {
        int count = 0;
        const int result = libusb_bulk_transfer(connection.handle, connection.in, buffer.data(),
                                                int(buffer.size()), &count, 200);
        if (result != LIBUSB_ERROR_TIMEOUT)
            check(result, "Receive calculator ROM");
        if (count < 0 || std::size_t(count) > buffer.size())
            throw Fault("Invalid USB transfer length");
        stream.append(std::span(buffer).first(std::size_t(count)));
        status.bytes = stream.received();
        if (stream.complete() && !status.cancelled)
            return stream.finish();
    }
    throw Fault(status.cancelled ? "USB capture cancelled" : "Calculator ROM transfer timed out");
}
bool cleanup_usb_rom(UsbCaptureStatus& status) {
    if (status.ports.empty() || status.verified_companion.empty())
        throw Fault("No verified companion to remove");
    Context context;
    Connection connection;
    const PortPath port{status.bus, status.ports};
    const auto deadline = Clock::now() + 2min;
    while (!status.cancelled && Clock::now() < deadline) {
        if (connect_receiver(context.value, connection, true, &port, false)) {
            PhysicalP7 host(connection, status);
            host.enable();
            const auto removed = host.remove_rom_dumper(status.verified_companion);
            host.end();
            return removed;
        }
        std::this_thread::sleep_for(100ms);
    }
    throw Fault(status.cancelled ? "Cleanup cancelled" : "Calculator connection timed out");
}
#else
bool host_usb_available() noexcept {
    return false;
}
RomCapture receive_usb_rom(UsbCaptureStatus&, std::span<const u8>) {
    throw Fault("USB reception is unavailable in this build");
}
bool cleanup_usb_rom(UsbCaptureStatus&) {
    throw Fault("USB reception is unavailable in this build");
}
#endif
} // namespace emu98::desktop
