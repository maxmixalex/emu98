#include "emu98/host_serial.hpp"

#include <algorithm>
#include <array>
#include <cerrno>
#include <cstring>
#include <limits>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <fcntl.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>
#endif

namespace emu98 {
namespace {
#ifdef _WIN32
[[noreturn]] void port_fault(const char* operation) {
    const auto error = GetLastError();
    throw Fault(std::string(operation) + " (Win32 error " + std::to_string(error) + ")");
}
#else
[[noreturn]] void port_fault(const char* operation) {
    throw Fault(std::string(operation) + ": " + std::strerror(errno));
}
speed_t host_speed(u32 baud) {
    switch (baud) {
    case 1200:
        return B1200;
    case 1800:
        return B1800;
    case 2400:
        return B2400;
    case 4800:
        return B4800;
    case 9600:
        return B9600;
    case 19200:
        return B19200;
    case 38400:
        return B38400;
    case 57600:
        return B57600;
    case 115200:
        return B115200;
    case 230400:
        return B230400;
    default:
        throw Fault("Unsupported physical serial baud rate");
    }
}
#endif
const std::string& require_unplugged(const Machine& machine, const std::string& path) {
    if (machine.serial_attached())
        throw Fault("Disconnect the existing serial transport first");
    return path;
}
void validate(SerialFormat format) {
    if (!format.baud || (format.data_bits != 7 && format.data_bits != 8) ||
        (format.stop_bits != 1 && format.stop_bits != 2))
        throw Fault("Unsupported physical serial framing");
}
} // namespace

struct HostSerialPort::Impl {
#ifdef _WIN32
    HANDLE handle = INVALID_HANDLE_VALUE;
    DCB original{};
    COMMTIMEOUTS timeouts{};
    bool saved = false;
    ~Impl() {
        if (handle != INVALID_HANDLE_VALUE) {
            if (saved) {
                PurgeComm(handle, PURGE_RXABORT | PURGE_TXABORT | PURGE_RXCLEAR | PURGE_TXCLEAR);
                SetCommState(handle, &original);
                SetCommTimeouts(handle, &timeouts);
            }
            CloseHandle(handle);
        }
    }
    COMSTAT status() const {
        COMSTAT state{};
        DWORD errors = 0;
        if (!ClearCommError(handle, &errors, &state))
            port_fault("Query COM status");
        if (errors & (CE_BREAK | CE_FRAME | CE_OVERRUN | CE_RXOVER | CE_RXPARITY))
            throw Fault("Physical COM receive error");
        return state;
    }
#else
    int fd = -1;
    termios original{};
    bool saved = false;
    ~Impl() {
        if (fd >= 0) {
            if (saved) {
                tcflush(fd, TCIOFLUSH);
                tcsetattr(fd, TCSANOW, &original);
                ioctl(fd, TIOCNXCL);
            }
            close(fd);
        }
    }
    bool readable() const {
        // Request read readiness explicitly: some BSD PTYs signal EOF as readable.
        pollfd p{fd, POLLIN, 0};
        const auto result = poll(&p, 1, 0);
        if (result < 0 && errno != EINTR)
            port_fault("Poll TTY");
        if (result > 0 && (p.revents & (POLLERR | POLLHUP | POLLNVAL)))
            throw Fault("Physical TTY disconnected");
        return result > 0 && (p.revents & POLLIN);
    }
#endif
};
HostSerialPort::HostSerialPort(const std::string& path) : impl_(std::make_unique<Impl>()) {
#ifdef _WIN32
    if (path.size() < 4 || path.size() > 8 || path.substr(0, 3) != "COM" ||
        path.find_first_not_of("0123456789", 3) != std::string::npos || path[3] == '0')
        throw Fault("Physical port must be COMn (uppercase)");
    const auto device = "\\\\.\\" + path;
    impl_->handle = CreateFileA(device.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr,
                                OPEN_EXISTING, 0, nullptr);
    if (impl_->handle == INVALID_HANDLE_VALUE)
        port_fault("Open COM port");
    impl_->original.DCBlength = static_cast<DWORD>(sizeof(DCB));
    if (!GetCommState(impl_->handle, &impl_->original) ||
        !GetCommTimeouts(impl_->handle, &impl_->timeouts))
        port_fault("Read COM configuration");
    impl_->saved = true;
    COMMTIMEOUTS timeout{};
    timeout.ReadIntervalTimeout = MAXDWORD;
    timeout.WriteTotalTimeoutConstant = 10;
    if (!SetCommTimeouts(impl_->handle, &timeout) ||
        !PurgeComm(impl_->handle, PURGE_RXCLEAR | PURGE_TXCLEAR))
        port_fault("Initialize COM port");
#else
    impl_->fd = open(path.c_str(), O_RDWR | O_NOCTTY | O_NONBLOCK | O_CLOEXEC);
    if (impl_->fd < 0)
        port_fault("Open TTY");
    if (tcgetattr(impl_->fd, &impl_->original) != 0)
        port_fault("Read TTY configuration");
    if (ioctl(impl_->fd, TIOCEXCL) != 0)
        port_fault("Reserve TTY");
    impl_->saved = true;
    if (tcflush(impl_->fd, TCIOFLUSH) != 0)
        port_fault("Initialize TTY");
#endif
}
HostSerialPort::~HostSerialPort() = default;
void HostSerialPort::configure(SerialFormat format) {
    validate(format);
#ifdef _WIN32
    auto settings = impl_->original;
    settings.BaudRate = format.baud;
    settings.ByteSize = static_cast<BYTE>(format.data_bits);
    settings.StopBits = static_cast<BYTE>(format.stop_bits == 2 ? TWOSTOPBITS : ONESTOPBIT);
    const auto parity = format.parity == SerialParity::even  ? EVENPARITY
                        : format.parity == SerialParity::odd ? ODDPARITY
                                                             : NOPARITY;
    settings.Parity = static_cast<BYTE>(parity);
    settings.fBinary = TRUE;
    settings.fParity = format.parity != SerialParity::none;
    settings.fOutxCtsFlow = settings.fOutxDsrFlow = settings.fDsrSensitivity = FALSE;
    settings.fDtrControl = DTR_CONTROL_DISABLE;
    settings.fRtsControl = RTS_CONTROL_DISABLE;
    settings.fOutX = settings.fInX = settings.fErrorChar = settings.fNull = FALSE;
    settings.fAbortOnError = FALSE;
    if (!SetCommState(impl_->handle, &settings))
        port_fault("Configure COM port");
#else
    auto settings = impl_->original;
    settings.c_iflag = IGNBRK | IGNPAR | INPCK;
    settings.c_oflag = settings.c_lflag = 0;
    settings.c_cflag = CLOCAL | CREAD | (format.data_bits == 7 ? CS7 : CS8);
    if (format.stop_bits == 2)
        settings.c_cflag |= CSTOPB;
    if (format.parity != SerialParity::none)
        settings.c_cflag |= PARENB;
    if (format.parity == SerialParity::odd)
        settings.c_cflag |= PARODD;
    settings.c_cc[VMIN] = 1;
    settings.c_cc[VTIME] = 0;
    const auto speed = host_speed(format.baud);
    if (cfsetispeed(&settings, speed) != 0 || cfsetospeed(&settings, speed) != 0 ||
        tcsetattr(impl_->fd, TCSANOW, &settings) != 0)
        port_fault("Configure TTY");
#endif
}
std::size_t HostSerialPort::read(std::span<u8> bytes) {
    if (bytes.size() > 4096)
        throw Fault("Physical serial read exceeds chunk limit");
#ifdef _WIN32
    (void)impl_->status();
    if (bytes.empty())
        return 0;
    DWORD count = 0;
    if (!ReadFile(impl_->handle, bytes.data(), static_cast<DWORD>(bytes.size()), &count, nullptr))
        port_fault("Read COM port");
#else
    // Even an empty read checks for peer loss while the software queue is full.
    if (!impl_->readable() || bytes.empty())
        return 0;
    const auto count = ::read(impl_->fd, bytes.data(), bytes.size());
    if (count == 0)
        throw Fault("Physical TTY disconnected");
    if (count < 0) {
        if (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR)
            return 0;
        port_fault("Read TTY");
    }
#endif
    return static_cast<std::size_t>(count);
}
std::size_t HostSerialPort::write(std::span<const u8> bytes) {
    if (bytes.size() > 4096)
        throw Fault("Physical serial write exceeds chunk limit");
#ifdef _WIN32
    (void)impl_->status();
    DWORD count = 0;
    if (!WriteFile(impl_->handle, bytes.data(), static_cast<DWORD>(bytes.size()), &count, nullptr))
        port_fault("Write COM port");
#else
    (void)impl_->readable();
    const auto count = ::write(impl_->fd, bytes.data(), bytes.size());
    if (count < 0) {
        if (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR)
            return 0;
        port_fault("Write TTY");
    }
#endif
    return static_cast<std::size_t>(count);
}
bool HostSerialPort::output_idle() {
#ifdef _WIN32
    return impl_->status().cbOutQue == 0;
#else
    (void)impl_->readable();
    int queued = 0;
    if (ioctl(impl_->fd, TIOCOUTQ, &queued) != 0)
        port_fault("Query TTY output queue");
    return queued == 0;
#endif
}
HostSerialLink::HostSerialLink(Machine& machine, const std::string& path)
    : machine_(machine), port_(require_unplugged(machine, path)) {
    if (machine.serial()->control() & 0x30)
        format_ = machine.serial()->format();
    port_.configure(format_);
    machine_.enable_serial();
}
HostSerialLink::~HostSerialLink() {
    machine_.serial_disconnect();
}
u64 HostSerialLink::execution_budget(u64 nominal, bool accelerate) {
    if (!accelerate || !nominal || !machine_.serial_attached())
        return nominal;
    const auto* serial = machine_.serial();
    // Bound the extra guest time by bytes already received from the real
    // wire. Never run ahead while awaiting a response or draining host TX.
    if (!pending_.empty() || serial->transmit_pending() || serial->format() != format_ ||
        !serial->external_receiver_available())
        return nominal;
    const auto frames = std::min<u64>(serial->incoming(), 256);
    const auto maximum = nominal > std::numeric_limits<u64>::max() / 4
                             ? std::numeric_limits<u64>::max()
                             : nominal * 4;
    const auto budget = std::clamp(frames * serial->frame_cycles(), nominal, maximum);
    if (budget == nominal)
        return nominal;
    const auto bits = 1u + format_.data_bits + format_.stop_bits +
                      (format_.parity != SerialParity::none ? 1u : 0u);
    const auto frame_time =
        std::chrono::microseconds((u64(bits) * 1'000'000 + format_.baud - 1) / format_.baud);
    if (std::chrono::steady_clock::now() - last_write_ < frame_time || !port_.output_idle())
        return nominal;
    return budget;
}
void HostSerialLink::check_connection() {
    if (!machine_.serial_attached())
        throw Fault("Physical serial endpoint was disconnected");
    // Both backends check port status even when the requested read is empty.
    (void)port_.read({});
}
void HostSerialLink::pump() {
    if (!machine_.serial_attached())
        throw Fault("Physical serial endpoint was disconnected");
    const auto* serial = machine_.serial();
    if (serial->outgoing() > Scif::host_limit - pending_.size())
        throw Fault("Physical serial output queue full");
    if (serial->outgoing()) {
        const auto frames = machine_.serial_drain_frames();
        pending_.insert(pending_.end(), frames.begin(), frames.end());
    }
    const auto desired = pending_.empty() ? (serial->control() & 0x30 ? serial->format() : format_)
                                          : pending_.front().format;
    // A driver may report an empty queue before its final shift register is
    // idle. Give the last accepted byte a full old-format frame before switching.
    const auto bits = 1u + format_.data_bits + format_.stop_bits +
                      (format_.parity != SerialParity::none ? 1u : 0u);
    const auto frame_us = (u64(bits) * 1'000'000 + format_.baud - 1) / format_.baud;
    const auto frame_time = std::chrono::microseconds(frame_us);
    if (desired != format_ && std::chrono::steady_clock::now() - last_write_ >= frame_time &&
        port_.output_idle()) {
        port_.configure(desired);
        format_ = desired;
    }
    std::array<u8, 4096> buffer{};
    if (!pending_.empty() && pending_.front().format == format_) {
        std::size_t count = 0;
        for (const auto& frame : pending_) {
            if (frame.format != format_ || count == buffer.size())
                break;
            buffer[count++] = frame.byte;
        }
        const auto written = port_.write(std::span<const u8>(buffer).first(count));
        for (std::size_t i = 0; i < written; ++i)
            pending_.pop_front();
        if (written)
            last_write_ = std::chrono::steady_clock::now();
        stats_.sent += written;
    }
    const bool accepting = serial->external_receiver_available() && serial->format() == format_;
    // Don't consume bytes from the OS that cannot fit in the guest's software
    // queue. In particular, a full queue is not a disconnect or an overrun of
    // the emulated hardware FIFO. An empty read still checks the port status.
    const auto limit =
        accepting ? std::min(buffer.size(), Scif::host_limit - serial->incoming()) : buffer.size();
    const auto count = port_.read(std::span(buffer).first(limit));
    if (count) {
        if (accepting) {
            machine_.serial_inject(std::span<const u8>(buffer).first(count));
            stats_.received += count;
        } else {
            stats_.dropped += count;
        }
    }
}
} // namespace emu98
