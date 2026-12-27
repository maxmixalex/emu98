#include "native_storage.hpp"
#include "emu98/storage_path.hpp"
#include "emu98/usb_rom_capture.hpp"
#include "../tools/rom-dumper/native_wire.h"
#include <algorithm>
#include <iomanip>
#include <set>
#include <sstream>
namespace emu98 {
namespace {
constexpr std::size_t file_limit = 768 * 1024;
using Bytes = std::vector<u8>;
std::string hexnum(u32 v, unsigned n) {
    constexpr char digits[] = "0123456789ABCDEF";
    std::string s(n, '0');
    while (n) {
        s[--n] = digits[v & 15];
        v >>= 4;
    }
    if (v)
        throw Fault("Protocol 7 field overflow");
    return s;
}
u32 parsehex(std::span<const u8> b) {
    if (b.empty() || b.size() > 8)
        throw Fault("invalid Protocol 7 hex length");
    u32 v = 0;
    for (u8 c : b) {
        unsigned d;
        if (c >= '0' && c <= '9')
            d = c - '0';
        else if (c >= 'A' && c <= 'F')
            d = c - 'A' + 10;
        else if (c >= 'a' && c <= 'f')
            d = c - 'a' + 10;
        else
            throw Fault("invalid Protocol 7 hex digit");
        v = (v << 4) | d;
    }
    return v;
}
std::span<const u8> view(const std::string& s) {
    return {reinterpret_cast<const u8*>(s.data()), s.size()};
}
std::string text(std::span<const u8> b) {
    return {b.begin(), b.end()};
}
Bytes p7(u8 kind, u8 sub, std::span<const u8> data = {}) {
    Bytes b{kind};
    auto s = hexnum(sub, 2);
    b.insert(b.end(), s.begin(), s.end());
    if (data.empty())
        b.push_back('0');
    else {
        Bytes enc;
        for (u8 v : data) {
            if (v < 32) {
                enc.push_back(0x5c);
                enc.push_back(v + 32);
            } else {
                enc.push_back(v);
                if (v == 0x5c)
                    enc.push_back(v);
            }
        }
        if (enc.size() > 1024)
            throw Fault("Protocol 7 extended payload exceeds bound");
        auto len = "1" + hexnum(u32(enc.size()), 4);
        b.insert(b.end(), len.begin(), len.end());
        b.insert(b.end(), enc.begin(), enc.end());
    }
    u8 sum = 0;
    for (std::size_t i = 1; i < b.size(); ++i)
        sum += b[i];
    auto cs = hexnum(u8(0 - sum), 2);
    b.insert(b.end(), cs.begin(), cs.end());
    return b;
}
Bytes decode(std::span<const u8> b) {
    if (b.size() < 10 || b[3] != '1')
        throw Fault("expected Protocol 7 extended frame");
    Bytes out;
    for (std::size_t i = 8; i < b.size() - 2; ++i) {
        u8 v = b[i];
        if (v == 0x5c) {
            if (++i >= b.size() - 2)
                throw Fault("truncated Protocol 7 escape");
            v = b[i];
            if (v != 0x5c) {
                if (v < 32 || v >= 64)
                    throw Fault("invalid Protocol 7 escape");
                v -= 32;
            }
        }
        out.push_back(v);
    }
    return out;
}
Bytes storage_cmd(u8 sub, const std::string& dir, const std::string& name, u32 size = 0,
                  unsigned ow = 0) {
    auto s = hexnum(ow, 2) + "00" + hexnum(size, 8) + hexnum(u32(dir.size()), 2) +
             hexnum(u32(name.size()), 2) + "00000400" + dir + name + "fls0";
    return p7(1, sub, view(s));
}
std::string escaped(std::span<const u8> b) {
    std::string s;
    for (u8 c : b) {
        if (c < 32 || c > 126 || c == '%' || c == '/' || c == '\\' || c == ':')
            s += "%" + hexnum(c, 2);
        else
            s += char(c);
    }
    return s;
}
UsbEntry metadata(std::span<const u8> b) {
    if (b.size() < 28)
        throw Fault("short Protocol 7 metadata");
    unsigned d = parsehex(b.subspan(12, 2)), n = parsehex(b.subspan(14, 2));
    if (text(b.subspan(16, 8)) != "00000400" || b.size() != 28 + d + n || text(b.last(4)) != "fls0")
        throw Fault("unexpected Protocol 7 metadata");
    return {escaped(b.subspan(24, d)), escaped(b.subspan(24 + d, n)), parsehex(b.subspan(4, 8))};
}
// The catalog's escaped form is an opaque, reversible byte identity, not a host path.
std::string read_component(std::string_view encoded, std::size_t limit) {
    std::string raw;
    for (std::size_t i = 0; i < encoded.size(); ++i) {
        u8 byte = u8(encoded[i]);
        if (byte == '%') {
            if (i + 2 >= encoded.size())
                throw Fault("Invalid escaped guest filename");
            byte = u8(parsehex({reinterpret_cast<const u8*>(encoded.data() + i + 1), 2}));
            i += 2;
        }
        if (byte < 32 || byte == 127 || byte == '/' || byte == '\\' || byte == ':')
            throw Fault("Unsafe guest filename component");
        raw.push_back(char(byte));
    }
    if (raw.size() > limit || raw == "." || raw == ".." || escaped(view(raw)) != encoded)
        throw Fault("Invalid guest filename component");
    return raw;
}
void type(std::span<const u8> b, u8 kind, u8 sub) {
    if (b.size() < 6 || b[0] != kind || parsehex(b.subspan(1, 2)) != sub)
        throw Fault("unexpected Protocol 7 type/subtype");
}
} // namespace
void UsbHost::run(u64 cycles) {
    if (cancel_ && cancel_())
        throw Fault("Storage operation cancelled");
    m_.run(cycles);
    if (m_.at_breakpoint() || m_.cpu.illegal)
        throw Fault("guest stopped or illegal opcode during USB transfer");
}
std::vector<u8> UsbHost::control_read(u8 req, u16 value, u16 length) {
    u_.setup(0x80, req, value, 0, length);
    run(u_.byte_controller() ? 2'000'000 : 100'000);
    std::vector<u8> b;
    if (u_.byte_controller()) {
        for (unsigned retry = 0; retry < 500 && b.size() < length; ++retry) {
            try {
                auto part = u_.take_in(0);
                b.insert(b.end(), part.begin(), part.end());
                if (part.size() < 8)
                    break;
            } catch (const UsbNak&) {
            }
            run(20'000);
        }
    } else
        b = u_.take_in(0);
    run(u_.byte_controller() ? 500'000 : 100'000);
    u_.control_read_status();
    run(u_.byte_controller() ? 500'000 : 100'000);
    u_.finish_read_status();
    return b;
}
void UsbHost::control_write(u8 bm, u8 req, u16 value) {
    u_.setup(bm, req, value, 0, 0);
    run(u_.byte_controller() ? 1'000'000 : 100'000);
    if (bm || req != 5) {
        if (u_.byte_controller()) {
            bool complete = false;
            for (unsigned i = 0; i < 500; ++i) {
                try {
                    u_.control_write_status();
                    complete = true;
                    break;
                } catch (const UsbNak&) {
                    run(20'000);
                }
            }
            if (!complete)
                throw Fault("byte USB control status timeout");
        } else
            u_.control_write_status();
        run(u_.byte_controller() ? 1'000'000 : 100'000);
    }
}
void UsbHost::enumerate(bool start_protocol) {
    if (u_.active_)
        throw Fault("Protocol 7 already active");
    u_.reset_bus();
    run(u_.byte_controller() ? 2'000'000 : 100'000);
    auto dev = control_read(6, 0x100, 18);
    // Validate the protocol-facing interface, not firmware-specific descriptor bytes.
    // SH7355 advertises USB 2.0 while early SH7305 advertises USB 1.1.
    if (dev.size() != 18 || dev[0] != 18 || dev[1] != 1 ||
        (dev[7] != 8 && dev[7] != 16 && dev[7] != 32 && dev[7] != 64) || dev[8] != 0xcf ||
        dev[9] != 7 || dev[10] != 1 || dev[11] != 0x61 || !dev[17])
        throw Fault("unsupported native USB device descriptor");
    control_write(0, 5, 7);
    auto config = control_read(6, 0x200, 64);
    if (config.size() < 9 || config[0] != 9 || config[1] != 2 || config[5] != 1 ||
        (std::size_t(config[2]) | (std::size_t(config[3]) << 8)) != config.size())
        throw Fault("invalid native USB configuration descriptor");
    bool vendor_interface = false, bulk_out = false, bulk_in = false;
    for (std::size_t pos = 9; pos < config.size();) {
        const auto len = config[pos];
        if (len < 2 || len > config.size() - pos)
            throw Fault("invalid native USB descriptor length");
        if (config[pos + 1] == 4) {
            if (len < 9)
                throw Fault("invalid native USB interface descriptor");
            vendor_interface =
                config[pos + 2] == 0 && config[pos + 3] == 0 && config[pos + 5] == 0xff;
        } else if (config[pos + 1] == 5 && vendor_interface) {
            if (len < 7)
                throw Fault("invalid native USB endpoint descriptor");
            if ((config[pos + 3] & 3) == 2 && config[pos + 4] == 64 && !config[pos + 5]) {
                bulk_out |= config[pos + 2] == 1;
                bulk_in |= config[pos + 2] == 0x82;
            }
        }
        pos += len;
    }
    if (!bulk_out || !bulk_in)
        throw Fault("native USB Protocol 7 bulk endpoints missing");
    control_write(0, 9, 1);
    if (u_.state_ != 0x30 ||
        (!u_.byte_controller() &&
         ((u_.pipes_[3].cfg & 0xc01f) != 0x4012 || (u_.pipes_[4].cfg & 0xc01f) != 0x4001 ||
          u_.pipes_[3].maxp != 64 || u_.pipes_[4].maxp != 64)))
        throw Fault("unexpected native USB endpoint mapping");
    control_write(0x41, 1, 0);
    if (start_protocol)
        start();
}
RomCapture UsbHost::capture_rom_native(const std::function<void(std::size_t)>& progress) {
    if (active())
        throw Fault("End the Protocol 7 session before starting native ROM capture");
    send(e98_native_probe, 0);
    return receive_native_rom(
        {}, [&](std::size_t) { return packet(1000); },
        [&] {
            constexpr std::array<u8, 1> ack{E98_NATIVE_ACK};
            send(ack, 0);
        },
        progress);
}
void UsbHost::send(std::span<const u8> b, unsigned delay) {
    while (!b.empty()) {
        auto n = std::min<std::size_t>(64, b.size());
        bool done = false;
        for (unsigned i = 0; i < 200; ++i) {
            try {
                u_.bulk_out(1, b.first(n));
                done = true;
                break;
            } catch (const UsbNak&) {
                run(20000);
            }
        }
        if (!done)
            throw Fault("Protocol 7 OUT timeout");
        b = b.subspan(n);
        if (delay)
            run(delay);
    }
}
std::vector<u8> UsbHost::packet(unsigned poll) {
    const unsigned budget = poll == 1'000'000 ? 900'000'000 : 80'000'000;
    for (unsigned left = 0; left < budget; left += poll) {
        try {
            auto b = u_.take_in(3);
            if (!b.empty())
                return b;
        } catch (const UsbNak&) {
        }
        run(poll);
    }
    throw Fault("Protocol 7 IN timeout");
}
void Protocol7Host::start() {
    if (active())
        throw Fault("Protocol 7 already active");
    send(p7(5, 0));
    expect(6);
    set_active(true);
}
std::vector<u8> Protocol7Host::frame(unsigned poll) {
    auto b = packet(poll);
    auto fill = [&](std::size_t n) {
        while (b.size() < n) {
            auto p = packet(poll);
            b.insert(b.end(), p.begin(), p.end());
            if (b.size() > 1034)
                throw Fault("Protocol 7 frame too long");
        }
    };
    fill(4);
    std::size_t n = 6;
    if (b[3] == '1') {
        fill(8);
        auto d = parsehex(std::span<const u8>(b).subspan(4, 4));
        if (d > 1024)
            throw Fault("Protocol 7 extended frame too long");
        n = 10 + d;
    } else if (b[3] != '0')
        throw Fault("invalid Protocol 7 extended flag");
    fill(n);
    if (b.size() != n)
        throw Fault("Protocol 7 frame length mismatch");
    u8 sum = u8(parsehex(std::span<const u8>(b).last(2)));
    for (std::size_t i = 1; i < n - 2; ++i)
        sum += b[i];
    if (sum)
        throw Fault("Protocol 7 checksum mismatch");
    return b;
}
void Protocol7Host::expect(u8 kind, u8 sub) {
    if (frame() != p7(kind, sub))
        throw Fault("unexpected Protocol 7 acknowledgement");
}
void Protocol7Host::require_active() {
    if (!active())
        throw Fault("Protocol 7 session inactive");
}
void Protocol7Host::mkdir(const std::string& dir) {
    require_active();
    if (!detail::valid_storage_component(dir, 8))
        throw Fault("invalid guest directory");
    try {
        send(storage_cmd(0x40, dir, ""));
        expect(6);
    } catch (...) {
        set_active(false);
        throw;
    }
}
void Protocol7Host::remove_empty_directory(const std::string& dir) {
    require_active();
    const auto raw = decode_storage_component(dir, 8);
    if (!raw)
        throw Fault("invalid guest directory");
    try {
        const auto entries = list();
        if (std::ranges::any_of(entries, [&](const UsbEntry& entry) {
                return entry.directory == dir && !entry.name.empty();
            }))
            throw Fault("Refusing to delete a nonempty directory");
        send(storage_cmd(0x41, *raw, ""));
        expect(6);
    } catch (...) {
        set_active(false);
        throw;
    }
}
void Protocol7Host::remove_file(const std::string& path) {
    require_active();
    const auto parts = catalog_file_path(path);
    if (!parts)
        throw Fault("Invalid guest file path");
    const auto& [dir, name] = *parts;
    try {
        send(storage_cmd(0x46, read_component(dir, 8), read_component(name, 12)));
        expect(6);
    } catch (...) {
        set_active(false);
        throw;
    }
}
void Protocol7Host::send_payload(u8 command, std::span<const u8> data,
                                 const TransferProgress& progress) {
    if (progress)
        progress(0, data.size());
    unsigned count = unsigned((data.size() + 255) / 256);
    for (unsigned i = 0; i < count; ++i) {
        auto prefix = hexnum(count, 4) + hexnum(i + 1, 4);
        Bytes d(prefix.begin(), prefix.end());
        auto chunk = data.subspan(i * 256, std::min<std::size_t>(256, data.size() - i * 256));
        d.insert(d.end(), chunk.begin(), chunk.end());
        send(p7(2, command, d));
        expect(6);
        if (progress)
            progress(std::min<std::size_t>((i + 1) * 256, data.size()), data.size());
    }
}
std::vector<u8> Protocol7Host::receive_payload(u8 command, std::size_t size,
                                               const TransferProgress& progress) {
    send(p7(6, 0));
    Bytes out;
    if (progress)
        progress(0, size);
    u32 total = 0;
    for (u32 seq = 1;; ++seq) {
        auto b = frame();
        type(b, 2, command);
        auto p = decode(b);
        if (p.size() < 9 || p.size() > 264)
            throw Fault("invalid Protocol 7 data length");
        auto count = parsehex(std::span<const u8>(p).first(4)),
             index = parsehex(std::span<const u8>(p).subspan(4, 4));
        if (seq == 1)
            total = count;
        if (!count || count != total || count > size || seq > count || index != seq ||
            out.size() + p.size() - 8 > size)
            throw Fault("invalid Protocol 7 packet sequence");
        out.insert(out.end(), p.begin() + 8, p.end());
        send(p7(6, 0));
        if (progress)
            progress(out.size(), size);
        if (seq == total)
            break;
    }
    if (out.size() != size)
        throw Fault("Protocol 7 total size mismatch");
    expect(3);
    return out;
}
namespace {
std::string main_header(std::string_view folder, std::string_view name, u32 size = 0) {
    if (name.empty() || name.size() > 8 || folder.size() > 8 ||
        (folder != "system" && !folder.starts_with('@')))
        throw Fault("Invalid main memory program");
    return (folder == "system" ? "0001" : "00FE") + hexnum(size, 8) +
           hexnum(u32(folder.size()), 2) + hexnum(u32(name.size()), 2) + "00000000" +
           std::string(folder) + std::string(name);
}
} // namespace
void UsbHost::delete_main_record(std::string_view folder, std::string_view name) {
    require_active();
    const auto header = main_header(folder, name);
    try {
        send(p7(1, 0x26, view(header)));
        expect(6);
    } catch (...) {
        set_active(false);
        throw;
    }
}
void UsbHost::put_main_record(std::string_view folder, std::string_view name,
                              std::span<const u8> data) {
    require_active();
    if (data.empty() || data.size() > 65535)
        throw Fault("Invalid main memory program");
    const auto header = main_header(folder, name, u32(data.size()));
    try {
        // OW=00 requests confirmation for duplicates. Never ACK an overwrite request.
        send(p7(1, 0x25, view(header)));
        expect(6);
        send_payload(0x25, data, {});
        // LINK uses some application records as scratch during the connection.
        // Session checks their exact bytes in live RAM after native EXIT.
        if (folder != "system")
            return;
        send(p7(1, 0x24, view(main_header(folder, name))));
        expect(6);
        send(p7(3, 0));
        const auto response = frame();
        type(response, 1, 0x25);
        if (text(decode(response)) != header ||
            !std::ranges::equal(receive_payload(0x25, data.size(), {}), data))
            throw Fault("Main memory program readback mismatch");
    } catch (...) {
        set_active(false);
        throw;
    }
}
void Protocol7Host::put(const std::string& path, std::span<const u8> data,
                        const TransferProgress& progress) {
    require_active();
    const auto parts = catalog_file_path(path);
    if (!parts)
        throw Fault("Invalid guest file path");
    const auto& [dir, name] = *parts;
    if (data.empty() || data.size() > file_limit)
        throw Fault("invalid Protocol 7 file size");
    try {
        send(storage_cmd(0x45, read_component(dir, 8), read_component(name, 12), u32(data.size()),
                         1));
        expect(6);
        send_payload(0x45, data, progress);
    } catch (...) {
        set_active(false);
        throw;
    }
}
std::vector<u8> Protocol7Host::get(const std::string& path, const TransferProgress& progress) {
    require_active();
    const auto slash = path.find('/');
    const auto dir = slash == std::string::npos ? std::string{} : path.substr(0, slash);
    const auto name = slash == std::string::npos ? path : path.substr(slash + 1);
    const auto raw_dir = read_component(dir, 8);
    const auto raw_name = read_component(name, 12);
    if (raw_name.empty() || (slash != std::string::npos && raw_dir.empty()))
        throw Fault("Invalid guest file path");
    try {
        send(storage_cmd(0x44, raw_dir, raw_name));
        expect(6);
        send(p7(3, 0));
        auto b = frame();
        type(b, 1, 0x45);
        auto p = decode(b);
        auto meta = metadata(p);
        if (meta.directory != dir || meta.name != name || !meta.size || meta.size > file_limit)
            throw Fault("unexpected Protocol 7 file metadata");
        return receive_payload(0x45, meta.size, progress);
    } catch (...) {
        set_active(false);
        throw;
    }
}
std::vector<UsbEntry> Protocol7Host::list() {
    require_active();
    try {
        send(storage_cmd(0x4d, "", ""));
        expect(6);
        send(p7(3, 0));
        std::vector<UsbEntry> result;
        std::set<std::pair<std::string, std::string>> seen;
        for (unsigned i = 0; i < 4096; ++i) {
            auto b = frame();
            if (b == p7(3, 0))
                return result;
            type(b, 1, 0x4e);
            auto entry = metadata(decode(b));
            if (!seen.emplace(entry.directory, entry.name).second)
                throw Fault("duplicate Protocol 7 listing entry");
            result.push_back(std::move(entry));
            send(p7(6, 0));
        }
        throw Fault("Protocol 7 listing exceeds bound");
    } catch (...) {
        set_active(false);
        throw;
    }
}
u32 Protocol7Host::free_bytes() {
    require_active();
    try {
        send(storage_cmd(0x4b, "", ""));
        expect(6);
        send(p7(3, 0));
        auto b = frame();
        type(b, 1, 0x4c);
        auto entry = metadata(decode(b));
        if (!entry.name.empty() || !entry.directory.empty())
            throw Fault("invalid capacity metadata");
        send(p7(6, 0));
        expect(3);
        return entry.size;
    } catch (...) {
        set_active(false);
        throw;
    }
}
void Protocol7Host::optimize_storage() {
    require_active();
    try {
        send(storage_cmd(0x51, "", ""));
        // Native NOR compaction can take tens of model seconds.
        if (frame(1'000'000) != p7(6, 0))
            throw Fault("Unexpected optimization acknowledgement");
    } catch (...) {
        set_active(false);
        throw;
    }
}
std::string Protocol7Host::require_rom_dumper_device() {
    require_active();
    // Protocol 7 device information: hardware ID at 0, flash capacity at 32.
    // Check the reported family and physical capacity, not CPU or OS fingerprints.
    // Ordinary catalog/read/free-space commands must also work before any install.
    send(p7(1, 1));
    auto reply = frame();
    type(reply, 6, 2);
    const auto info = decode(reply);
    if (info.size() != 164)
        throw Fault("Unsupported calculator information");
    const auto id = text(std::span(info).first(8));
    const auto flash = text(std::span(info).subspan(32, 8));
    const bool family = (id.starts_with("Gy362") || id.starts_with("Gy363")) &&
                        std::ranges::all_of(std::string_view(id).substr(5), [](char c) {
                            return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'F');
                        });
    if (!family || flash != "00004096")
        throw Fault("ROM acquisition requires a supported 4 MiB calculator in DataTrans mode");
    return id;
}
std::string Protocol7Host::prepare_rom_dumper(std::span<const u8> addin,
                                              const std::function<void(RomDumperStage)>& observe,
                                              const TransferProgress& progress) {
    require_active();
    const auto report = [&](RomDumperStage stage) {
        if (observe)
            observe(stage);
    };
    report(RomDumperStage::checking);
    const std::array<StorageFile, 1> files{{{"E98DUMP.G1A", {addin.begin(), addin.end()}}}};
    detail::validate_storage_import(files, {}, 128 * 1024);
    const auto hardware_id = require_rom_dumper_device();
    for (const auto& entry : list()) {
        if (!entry.directory.empty() || detail::uppercase_storage_name(entry.name) != files[0].name)
            continue;
        if (entry.name != files[0].name || entry.size != addin.size())
            throw Fault("A different E98DUMP.G1A already exists; remove it manually or use it");
        report(RomDumperStage::verifying);
        if (!std::ranges::equal(get(entry.name, progress), addin))
            throw Fault("A different E98DUMP.G1A already exists; remove it manually or use it");
        return hardware_id;
    }
    if (addin.size() > free_bytes())
        throw Fault("Not enough calculator storage for the dump program");
    report(RomDumperStage::installing);
    put(files[0].name, addin, progress);
    report(RomDumperStage::verifying);
    if (!std::ranges::equal(get(files[0].name, progress), addin))
        throw Fault("Dump program transfer failed");
    return hardware_id;
}
bool Protocol7Host::remove_rom_dumper(std::span<const u8> addin) {
    const std::array<StorageFile, 1> files{{{"E98DUMP.G1A", {addin.begin(), addin.end()}}}};
    detail::validate_storage_import(files, {}, 128 * 1024);
    (void)require_rom_dumper_device();
    for (const auto& entry : list()) {
        if (!entry.directory.empty() || detail::uppercase_storage_name(entry.name) != files[0].name)
            continue;
        if (entry.name != files[0].name || entry.size != addin.size() ||
            !std::ranges::equal(get(entry.name), addin))
            throw Fault("Refusing to delete a different E98DUMP.G1A");
        remove_file(entry.name);
        for (const auto& remaining : list())
            if (remaining.directory.empty() &&
                detail::uppercase_storage_name(remaining.name) == files[0].name)
                throw Fault("Dump program deletion could not be verified");
        return true;
    }
    return false;
}
std::string UsbHost::recovery_protocol() {
    require_active();
    try {
        send(p7(1, 1));
        auto reply = frame();
        type(reply, 6, 2);
        // This Bootcode returns a fixed 164-byte EACK body, including
        // the protocol version at offset 128. Do not print the body.
        if (reply.size() != 174 || reply[3] != '1' ||
            parsehex(std::span<const u8>(reply).subspan(4, 4)) != 164)
            throw Fault("unexpected Bootcode information framing");
        auto version = text(std::span<const u8>(reply).subspan(136, 4));
        if (version != "7.00")
            throw Fault("unsupported Bootcode protocol version");
        send(p7(6, 0));
        run(1'000'000);
        return version;
    } catch (...) {
        set_active(false);
        throw;
    }
}
void Protocol7Host::end() {
    require_active();
    set_active(false);
    send(p7(0x18, 0), 0);
    if (frame(100) != p7(6, 0))
        throw Fault("invalid Protocol 7 termination acknowledgement");
}
namespace {
// An isolated LINK cable endpoint for the emulator. Only the guest OS
// handles the exam data. Reuse the normal Protocol 7 packet and checksum
// validation without booting another copy of the firmware.
class LinkHost final : public Protocol7Host {
  public:
    explicit LinkHost(Machine& guest) : guest_(guest) {}
    void restore() {
        // Native 3-pin LINK starts at 9600 baud with a discovery byte.
        constexpr std::array<u8, 1> discovery{0x10};
        send(discovery, 0);
        if (packet(0) != Bytes{discovery.front()})
            throw Fault("Could not exit examination mode.");
        guest_.run(6'000'000);
        start();
        const std::string rate = "115200", parity = "EVEN", stops = "1";
        const std::string params = "000000000000" + hexnum(u32(rate.size()), 2) +
                                   hexnum(u32(parity.size()), 2) + hexnum(u32(stops.size()), 2) +
                                   "000000" + rate + parity + stops;
        send(p7(1, 2, view(params)), 0);
        expect(6);
        guest_.run(6'000'000);
        if (guest_.serial()->format().baud != 115200)
            throw Fault("Could not exit examination mode.");
        send(p7(5, 1), 0);
        expect(6);
        send(p7(1, 9), 0);
        expect(6);
        send(p7(1, 1), 0);
        const auto info = frame();
        if (info[0] != 6 || info[1] != '0' || info[2] != '2' || decode(info).empty())
            throw Fault("Could not exit examination mode.");
        end();
    }

  private:
    Machine& guest_;
    bool started_ = false;
    bool active() const override {
        return started_;
    }
    void set_active(bool value) override {
        started_ = value;
    }
    void send(std::span<const u8> data, unsigned) override {
        guest_.run(100'000);
        const auto format = guest_.serial()->format();
        std::vector<SerialFrame> frames;
        for (auto byte : data)
            frames.push_back({byte, format});
        guest_.serial_inject_frames(frames);
    }
    Bytes packet(unsigned) override {
        for (unsigned i = 0; i < 500; ++i) {
            guest_.run(100'000);
            if (guest_.serial()->outgoing()) {
                auto data = guest_.serial_drain();
                return data;
            }
        }
        throw Fault("Could not exit examination mode.");
    }
};
} // namespace
void detail::exit_serial_exam(Machine& guest) {
    LinkHost(guest).restore();
}
} // namespace emu98
