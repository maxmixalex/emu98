#pragma once
#include "emu98/rom_capture.hpp"

#include <atomic>

namespace emu98::desktop {
// Only the worker thread touches libusb. The UI observes these atomic counters.
struct UsbCaptureStatus {
    std::atomic<bool> cancelled{false};
    std::atomic<bool> connected{false};
    std::atomic<std::size_t> bytes{0};
};
bool host_usb_available() noexcept;
RomCapture receive_usb_rom(UsbCaptureStatus& status);
} // namespace emu98::desktop
