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
    std::atomic<std::size_t> bytes{0};
};
bool host_usb_available() noexcept;
RomCapture receive_usb_rom(UsbCaptureStatus& status, std::span<const u8> companion = {});
} // namespace emu98::desktop
