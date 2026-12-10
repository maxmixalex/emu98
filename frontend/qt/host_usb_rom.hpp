#pragma once
#include "emu98/rom_capture.hpp"

#include <atomic>
#include <span>

namespace emu98::desktop {
// Only the worker thread touches libusb. The UI observes these atomic counters.
enum class UsbCapturePhase : u8 { waiting, checking, installing, verifying, launch, receiving };
struct UsbCaptureStatus {
    std::atomic<bool> cancelled{false};
    std::atomic<UsbCapturePhase> phase{UsbCapturePhase::waiting};
    std::atomic<std::size_t> bytes{0}, total{0};
    // Written only by the worker; read only after future.get(). Cleanup is
    // restricted to the original port and the exact verified program bytes.
    std::string device_family; // Non-unique DataTrans hardware identifier.
    u8 bus = 0;
    std::vector<u8> ports, verified_companion;
};
bool host_usb_available() noexcept;
RomCapture receive_usb_rom(UsbCaptureStatus& status, std::span<const u8> companion = {});
bool cleanup_usb_rom(UsbCaptureStatus& status);
} // namespace emu98::desktop
