#include "host_usb_rom.hpp"
#include "emu98/usb_rom_capture.hpp"

#ifdef EMU98_HOST_USB
#include <libusb.h>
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
struct Connection {
    libusb_device_handle* handle = nullptr;
    int interface_number = -1;
    u8 endpoint = 0;
    ~Connection() {
        if (handle) {
            if (interface_number >= 0)
                libusb_release_interface(handle, interface_number);
            libusb_close(handle);
        }
    }
};
// Only match the actual gint device and its FF-Bulk interface. Never open the
// native calculator transfer interface or detach a kernel driver.
bool connect_receiver(libusb_context* context, Connection& connection) {
    DeviceList list;
    const auto count = libusb_get_device_list(context, &list.value);
    if (count < 0)
        check(int(count), "Enumerate USB");
    libusb_device* device = nullptr;
    int number = -1;
    u8 endpoint = 0;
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
                if (alt.bInterfaceClass != 0xff || alt.bInterfaceSubClass != 0x77 ||
                    alt.bInterfaceProtocol != 0 || alt.bAlternateSetting != 0 ||
                    alt.bNumEndpoints != 2)
                    continue;
                u8 in = 0;
                unsigned out = 0;
                for (unsigned e = 0; e < alt.bNumEndpoints; ++e) {
                    const auto& ep = alt.endpoint[e];
                    if ((ep.bmAttributes & 3u) != LIBUSB_TRANSFER_TYPE_BULK ||
                        !(ep.bEndpointAddress & 0x0fu))
                        continue;
                    if (ep.bEndpointAddress & LIBUSB_ENDPOINT_IN)
                        in = ep.bEndpointAddress;
                    else
                        ++out;
                }
                if (!in || out != 1)
                    continue;
                if (device)
                    throw Fault("Disconnect other fxlink calculators before receiving a ROM");
                device = list.value[i];
                number = alt.bInterfaceNumber;
                endpoint = in;
            }
        }
    }
    if (!device)
        return false;
    check(libusb_open(device, &connection.handle),
          "Open calculator (check WinUSB driver or USB permissions)");
    check(libusb_claim_interface(connection.handle, number), "Claim calculator FF-Bulk interface");
    connection.interface_number = number;
    connection.endpoint = endpoint;
    return true;
}
} // namespace
bool host_usb_available() noexcept {
    return true;
}
RomCapture receive_usb_rom(UsbCaptureStatus& status) {
    if (status.cancelled)
        throw Fault("USB capture cancelled");
    Context context;
    Connection connection;
    const auto deadline = Clock::now() + 5min;
    while (!status.cancelled && Clock::now() < deadline) {
        if (connect_receiver(context.value, connection))
            break;
        std::this_thread::sleep_for(100ms);
    }
    if (!connection.handle || status.cancelled)
        throw Fault(status.cancelled ? "USB capture cancelled" : "Calculator connection timed out");
    status.connected = true;
    UsbRomStream stream;
    // Request a multiple of full-/high-speed bulk packet size. Preserve partial
    // reads on timeout and never treat transport short reads as end of capture.
    std::array<u8, 4096> buffer{};
    while (!status.cancelled && Clock::now() < deadline) {
        int count = 0;
        const int result = libusb_bulk_transfer(connection.handle, connection.endpoint, buffer.data(),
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
#else
bool host_usb_available() noexcept {
    return false;
}
RomCapture receive_usb_rom(UsbCaptureStatus&) {
    throw Fault("Native USB receiver was not built; use the external fxlink receiver");
}
#endif
} // namespace emu98::desktop
