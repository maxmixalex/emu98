#include "emu98/automation.hpp"
#include "emu98/session.hpp"
#include "emu98/bfile.hpp"
#include "emu98/rom_capture.hpp"
#include "emu98/disassembly.hpp"
#include "emu98/runtime.hpp"
#include "emu98/host_serial.hpp"
#include "msc_mount.hpp"
#include <algorithm>
#include <cctype>
#include <charconv>
#include <iomanip>
#include <fstream>
#include <iostream>
#include <sstream>
#include <chrono>
#include <filesystem>
#include <limits>
#include <cstdio>
using namespace emu98;
namespace {
std::vector<u8> load(const std::string& path, std::size_t size = gii_sh4a.flash_bytes) {
    std::ifstream f(path, std::ios::binary | std::ios::ate);
    if (!f || f.tellg() != std::streamoff(size))
        throw Fault("invalid full flash file");
    std::vector<u8> v(size);
    f.seekg(0);
    if (!f.read(reinterpret_cast<char*>(v.data()), v.size()))
        throw Fault("ROM read failed");
    return v;
}
std::vector<u8> load_flash(const std::string& path, bool expand = true) {
    std::ifstream f(path, std::ios::binary | std::ios::ate);
    const auto size = f.tellg();
    if (size > 0 && legacy_prefix_size(std::size_t(size))) {
        auto data = load(path, std::size_t(size));
        return expand ? expand_legacy_prefix(data) : std::move(data);
    }
    if (size != std::streamoff(gii_sh4a.flash_bytes) &&
        size != std::streamoff(giii_sh4a_research.flash_bytes) &&
        size != std::streamoff(giii_firmware_bytes) && size != std::streamoff(giii_boot_bytes))
        throw Fault("Expected a full flash image or a recognized firmware prefix");
    return load(path, std::size_t(size));
}
std::vector<u8> load_sd(const std::string& path) {
    std::ifstream f(path, std::ios::binary | std::ios::ate);
    if (!f || f.tellg() < 0 || !SdController::supported_size(std::size_t(f.tellg())))
        throw Fault("Unsupported SDSC image capacity");
    return load(path, std::size_t(f.tellg()));
}
StorageFile storage_file(const std::string& path, std::size_t max_size = native_storage_capacity) {
    std::ifstream f(path, std::ios::binary | std::ios::ate);
    if (!f || f.tellg() <= 0 || f.tellg() > std::streamoff(max_size))
        throw Fault("invalid import size");
    StorageFile entry;
    entry.name = std::filesystem::path(path).filename().string();
    entry.data.resize(std::size_t(f.tellg()));
    f.seekg(0);
    if (!f.read(reinterpret_cast<char*>(entry.data.data()), entry.data.size()))
        throw Fault("import read failed");
    return entry;
}
// Guest FAT paths use forward-slash-separated UTF-8 components, not host paths.
std::vector<std::u16string> sd_path(std::string_view input) {
    if (input.starts_with('/'))
        input.remove_prefix(1);
    std::vector<std::u16string> result;
    while (!input.empty()) {
        const auto split = input.find('/');
        const auto part = input.substr(0, split);
        if (part.empty())
            throw Fault("Invalid empty SD path component");
        result.push_back(
            std::filesystem::path(std::u8string(part.begin(), part.end())).u16string());
        if (split == std::string_view::npos)
            break;
        input.remove_prefix(split + 1);
        if (input.empty())
            throw Fault("Invalid trailing SD path separator");
    }
    if (result.empty())
        throw Fault("SD file path required");
    return result;
}
void offline_sd_edit(int argc, char** argv) {
    if (argc < 5)
        throw Fault("usage: --sd-edit IMAGE import HOST GUEST | mkdir GUEST | rename GUEST NAME | "
                    "delete GUEST");
    const std::string_view op = argv[3];
    SdEditRequest request{};
    if (op == "import" && argc == 6) {
        request.edit = SdEdit::import_file;
        request.path = sd_path(argv[5]);
        std::ifstream input(argv[4], std::ios::binary | std::ios::ate);
        if (!input || input.tellg() < 0 || u64(input.tellg()) > std::numeric_limits<u32>::max())
            throw Fault("SD source file unavailable or larger than FAT maximum file size");
        request.bytes.resize(std::size_t(input.tellg()));
        input.seekg(0);
        if (!input.read(reinterpret_cast<char*>(request.bytes.data()),
                        std::streamsize(request.bytes.size())) ||
            input.peek() != std::char_traits<char>::eof())
            throw Fault("SD source file read failed or changed");
    } else if (op == "mkdir" && argc == 5) {
        request.edit = SdEdit::create_directory;
        request.path = sd_path(argv[4]);
    } else if (op == "delete" && argc == 5) {
        request.edit = SdEdit::remove;
        request.path = sd_path(argv[4]);
    } else if (op == "rename" && argc == 6) {
        request.edit = SdEdit::rename;
        request.path = sd_path(argv[4]);
        auto name = sd_path(argv[5]);
        if (name.size() != 1 || std::string_view(argv[5]).starts_with('/'))
            throw Fault("Rename expects a single new filename");
        request.new_name = std::move(name.front());
    } else {
        throw Fault("Invalid offline SD edit arguments");
    }
    SdController card(FileSdImage::open(argv[2], true));
    edit_sd_files(card, std::span(&request, 1));
    std::cout << "{\"ok\":true}\n";
}
// Exclusive creation is enforced by the file-open mode, not a racy exists check.
void output(const std::string& path, std::span<const u8> data, bool pbm = false) {
    std::FILE* file = nullptr;
#ifdef _MSC_VER
    if (fopen_s(&file, path.c_str(), "wbx") != 0)
        file = nullptr;
#else
    file = std::fopen(path.c_str(), "wbx");
#endif
    if (!file)
        throw Fault("refusing to overwrite existing output or cannot create: " + path);
    bool ok = !pbm || std::fputs("P4\n128 64\n", file) >= 0;
    if (ok && !data.empty())
        ok = std::fwrite(data.data(), 1, data.size(), file) == data.size();
    if (std::fclose(file) != 0)
        ok = false;
    if (!ok)
        throw Fault("output write failed (partial output may remain): " + path);
}
// A monochrome LCD fits in one uncompressed DEFLATE block. PNG grayscale
// and PBM use opposite bit polarities; the device frame is already PBM-ordered.
std::vector<u8> png_frame(std::span<const u8> pixels) {
    if (pixels.size() != 1024)
        throw Fault("Invalid LCD frame size");
    std::vector<u8> image{137, 80, 78, 71, 13, 10, 26, 10};
    const auto number = [](std::vector<u8>& target, u32 value) {
        for (int shift : {24, 16, 8, 0})
            target.push_back(u8(value >> shift));
    };
    const auto chunk = [&](std::string_view name, const std::vector<u8>& data) {
        number(image, u32(data.size()));
        const auto begin = image.size();
        image.insert(image.end(), name.begin(), name.end());
        image.insert(image.end(), data.begin(), data.end());
        u32 crc = 0xffffffffu;
        for (auto b : std::span(image).subspan(begin)) {
            crc ^= b;
            for (int i = 0; i < 8; ++i)
                crc = (crc >> 1) ^ ((crc & 1u) ? 0xedb88320u : 0u);
        }
        number(image, ~crc);
    };
    chunk("IHDR", {0, 0, 0, 128, 0, 0, 0, 64, 1, 0, 0, 0, 0});
    constexpr u16 size = 64 * 17;
    constexpr u16 inverse = 0xffffu - size;
    std::vector<u8> block{
        0x78, 0x01, 1, u8(size & 0xff), u8(size >> 8), u8(inverse & 0xff), u8(inverse >> 8)};
    u32 a = 1, b = 0;
    const auto emit_byte = [&](u8 value) {
        block.push_back(value);
        a = (a + value) % 65521;
        b = (b + a) % 65521;
    };
    for (std::size_t i = 0; i < pixels.size(); ++i) {
        if (!(i % 16))
            emit_byte(0);
        emit_byte(u8(~pixels[i]));
    }
    number(block, (b << 16) | a);
    chunk("IDAT", block);
    chunk("IEND", {});
    return image;
}
void save_frame(const std::string& path, std::span<const u8> pixels, bool default_pbm) {
    auto ext = std::filesystem::path(path).extension().string();
    std::ranges::transform(ext, ext.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    if (ext == ".png")
        output(path, png_frame(pixels));
    else if (ext == ".raw" || ext == ".bin" || ext == ".pbm" || ext.empty())
        output(path, pixels, ext == ".pbm" || (ext.empty() && default_pbm));
    else
        throw Fault("Use .raw, .pbm or .png for LCD captures");
}
// Keep exclusive creation as the default for unattended jobs. An explicit
// replacement is published only after the complete snapshot has been closed.
void save_state_file(const std::string& path, std::span<const u8> bytes, bool replace) {
    if (!replace) {
        output(path, bytes);
        return;
    }
    const std::filesystem::path target(path);
    const auto stage =
        target.parent_path() /
        (".emu98-state-" +
         std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    if (!std::filesystem::create_directory(stage))
        throw Fault("Could not stage snapshot");
    const auto temporary = stage / "state";
    std::error_code ignored;
    try {
        output(temporary.string(), bytes);
        FileSdImage::check_export_target(target);
        std::filesystem::rename(temporary, target);
    } catch (...) {
        std::filesystem::remove(temporary, ignored);
        std::filesystem::remove(stage, ignored);
        throw;
    }
    std::filesystem::remove(stage, ignored);
}
std::vector<u8> load_state(const std::string& path) {
    std::ifstream f(path, std::ios::binary | std::ios::ate);
    if (!f || f.tellg() <= 0 || f.tellg() > std::streamoff(SnapshotCodec::max_bytes))
        throw Fault("invalid snapshot file size");
    std::vector<u8> data(std::size_t(f.tellg()));
    f.seekg(0);
    if (!f.read(reinterpret_cast<char*>(data.data()), std::streamsize(data.size())) ||
        f.peek() != std::char_traits<char>::eof())
        throw Fault("snapshot file read failed");
    return data;
}
u64 num(const std::string& s) {
    std::size_t end;
    auto n = std::stoull(s, &end, 0);
    if (end != s.size() || s.empty() || s.front() == '-')
        throw Fault("invalid unsigned number");
    return n;
}
u32 address(const std::string& s) {
    auto n = num(s);
    if (n > 0xffffffff)
        throw Fault("address overflow");
    return u32(n);
}
std::string json_string(std::string_view s) {
    std::ostringstream o;
    o << '"';
    for (unsigned char c : s) {
        if (c == '"' || c == '\\')
            o << '\\' << char(c);
        else if (c < 32)
            o << "\\u00" << "0123456789abcdef"[c >> 4] << "0123456789abcdef"[c & 15];
        else
            o << char(c);
    }
    o << '"';
    return o.str();
}
void print_fat_entries(std::ostream& out, std::span<const SdDirectoryEntry> entries) {
    out << '[';
    bool first = true;
    for (const auto& entry : entries) {
        if (!first)
            out << ',';
        first = false;
        const auto name = std::filesystem::path(entry.name).u8string();
        out << "{\"name\":" << json_string(std::string(name.begin(), name.end()))
            << ",\"size\":" << entry.size
            << ",\"directory\":" << (entry.directory ? "true" : "false") << ",\"children\":";
        print_fat_entries(out, entry.children);
        out << '}';
    }
    out << ']';
}
std::vector<u8> load_msc_image(const std::string& path) {
    const auto size = std::filesystem::file_size(path);
    if (!size || size % 512 || size > giii_sh4a_research.flash_bytes)
        throw Fault("Invalid captured USB logical disk size");
    return load(path, std::size_t(size));
}
void print_profiles(std::ostream& out) {
    out << "{\"profiles\":[";
    bool first = true;
    for (const auto& profile : machine_profiles()) {
        if (!first)
            out << ',';
        first = false;
        out << "{\"id\":" << json_string(profile.id) << ",\"soc\":" << json_string(profile.soc)
            << ",\"architecture\":"
            << json_string(profile.architecture == CpuArchitecture::sh3 ? "SH3" : "SH4A")
            << ",\"flash_bytes\":" << profile.flash_bytes << ",\"ram_bytes\":" << profile.ram_bytes
            << ",\"model_ips\":" << profile.model_ips
            << ",\"execution_supported\":" << (profile.execution_supported ? "true" : "false")
            << '}';
    }
    out << "]}\n";
}
void print_identity(std::ostream& out, const RomIdentity& identity) {
    const auto checksum = [](RomChecksumStatus status) -> std::string_view {
        switch (status) {
        case RomChecksumStatus::valid:
            return "valid";
        case RomChecksumStatus::mismatch:
            return "mismatch";
        default:
            return "unknown";
        }
    };
    const bool supported = identity.profile_id == giii_sh4a_research.id
                               ? identity.giii_firmware_valid()
                               : find_profile(identity.profile_id).execution_supported;
    out << "{\"profile\":" << json_string(identity.profile_id)
        << ",\"execution_supported\":" << (supported ? "true" : "false")
        << ",\"observed_signature_offset\":" << identity.observed_signature_offset
        << ",\"image_bytes\":" << identity.image_bytes << ",\"sd_slot\":"
        << (identity.sd_slot() ? (*identity.sd_slot() ? "true" : "false") : "null")
        << ",\"sd_known\":" << (identity.sd_known ? "true" : "false")
        << ",\"sd_enabled\":" << (identity.sd_enabled ? "true" : "false")
        << ",\"observed_board_code\":" << json_string(identity.observed_board_code)
        << ",\"boot_date\":" << json_string(identity.boot_date)
        << ",\"sha256\":" << json_string(identity.sha256)
        << ",\"boot_sha256\":" << json_string(identity.boot_sha256)
        << ",\"os_sha256\":" << json_string(identity.os_sha256)
        << ",\"boot_checksum\":" << json_string(checksum(identity.boot_checksum))
        << ",\"os_checksum\":" << json_string(checksum(identity.os_checksum))
        << ",\"reference_bootcode\":" << (identity.reference_bootcode ? "true" : "false")
        << ",\"reference_os\":" << (identity.reference_os ? "true" : "false") << ",\"os_version\":"
        << (identity.os_version.empty() ? "null" : json_string(identity.os_version))
        << ",\"exact_reference\":" << (identity.exact_reference ? "true" : "false") << "}\n";
}
ScriptLimits parse_limits(std::string value) {
    if (std::ranges::count(value, ':') != 3)
        throw Fault("Expected cycles:instructions:memory_bytes:output_bytes");
    std::replace(value.begin(), value.end(), ':', ' ');
    std::istringstream input(value);
    std::string cycles, instructions, memory, output, extra;
    if (!(input >> cycles >> instructions >> memory >> output) || input >> extra)
        throw Fault("Expected cycles:instructions:memory_bytes:output_bytes");
    return {num(cycles), num(instructions), num(memory), num(output)};
}
void write_names(std::ostream& out, std::span<const std::string_view> names) {
    out << "[";
    bool first = true;
    for (const auto name : names) {
        if (!first)
            out << ',';
        first = false;
        out << json_string(name);
    }
    out << "]";
}
void write_layout(std::ostream& out, const DisplayLayout& layout) {
    out << "\"width\":" << layout.width << ",\"height\":" << layout.height
        << ",\"format\":" << json_string(layout.format_name()) << ",\"stride\":" << layout.stride;
}
void write_hex(std::ostream& out, std::span<const u8> bytes) {
    constexpr std::string_view hex = "0123456789abcdef";
    out << '"';
    for (auto byte : bytes)
        out << hex[byte >> 4] << hex[byte & 15];
    out << '"';
}
std::vector<u8> parse_bytes(std::string_view data) {
    if (data.empty() || data.size() > 8192 || data.size() % 2)
        throw Fault("Expected 1..4096 bytes of hexadecimal data");
    std::vector<u8> bytes(data.size() / 2);
    for (auto& byte : bytes) {
        const auto end = data.data() + 2;
        const auto result = std::from_chars(data.data(), end, byte, 16);
        if (result.ec != std::errc{} || result.ptr != end)
            throw Fault("Invalid hexadecimal data");
        data.remove_prefix(2);
    }
    return bytes;
}
ScriptResult lua_file(Session& session, const std::string& path, bool isolated,
                      ScriptLimits limits) {
    if (std::filesystem::path(path).extension() != ".lua")
        throw Fault("Expected a .lua file");
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file || file.tellg() < 0 || file.tellg() > std::streamoff(script_size_limit))
        throw Fault("Cannot read Lua source (maximum 1 MiB)");
    std::string source(std::size_t(file.tellg()), '\0');
    file.seekg(0);
    if (!file.read(source.data(), std::streamsize(source.size())))
        throw Fault("Lua read failed");
    return execute_lua(session, source, isolated, limits);
}
void run_file(Session& session, const std::string& path, bool isolated, ScriptLimits limits) {
    const auto r = lua_file(session, path, isolated, limits);
    std::cout << r.output;
    if (!r.success)
        throw Fault(r.error);
}
void command(Session& session, const std::string& line, std::ostream& out = std::cout,
             AutomationClock* connection = nullptr) {
    auto& m = session.machine();
    std::istringstream in(line);
    std::string cmd, a, b;
    in >> cmd;
    if (cmd.empty() || cmd[0] == '#')
        return;
    if (m.profile.id == giii_sh4a_research.id &&
        (cmd.starts_with("sd-") || cmd.starts_with("usb-")))
        throw Fault("This operation is not qualified for the GIII research runtime");
    if (cmd == "status")
        out << m.status_json() << '\n';
    else if (cmd == "profile") {
        out << "{\"id\":" << json_string(m.profile.id) << ",\"soc\":" << json_string(m.profile.soc)
            << ",\"model_ips\":" << m.profile.model_ips;
        if (m.profile.id == giii_sh4a_research.id)
            out << ",\"research_only\":true,\"board_code\":"
                << json_string(session.baseline_identity().observed_board_code)
                << ",\"port_q_inputs\":" << unsigned(m.profile.port_q_inputs);
        out << "}\n";
    } else if (cmd == "step-cycle")
        session.step_cycle();
    else if (cmd == "wait" || cmd == "step") {
        if (!(in >> a))
            throw Fault("cycle count required");
        Automation::run(session, num(a));
    } else if (cmd == "rom-version") {
        out << json_string(session.baseline_identity().os_version) << '\n';
    } else if (cmd == "device") {
        out << "{\"model\":" << json_string(Automation::model(session))
            << ",\"is_on\":" << (Automation::is_on(session) ? "true" : "false")
            << ",\"series\":" << json_string(Automation::series(session))
            << ",\"architecture\":" << json_string(Automation::architecture(session))
            << ",\"soc\":" << json_string(m.profile.soc) << ",\"frequency\":" << m.profile.model_ips
            << ",\"byte_order\":" << json_string(m.profile.big_endian ? "big" : "little")
            << ",\"registers\":";
        write_names(out, Automation::registers(session));
        out << ",\"keys\":";
        write_names(out, Automation::keys(session));
        out << ",\"screen\":{";
        write_layout(out, m.profile.display);
        out << "}}\n";
    } else if (cmd == "screen-capture") {
        const auto frame = Automation::capture(session);
        out << '{';
        write_layout(out, frame.layout);
        out << ",\"hex\":";
        write_hex(out, frame.data);
        out << "}\n";
    } else if (cmd == "tap" || cmd == "press" || cmd == "release" || cmd == "has-key" ||
               cmd == "tap-cycles" || cmd == "tap-sync") {
        if (!(in >> a))
            throw Fault("key required");
        if (cmd == "tap-sync")
            Automation::tap(session, a);
        else if (cmd == "has-key")
            out << (Automation::has_key(session, a) ? "true" : "false") << "\n";
        else if (cmd == "tap-cycles")
            out << Automation::tap_cycles(session, a) << "\n";
        else
            Automation::key(session, a, cmd);
    } else if (cmd == "wait-ns" || cmd == "hold-ns") {
        if (!(in >> a))
            throw Fault("Missing duration in nanoseconds");
        std::vector<std::string> keys;
        while (in >> b)
            keys.push_back(b);
        if (keys.empty() != (cmd == "wait-ns"))
            throw Fault("Use wait-ns NS or hold-ns NS KEY [KEY ...]");
        AutomationClock local;
        Automation::hold(session, keys, Duration(num(a)), connection ? *connection : local);
    } else if (cmd == "lua") {
        if (!(in >> a) || (a != "current" && a != "isolated"))
            throw Fault("Select current or isolated");
        const auto limits = in >> b ? parse_limits(b) : ScriptLimits{};
        const auto r = lua_file(session, "script.lua", a == "isolated", limits);
        out << "{\"success\":" << (r.success ? "true" : "false")
            << ",\"output\":" << json_string(r.output) << ",\"error\":" << json_string(r.error)
            << ",\"line\":" << r.line << "}";
    } else if (cmd == "register") {
        if (!(in >> a))
            throw Fault("Missing register");
        out << Automation::reg(session, a) << '\n';
    } else if (cmd == "screen-hash")
        out << json_string(Automation::screen_hash(session)) << '\n';
    else if (cmd == "pixel") {
        if (!(in >> a >> b))
            throw Fault("Missing coordinates");
        out << Automation::pixel(session, address(a), address(b)) << '\n';
    } else if (cmd == "read" || cmd == "write") {
        if (!(in >> a >> b))
            throw Fault("Missing address or width");
        if (cmd == "read")
            out << Automation::read(session, address(a), address(b)) << '\n';
        else {
            std::string value;
            if (!(in >> value))
                throw Fault("Missing value");
            Automation::write(session, address(a), address(b), address(value));
        }
    } else if (cmd == "exit-exam") {
        session.exit_examination_mode();
        return;
    } else if (cmd == "release-all")
        Automation::key(session, "", "release-all");
    else if (cmd == "frame" || cmd == "shot") {
        if (!(in >> a))
            throw Fault("output path required");
        save_frame(a, m.visible_lcd(), cmd == "shot");
    } else if (cmd == "flash-save") {
        if (!(in >> a))
            throw Fault("output path required");
        output(a, m.flash_image());
    } else if (cmd == "sd-save") {
        if (!(in >> std::quoted(a)) || !m.sd() || !m.sd()->present() || m.sd()->busy())
            throw Fault("SD export requires a path and an idle inserted card");
        if (m.sd()->file_backed())
            m.sd()->export_file_image(a);
        else if (const auto* sparse = m.sd()->sparse_image())
            sparse->save_raw(a);
        else
            output(a, m.sd()->image());
        m.mark_sd_saved();
    } else if (cmd == "sd-flush") {
        if (!m.sd() || !m.sd()->file_backed())
            throw Fault("SD flush requires a directly attached image; export copies with sd-save");
        m.mark_sd_saved();
    } else if (cmd == "sd-eject") {
        if (m.sd() && !m.sd()->file_backed() && m.sd()->modified())
            throw Fault("Export the modified SD copy before ejecting it");
        session.configure_sd({}, false);
    } else if (cmd == "sd-insert" || cmd == "sd-insert-ro") {
        std::string path;
        if (!(in >> std::quoted(path)) || path.empty() || (in >> a))
            throw Fault("SD insertion requires one (optionally quoted) image path");
        if (m.sd() && !m.sd()->file_backed() && m.sd()->modified())
            throw Fault("Export the modified SD copy before replacing it");
        session.configure_file_sd(FileSdImage::open(path, cmd == "sd-insert"));
    } else if (cmd == "snapshot-save" || cmd == "snapshot-replace" || cmd == "snapshot-load") {
        std::string path;
        if (!std::getline(in >> std::ws, path) || path.empty())
            throw Fault("snapshot path required");
        if (!path.empty() && path.back() == '\r')
            path.pop_back();
        if (path.empty())
            throw Fault("snapshot path required");
        if (cmd != "snapshot-load")
            save_state_file(path, session.save_snapshot(), cmd == "snapshot-replace");
        else {
            session.load_snapshot(load_state(path));
            if (connection)
                *connection = {};
        }
    } else if (cmd == "snapshot-base") {
        out << "{\"baseline_sha256\":" << json_string(session.baseline_digest()) << "}\n";
    } else if (cmd == "peek") {
        if (!(in >> a >> b))
            throw Fault("address and width required");
        auto w = num(b);
        if (w != 1 && w != 2 && w != 4)
            throw Fault("invalid width");
        out << "{\"value\":" << m.peek(address(a), unsigned(w)) << "}\n";
    } else if (cmd == "memory-read") {
        if (!(in >> a >> b))
            throw Fault("address and byte count required");
        const auto count = num(b);
        if (count == 0 || count > 4096)
            throw Fault("memory-read count out of range");
        const auto bytes = Automation::read_bytes(session, address(a), std::size_t(count));
        out << "{\"hex\":";
        write_hex(out, bytes);
        out << "}\n";
    } else if (cmd == "memory-write") {
        if (!(in >> a >> b))
            throw Fault("Missing address or hexadecimal bytes");
        Automation::write_bytes(session, address(a), parse_bytes(b));
    } else if (cmd == "disassemble") {
        if (!(in >> a >> b))
            throw Fault("address and instruction count required");
        const auto count = num(b);
        if (count == 0 || count > 256)
            throw Fault("disassembly count out of range");
        const auto rows = inspect_disassembly(m, address(a), unsigned(count));
        out << "{\"rows\":[";
        bool first = true;
        for (const auto& row : rows) {
            if (!first)
                out << ',';
            first = false;
            out << "{\"address\":" << row.address << ",\"opcode\":" << row.opcode
                << ",\"text\":" << json_string(row.text)
                << ",\"pc\":" << (row.pc ? "true" : "false")
                << ",\"breakpoint\":" << (row.breakpoint ? "true" : "false") << '}';
        }
        out << "]}\n";
    } else if (cmd == "break-list") {
        out << "{\"addresses\":[";
        bool first = true;
        for (auto bp : m.breakpoints()) {
            if (!first)
                out << ',';
            first = false;
            out << bp;
        }
        out << "]}\n";
    } else if (cmd == "break-if-add") {
        if (!(in >> a))
            throw Fault("Conditional breakpoint address required");
        std::getline(in >> std::ws, b);
        m.add_conditional_breakpoint(address(a), b);
    } else if (cmd == "break-if-remove") {
        if (!(in >> a) || (in >> b))
            throw Fault("Exactly one conditional breakpoint address required");
        m.remove_conditional_breakpoint(address(a));
    } else if (cmd == "break-if-clear") {
        if (in >> a)
            throw Fault("Unexpected argument");
        m.clear_conditional_breakpoints();
    } else if (cmd == "break-if-list") {
        if (in >> a)
            throw Fault("Unexpected argument");
        out << "{\"conditions\":[";
        bool first = true;
        for (const auto& point : m.conditional_breakpoints()) {
            if (!first)
                out << ',';
            first = false;
            out << "{\"address\":" << point.address
                << ",\"expression\":" << json_string(describe_breakpoint_condition(point)) << '}';
        }
        out << "]}\n";
    } else if (cmd == "freeze-set") {
        std::string extra;
        if (!(in >> a >> b) || (in >> extra))
            throw Fault("freeze-set requires TARGET VALUE");
        m.debug_set_freeze(a, address(b));
    } else if (cmd == "freeze-remove") {
        if (!(in >> a) || (in >> b) || num(a) >= m.debug_freezes().size())
            throw Fault("Invalid freeze index");
        m.debug_remove_freeze(std::size_t(num(a)));
    } else if (cmd == "freeze-clear") {
        if (in >> a)
            throw Fault("Unexpected argument");
        m.debug_clear_freezes();
    } else if (cmd == "freeze-list") {
        if (in >> a)
            throw Fault("Unexpected argument");
        out << "{\"freezes\":[";
        bool first = true;
        for (const auto& point : m.debug_freezes()) {
            if (!first)
                out << ',';
            first = false;
            out << "{\"target\":" << json_string(point.target) << ",\"value\":" << point.value
                << '}';
        }
        out << "]}\n";
    } else if (cmd == "port-list") {
        if (in >> a)
            throw Fault("Unexpected argument");
        out << "{\"ports\":[";
        bool first = true;
        for (const auto& port : m.debug_editable_ports()) {
            if (!first)
                out << ',';
            first = false;
            out << "{\"name\":" << json_string(port.name) << ",\"address\":" << port.address
                << ",\"width\":" << port.width << ",\"value\":" << port.value;
            if (port.pins)
                out << ",\"pins\":" << *port.pins;
            out << '}';
        }
        out << "]}\n";
    } else if (cmd == "port-write") {
        std::string value, extra;
        if (!(in >> a >> b >> value) || (in >> extra) || num(b) > 4)
            throw Fault("port-write requires ADDRESS WIDTH VALUE");
        m.debug_write_port(address(a), unsigned(num(b)), address(value));
    } else if (cmd == "call-stack-capture") {
        if (!(in >> a) || (a != "on" && a != "off") || (in >> b))
            throw Fault("call-stack-capture requires on or off");
        m.configure_call_stack(a == "on");
    } else if (cmd == "call-stack-clear") {
        if (in >> a)
            throw Fault("Unexpected argument");
        m.clear_call_stack();
    } else if (cmd == "call-stack-list") {
        if (in >> a)
            throw Fault("Unexpected argument");
        const auto stack = m.inspect_call_stack();
        out << "{\"enabled\":" << (stack.enabled ? "true" : "false")
            << ",\"discontinuities\":" << stack.discontinuities << ",\"dropped\":" << stack.dropped
            << ",\"frames\":[";
        bool first = true;
        for (const auto& frame : stack.frames) {
            if (!first)
                out << ',';
            first = false;
            out << "{\"site\":" << frame.site << ",\"target\":" << frame.target
                << ",\"return_pc\":" << frame.return_pc << ",\"sp\":" << frame.sp << ",\"kind\":"
                << json_string(frame.kind == CallFrameKind::call        ? "call"
                               : frame.kind == CallFrameKind::interrupt ? "interrupt"
                                                                        : "exception")
                << '}';
        }
        out << "]}\n";
    } else if (cmd == "basic-programs") {
        if (in >> a)
            throw Fault("Unexpected argument");
        out << "{\"programs\":[";
        bool first = true;
        for (const auto& program : m.debug_basic_programs()) {
            if (!first)
                out << ',';
            first = false;
            out << "{\"name\":" << json_string(program.name)
                << ",\"digest\":" << json_string(program.digest)
                << ",\"address\":" << program.address << ",\"bytes\":" << program.bytes
                << ",\"statements\":[";
            bool first_statement = true;
            for (const auto& statement : program.statements) {
                if (!first_statement)
                    out << ',';
                first_statement = false;
                out << "{\"offset\":" << statement.offset << ",\"line\":" << statement.line
                    << ",\"text\":" << json_string(statement.text)
                    << ",\"breakable\":" << (statement.breakable ? "true" : "false") << '}';
            }
            out << "]}";
        }
        out << "]}\n";
    } else if (cmd == "basic-debug-state") {
        if (in >> a)
            throw Fault("Unexpected argument");
        const auto state = m.debug_basic_inspection();
        out << "{\"enabled\":" << (state.enabled ? "true" : "false")
            << ",\"next\":" << (state.next ? "true" : "false")
            << ",\"step\":" << json_string(basic_step_name(state.step))
            << ",\"lifecycle_supported\":" << (state.lifecycle_supported ? "true" : "false")
            << ",\"completion\":";
        if (state.completion) {
            const auto& c = *state.completion;
            out << "{\"reason\":" << json_string(basic_end_reason_name(c.reason))
                << ",\"program\":" << json_string(c.program) << ",\"return_code\":" << c.return_code
                << ",\"error_code\":";
            if (c.error_code)
                out << *c.error_code;
            else
                out << "null";
            out << ",\"last\":{\"program\":" << json_string(c.last.program)
                << ",\"offset\":" << c.last.offset << ",\"line\":" << c.last.line
                << ",\"end\":" << (c.last.end ? "true" : "false") << "}}";
        } else
            out << "null";
        out << ",\"location\":";
        if (state.location) {
            const auto& loc = *state.location;
            out << "{\"program\":" << json_string(loc.program) << ",\"offset\":" << loc.offset
                << ",\"line\":" << loc.line << ",\"end\":" << (loc.end ? "true" : "false") << '}';
        } else
            out << "null";
        out << ",\"pending_statement\":";
        if (state.pending_statement) {
            const auto& loc = *state.pending_statement;
            out << "{\"program\":" << json_string(loc.program) << ",\"offset\":" << loc.offset
                << ",\"line\":" << loc.line << ",\"end\":" << (loc.end ? "true" : "false") << '}';
        } else
            out << "null";
        out << ",\"frames\":[";
        bool first_frame = true;
        for (const auto& frame : state.frames) {
            if (!first_frame)
                out << ',';
            first_frame = false;
            out << "{\"program\":" << json_string(frame.program) << ",\"offset\":" << frame.offset
                << ",\"line\":" << frame.line << '}';
        }
        out << "],\"breakpoints\":[";
        bool first = true;
        for (const auto& point : state.breakpoints) {
            if (!first)
                out << ',';
            first = false;
            out << "{\"program\":" << json_string(point.program)
                << ",\"digest\":" << json_string(point.digest) << ",\"offset\":" << point.offset
                << '}';
        }
        out << "]}\n";
    } else if (cmd == "basic-break-add" || cmd == "basic-break-remove") {
        std::string extra;
        if (!(in >> std::quoted(a) >> b) || (in >> extra) || a.empty() || a.size() > 24 ||
            num(b) > 0xffffffffu)
            throw Fault("Expected BASIC program name and statement byte offset");
        if (cmd == "basic-break-add")
            m.debug_basic_break(a, u32(num(b)));
        else
            m.debug_basic_remove(a, u32(num(b)));
    } else if (cmd == "basic-debug-enable" || cmd == "basic-debug-disable" ||
               cmd == "basic-break-clear" || cmd == "basic-next" || cmd == "basic-resume" ||
               cmd == "basic-step-over" || cmd == "basic-step-out") {
        if (in >> a)
            throw Fault("Unexpected argument");
        if (cmd == "basic-debug-enable")
            m.debug_basic_enable();
        else if (cmd == "basic-debug-disable")
            m.debug_basic_disable();
        else if (cmd == "basic-break-clear")
            m.debug_basic_clear();
        else if (cmd == "basic-step-over")
            m.debug_basic_step(BasicStep::over);
        else if (cmd == "basic-step-out")
            m.debug_basic_step(BasicStep::out);
        else
            m.debug_basic_resume(cmd == "basic-next");
    } else if (cmd == "basic-strings") {
        if (in >> a)
            throw Fault("Unexpected argument");
        out << "{\"strings\":[";
        bool first = true;
        for (const auto& entry : m.debug_basic_strings()) {
            if (!first)
                out << ',';
            first = false;
            out << "{\"number\":" << entry.number << ",\"bytes\":" << entry.bytes
                << ",\"value\":" << json_string(entry.value)
                << ",\"hex\":" << json_string(entry.hex) << '}';
        }
        out << "]}\n";
    } else if (cmd == "basic-string-edit") {
        std::string value, extra;
        if (!(in >> a >> std::quoted(b) >> std::quoted(value)) || (in >> extra) || num(a) < 1 ||
            num(a) > 20)
            throw Fault("Expected string number, current hex and replacement text");
        m.debug_basic_string_edit(u32(num(a)), b, value);
    } else if (cmd == "basic-arrays" || cmd == "basic-array-read") {
        const auto info = [&](const BasicArrayInfo& entry) {
            out << "{\"id\":" << json_string(entry.id) << ",\"list_file\":" << entry.list_file
                << ",\"rows\":" << entry.rows << ",\"columns\":" << entry.columns
                << ",\"complex_storage\":" << (entry.complex_storage ? "true" : "false");
        };
        if (cmd == "basic-arrays") {
            if (in >> a)
                throw Fault("Unexpected argument");
            out << "{\"arrays\":[";
            bool first = true;
            for (const auto& entry : m.debug_basic_arrays()) {
                if (!first)
                    out << ',';
                first = false;
                info(entry);
                out << '}';
            }
            out << "]}\n";
        } else {
            if (!(in >> a) || (in >> b))
                throw Fault("basic-array-read requires ID");
            const auto data = m.debug_basic_array(a);
            info(data.info);
            out << ",\"cells\":[";
            bool first = true;
            for (const auto& cell : data.cells) {
                if (!first)
                    out << ',';
                first = false;
                out << "{\"real\":" << (cell.real ? json_string(*cell.real) : "null")
                    << ",\"imaginary\":" << (cell.imaginary ? json_string(*cell.imaginary) : "null")
                    << '}';
            }
            out << "]}\n";
        }
    } else if (cmd == "basic-array-edit") {
        std::string row, column, real, imaginary, extra;
        if (!(in >> a >> row >> column >> real))
            throw Fault("basic-array-edit requires ID ROW COLUMN REAL [IMAGINARY]");
        const bool complex = bool(in >> imaginary);
        if (in >> extra)
            throw Fault("Unexpected argument");
        const auto r = num(row), c = num(column);
        if (!r || r > 999 || !c || c > 255)
            throw Fault("Array indices are 1-based and must be in range");
        m.debug_basic_array_edit(a, u32(r), u32(c), real,
                                 complex ? std::optional<std::string_view>(imaginary)
                                         : std::nullopt);
    } else if (cmd == "basic-scalars") {
        if (in >> a)
            throw Fault("Unexpected argument");
        out << "{\"variables\":[";
        bool first = true;
        for (const auto& var : inspect_basic_scalars(m)) {
            if (!first)
                out << ',';
            first = false;
            out << "{\"name\":" << json_string(std::string(1, var.name))
                << ",\"address\":" << var.address
                << ",\"initialized\":" << (var.initialized ? "true" : "false")
                << ",\"value\":" << (var.value ? json_string(*var.value) : "null");
            if (var.complex)
                out << ",\"complex\":{\"real\":" << json_string(var.complex->real)
                    << ",\"imaginary\":" << json_string(var.complex->imaginary) << '}';
            out << '}';
        }
        out << "]}\n";
    } else if (cmd == "basic-scalar-edit") {
        std::string extra;
        if (!(in >> a >> b) || a.size() != 1 || (in >> extra))
            throw Fault("basic-scalar-edit requires NAME DECIMAL");
        edit_basic_scalar(m, a.front(), b);
    } else if (cmd == "basic-complex-edit") {
        std::string imaginary, extra;
        if (!(in >> a >> b >> imaginary) || a.size() != 1 || (in >> extra))
            throw Fault("basic-complex-edit requires NAME REAL IMAGINARY");
        edit_basic_complex(m, a.front(), b, imaginary);
    } else if (cmd == "watch-add") {
        std::string mode, extra;
        if (!(in >> a >> b >> mode) || (in >> extra))
            throw Fault("watch-add requires HEX_ADDRESS LENGTH read|write|access");
        const auto length = num(b);
        if (length > 0xffffffffu)
            throw Fault("Invalid watchpoint size");
        const auto access = mode == "read"     ? WatchAccess::read
                            : mode == "write"  ? WatchAccess::write
                            : mode == "access" ? WatchAccess::access
                                               : WatchAccess{};
        m.add_watchpoint({address(a), u32(length), access});
    } else if (cmd == "watch-remove") {
        std::string extra;
        if (!(in >> a) || (in >> extra))
            throw Fault("watch-remove requires a zero-based index");
        const auto index = num(a);
        if (index >= m.watchpoints().size())
            throw Fault("Invalid watchpoint index");
        m.remove_watchpoint(std::size_t(index));
    } else if (cmd == "watch-clear") {
        m.clear_watchpoints();
    } else if (cmd == "watch-resume") {
        m.clear_watchpoint_hit();
    } else if (cmd == "watch-list") {
        out << "{\"watchpoints\":[";
        bool first = true;
        for (const auto& point : m.watchpoints()) {
            if (!first)
                out << ',';
            first = false;
            out << "{\"address\":" << point.address << ",\"size\":" << point.size << ",\"access\":"
                << json_string(point.access == WatchAccess::read    ? "read"
                               : point.access == WatchAccess::write ? "write"
                                                                    : "access")
                << '}';
        }
        out << "]}\n";
    } else if (cmd == "main-list") {
        if (in >> a)
            throw Fault("Unexpected argument");
        const auto files = session.main_memory_files();
        out << "{\"entries\":[";
        bool first = true;
        for (const auto& file : files) {
            if (!first)
                out << ',';
            first = false;
            const auto path = main_memory_path(file);
            out << "{\"directory\":" << json_string(path.category)
                << ",\"name\":" << json_string(path.name) << ",\"size\":" << file.data.size()
                << '}';
        }
        out << "]}\n";
    } else if (cmd == "main-export") {
        std::string destination, extra;
        if (!(in >> std::quoted(a) >> std::quoted(b) >> std::quoted(destination)) || b.empty() ||
            destination.empty() || (in >> extra))
            throw Fault("Expected main memory category, file name and output path");
        const auto files = session.main_memory_files();
        const MainMemoryPath path{a, b};
        const StorageFile* match = nullptr;
        for (const auto& file : files) {
            if (main_memory_path(file) != path)
                continue;
            if (match)
                throw Fault("Ambiguous main memory path");
            match = &file;
        }
        if (!match)
            throw Fault("Main memory file not found");
        output(destination, match->data);
    } else if (cmd == "storage-list") {
        const auto catalog = session.storage_catalog();
        out << "{\"free_bytes\":" << catalog.free_bytes;
        if (catalog.capacity_bytes)
            out << ",\"capacity_bytes\":" << *catalog.capacity_bytes;
        out << ",\"entries\":[";
        bool first = true;
        for (const auto& entry : catalog.entries) {
            if (!first)
                out << ',';
            first = false;
            out << "{\"directory\":" << json_string(entry.directory)
                << ",\"name\":" << json_string(entry.name) << ",\"size\":" << entry.size << '}';
        }
        out << "]}\n";
    } else if (cmd == "storage-export") {
        if (!(in >> std::quoted(a) >> std::quoted(b)) || a.empty() || b.empty())
            throw Fault("Expected guest path and quoted output path");
        std::string extra;
        if (in >> extra)
            throw Fault("Unexpected export argument");
        output(b, session.export_storage(a));
    } else if (cmd == "storage-import" || cmd == "main-import") {
        std::vector<StorageFile> files;
        auto conflict = ProgramConflict::reject;
        while (in >> std::ws && !in.eof()) {
            const bool option = cmd == "main-import" && files.empty() &&
                                conflict == ProgramConflict::reject && in.peek() == '-';
            if (!(in >> std::quoted(a)) || a.empty())
                throw Fault("Expected a quoted input path");
            if (option && (a == "--skip" || a == "--replace")) {
                conflict = a == "--skip" ? ProgramConflict::skip : ProgramConflict::replace;
                continue;
            }
            const auto limit = cmd == "main-import"        ? std::numeric_limits<u32>::max()
                               : m.uses_usb_mass_storage() ? Session::export_byte_limit
                                                           : native_storage_capacity;
            files.push_back(storage_file(a, limit));
        }
        if (cmd == "main-import")
            session.import_main_programs(files, {}, conflict);
        else
            session.import_storage(files);
    } else if (cmd == "break-add" || cmd == "break-remove") {
        if (!(in >> a))
            throw Fault("address required");
        if (cmd == "break-add")
            m.add_breakpoint(address(a));
        else
            m.remove_breakpoint(address(a));
    } else if (cmd == "break") {
        if (!(in >> a))
            throw Fault("address required");
        m.set_breakpoint(address(a));
    } else if (cmd == "clear-break")
        m.clear_breakpoint();
    else if (cmd == "gpio-keys")
        m.enable_gpio_keys();
    else if (cmd == "audit-boot-fetches")
        m.audit_boot_fetches();
    else if (cmd == "serial-enable")
        m.enable_serial();
    else if (cmd == "serial-disconnect")
        m.serial_disconnect();
    else if (cmd == "serial-rx") {
        if (!(in >> a) || a.empty() || a.size() % 2 || a.size() > 8192 || (in >> b))
            throw Fault("serial-rx requires 1..4096 hex bytes");
        const auto digit = [](char ch) -> unsigned {
            if (ch >= '0' && ch <= '9')
                return unsigned(ch - '0');
            if (ch >= 'A' && ch <= 'F')
                return unsigned(ch - 'A' + 10);
            if (ch >= 'a' && ch <= 'f')
                return unsigned(ch - 'a' + 10);
            throw Fault("Invalid serial hex byte");
        };
        std::vector<u8> bytes;
        bytes.reserve(a.size() / 2);
        for (std::size_t i = 0; i < a.size(); i += 2)
            bytes.push_back(u8((digit(a[i]) << 4) | digit(a[i + 1])));
        m.serial_inject(bytes);
    } else if (cmd == "serial-tx") {
        constexpr char digits[] = "0123456789abcdef";
        const auto bytes = m.serial_drain();
        out << "{\"hex\":\"";
        for (const auto byte : bytes)
            out << digits[byte >> 4] << digits[byte & 15];
        out << "\"}\n";
    } else if (cmd == "serial-status") {
        const auto* serial = m.serial();
        if (!serial)
            throw Fault("Experimental SCIF not enabled");
        out << "{\"connected\":" << (serial->connected() ? "true" : "false")
            << ",\"baud\":" << serial->baud() << ",\"mode\":" << serial->mode()
            << ",\"control\":" << serial->control() << ",\"incoming\":" << serial->incoming()
            << ",\"outgoing\":" << serial->outgoing() << "}\n";
    } else if (cmd == "usb-enable")
        m.enable_usb();
    else if (cmd == "usb-connect") {
        if (!(in >> a) || (a != "on" && a != "off"))
            throw Fault("expected usb-connect on|off");
        m.usb_connect(a == "on");
    } else if (cmd == "usb-enumerate")
        m.usb_host().enumerate();
    else if (cmd == "usb-recovery-info")
        out << "{\"protocol\":" << json_string(m.usb_host().recovery_protocol()) << "}\n";
    else if (cmd == "usb-end")
        m.usb_host().end();
    else if (cmd == "usb-free")
        out << "{\"free_bytes\":" << m.usb_host().free_bytes() << "}\n";
    else if (cmd == "usb-list") {
        auto entries = m.usb_host().list();
        out << "{\"entries\":[";
        bool first = true;
        for (auto& e : entries) {
            if (!first)
                out << ',';
            first = false;
            out << "{\"directory\":" << json_string(e.directory)
                << ",\"name\":" << json_string(e.name) << ",\"size\":" << e.size << '}';
        }
        out << "]}\n";
    } else if (cmd == "usb-mkdir") {
        if (!(in >> a))
            throw Fault("guest directory required");
        m.usb_host().mkdir(a);
    } else if (cmd == "usb-put") {
        if (!(in >> a >> b))
            throw Fault("guest path and host input required");
        m.usb_host().put(a, storage_file(b, native_storage_capacity).data);
    } else if (cmd == "usb-get") {
        if (!(in >> a >> b))
            throw Fault("guest path and host output required");
        if (std::filesystem::exists(b))
            throw Fault("refusing to overwrite output");
        output(b, m.usb_host().get(a));
    } else if (cmd == "cold-restart") {
        std::optional<CutOutcome> cut;
        if (in >> a) {
            if (a == "unchanged")
                cut = CutOutcome::unchanged;
            else if (a == "partial")
                cut = CutOutcome::partial;
            else if (a == "complete")
                cut = CutOutcome::complete;
            else
                throw Fault("invalid cut outcome");
        }
        session.restart(cut);
        if (connection)
            *connection = {};
    } else
        throw Fault("unknown command: " + cmd);
}
// Deliberately separate from the stable single-machine transport and Agent API.
Session serial_endpoint(const std::string& path, bool timed) {
    const auto image = load_flash(path);
    if (matches_profile(image, giii_sh4a_research)) {
        if (!timed)
            throw Fault("GIII serial endpoints require timed NOR");
        return Session(Machine::open_giii_research(image));
    }
    return Session(
        Machine::open_image(image, has_sh3_boot_layout(image),
                            timed ? std::optional<NorProfile>(NorProfile{}) : std::nullopt));
}
void serial_pair_session(const std::string& left_path, const std::string& right_path,
                         bool timed = true) {
    SessionRuntime left(serial_endpoint(left_path, timed)),
        right(serial_endpoint(right_path, timed));
    auto cable = std::make_unique<SerialRuntimeLink>(left, right);
    std::optional<SerialPairClock> unplugged_clock;

    constexpr std::array<std::string_view, 14> allowed{
        "basic-scalars", "tap",          "press",          "release",       "release-all",
        "status",        "profile",      "serial-status",  "frame",         "shot",
        "flash-save",    "storage-list", "storage-export", "basic-programs"};
    std::string line;
    while (std::getline(std::cin, line)) {
        if (line.size() > 8192)
            throw Fault("Serial pair transport line too long");
        std::istringstream in(line);
        std::string side, cmd, rest;
        if (!(in >> side) || side.starts_with('#'))
            continue;
        if (side == "connect" || side == "disconnect") {
            std::string extra;
            if (in >> extra)
                throw Fault("Serial pair cable command takes no arguments");
            if (side == "connect" && !cable) {
                cable = std::make_unique<SerialRuntimeLink>(left, right);
                unplugged_clock.reset();
            } else if (side == "disconnect" && cable) {
                cable.reset();
                const auto l = left.observation(), r = right.observation();
                unplugged_clock.emplace(l.profile.model_ips, r.profile.model_ips, l.cpu.cycles,
                                        r.cpu.cycles);
            }
        } else if (side == "wait") {
            std::string count, extra;
            if (!(in >> count) || (in >> extra))
                throw Fault("Serial pair wait requires one cycle count");
            const auto cycles = num(count);
            if (cycles > 50'000'000)
                throw Fault("Serial pair wait exceeds cycle budget");
            SerialPairStats stats;
            if (cable) {
                stats = cable->advance(cycles);
            } else {
                const auto target = unplugged_clock->advance(cycles);
                const auto advance_to = [](Session& session, u64 cycle) {
                    const auto now = session.machine().cpu.cycles;
                    if (now < cycle)
                        session.run(cycle - now);
                };
                left.call([&](Session& session) { advance_to(session, target.left); });
                right.call([&](Session& session) { advance_to(session, target.right); });
            }
            std::cout << "{\"left_to_right\":" << stats.left_to_right
                      << ",\"right_to_left\":" << stats.right_to_left
                      << ",\"left_dropped\":" << stats.left_dropped
                      << ",\"right_dropped\":" << stats.right_dropped << "}\n";
        } else {
            if ((side != "left" && side != "right") || !(in >> cmd) ||
                std::ranges::find(allowed, cmd) == allowed.end())
                throw Fault("Unsupported serial pair command");
            std::getline(in, rest);
            auto& endpoint_runtime = side == "left" ? left : right;
            endpoint_runtime.call([&](Session& session) { command(session, cmd + rest); });
        }
        std::cout.flush();
    }
    const auto status = [](Session& session) { return session.machine().status_json(); };
    std::cout << "{\"left\":" << left.call(status) << ",\"right\":" << right.call(status) << "}\n";
}
// Physical I/O is intentionally separate from deterministic transports and agents.
void serial_host_session(const std::string& rom, bool timed) {
    using namespace std::chrono_literals;
    auto session = serial_endpoint(rom, timed);
    std::unique_ptr<HostSerialLink> link;
    bool accelerate = false;

    constexpr std::array<std::string_view, 12> allowed{
        "tap",           "press", "release", "release-all", "status",       "profile",
        "serial-status", "frame", "shot",    "flash-save",  "storage-list", "storage-export"};
    std::string line;
    while (std::getline(std::cin, line)) {
        if (line.size() > 8192)
            throw Fault("Physical serial transport line too long");
        std::istringstream in(line);
        std::string cmd, argument, extra;
        if (!(in >> cmd) || cmd.starts_with('#'))
            continue;
        if (cmd == "connect-port") {
            if (link || !(in >> std::quoted(argument)) || argument.empty() || (in >> extra))
                throw Fault("connect-port requires an unplugged session and a port path");
            link = std::make_unique<HostSerialLink>(session.machine(), argument);
        } else if (cmd == "auto-accelerate") {
            if (!(in >> argument) || (argument != "on" && argument != "off") || (in >> extra))
                throw Fault("auto-accelerate requires on or off");
            accelerate = argument == "on";
        } else if (cmd == "disconnect-port") {
            if (in >> extra)
                throw Fault("disconnect-port takes no arguments");
            link.reset();
        } else if (cmd == "host-status") {
            if (in >> extra)
                throw Fault("host-status takes no arguments");
            if (link) {
                const auto format = link->format();
                const auto stats = link->stats();
                const auto parity = format.parity == SerialParity::even  ? "even"
                                    : format.parity == SerialParity::odd ? "odd"
                                                                         : "none";
                std::cout << "{\"connected\":true,\"baud\":" << format.baud
                          << ",\"data_bits\":" << format.data_bits
                          << ",\"stop_bits\":" << format.stop_bits
                          << ",\"parity\":" << json_string(parity) << ",\"sent\":" << stats.sent
                          << ",\"received\":" << stats.received << ",\"dropped\":" << stats.dropped
                          << "}\n";
            } else {
                std::cout << "{\"connected\":false}\n";
            }
        } else if (cmd == "wait-ms") {
            if (!(in >> argument) || (in >> extra))
                throw Fault("wait-ms requires a millisecond count");
            const auto duration = num(argument);
            if (!duration || duration > 60'000)
                throw Fault("wait-ms requires 1..60000 milliseconds");
            const auto ips = session.machine().profile.model_ips;
            auto next = std::chrono::steady_clock::now();
            for (u64 tick = 0; tick < duration; ++tick) {
                if (link)
                    link->pump();
                session.run(link ? link->execution_budget(ips / 1000, accelerate) : ips / 1000);
                if (link)
                    link->pump();
                next += 1ms;
                const auto now = std::chrono::steady_clock::now();
                if (next + 10ms < now)
                    next = now; // Bound catch-up after a slow host operation.
                std::this_thread::sleep_until(next);
            }
        } else if (cmd == "wait" && !link) {
            if (!(in >> argument) || (in >> extra) || num(argument) > 50'000'000)
                throw Fault("Unplugged wait requires a bounded cycle count");
            session.run(num(argument));
        } else if (std::ranges::find(allowed, cmd) != allowed.end() &&
                   !(link &&
                     (cmd == "flash-save" || cmd == "storage-list" || cmd == "storage-export"))) {
            command(session, line);
        } else {
            throw Fault("Unsupported physical serial command or disconnect required");
        }
        std::cout.flush();
    }
    link.reset();
    std::cout << session.machine().status_json() << '\n';
}
// Private child transport for the versioned JSON Lines agent adapter. Each bounded
// line produces exactly one JSON object. No implicit final status at EOF.
void agent_session(Session& session) {
    AutomationClock automation_clock;
    constexpr auto commands = std::to_array<std::string_view>({
        "status",
        "device",
        "rom-version",
        "tap-sync",
        "screen-capture",
        "tap-cycles",
        "has-key",
        "memory-write",
        "wait-ns",
        "hold-ns",
        "lua",
        "register",
        "screen-hash",
        "pixel",
        "read",
        "write",
        "profile",
        "snapshot-base",
        "wait",
        "step-cycle",
        "tap",
        "press",
        "release",
        "release-all",
        "peek",
        "memory-read",
        "disassemble",
        "break",
        "break-add",
        "break-remove",
        "break-list",
        "clear-break",
        "break-if-add",
        "break-if-remove",
        "break-if-clear",
        "break-if-list",
        "frame",
        "shot",
        "flash-save",
        "snapshot-save",
        "snapshot-replace",
        "snapshot-load",
        "sd-insert",
        "sd-insert-ro",
        "sd-eject",
        "sd-flush",
        "sd-save",
        "cold-restart",
        "storage-import",
        "main-import",
        "main-list",
        "main-export",
        "watch-list",
        "watch-add",
        "watch-remove",
        "watch-clear",
        "watch-resume",
        "storage-list",
        "storage-export",
        "call-stack-capture",
        "call-stack-clear",
        "call-stack-list",
        "basic-programs",
        "basic-debug-state",
        "basic-debug-enable",
        "basic-debug-disable",
        "basic-break-add",
        "basic-break-remove",
        "basic-break-clear",
        "basic-next",
        "basic-step-over",
        "basic-step-out",
        "basic-resume",
        "basic-strings",
        "basic-string-edit",
        "basic-arrays",
        "basic-array-read",
        "basic-array-edit",
        "basic-scalars",
        "basic-scalar-edit",
        "basic-complex-edit",
        "freeze-set",
        "freeze-remove",
        "freeze-clear",
        "freeze-list",
        "port-list",
        "port-write",
        "capabilities",
        "quit",
    });
    constexpr std::array<std::string_view, 20> observational{
        "status",           "profile",        "snapshot-base",     "peek",
        "memory-read",      "disassemble",    "break-list",        "storage-list",
        "call-stack-list",  "basic-scalars",  "break-if-list",     "freeze-list",
        "port-list",        "basic-programs", "basic-debug-state", "basic-arrays",
        "basic-array-read", "basic-strings",  "watch-list",        "main-list"};
    bool faulted = false;
    for (;;) {
        std::string line;
        bool oversized = false;
        for (int c; (c = std::cin.get()) != EOF && c != '\n';) {
            if (line.size() < 16384)
                line.push_back(char(c));
            else
                oversized = true;
        }
        if (std::cin.eof() && line.empty() && !oversized)
            return;
        std::istringstream input(line);
        std::string cmd;
        input >> cmd;
        bool running_guest = false;
        try {
            if (oversized || line.find('\0') != std::string::npos || cmd.empty() ||
                std::ranges::find(commands, cmd) == commands.end())
                throw Fault("Invalid or unsupported agent command");
            if (cmd == "quit") {
                std::cout << "{\"ok\":true,\"result\":null}\n" << std::flush;
                return;
            }
            if (faulted && cmd != "cold-restart" && cmd != "snapshot-load" &&
                cmd != "capabilities" &&
                std::ranges::find(observational, cmd) == observational.end())
                throw Fault("Guest execution fault; restore a state or cold-restart first");
            if (cmd == "wait") {
                std::string count, extra;
                if (!(input >> count) || num(count) > 50'000'000 || (input >> extra))
                    throw Fault("Agent run budget must be 0..50000000 model cycles");
            }
            std::ostringstream result;
            if (cmd == "capabilities") {
                result << "{\"transport\":1,\"max_cycles\":50000000,\"watchpoints\":true";
                if (session.machine().profile.id == giii_sh4a_research.id)
                    result << ",\"research_giii\":true,\"storage\":true,\"sd\":false,"
                              "\"basic_debugger\":true";
                if (session.machine().profile.architecture == CpuArchitecture::sh4a &&
                    session.machine().board != BoardVariant::fd10_pro)
                    result << ",\"main_programs\":true,\"main_files\":true";
                result << '}';
            } else {
                running_guest = cmd == "wait" || cmd == "step-cycle";
                command(session, line, result, &automation_clock);
            }
            if (cmd == "cold-restart" || cmd == "snapshot-load")
                faulted = false;
            auto value = result.str();
            while (!value.empty() && (value.back() == '\n' || value.back() == '\r'))
                value.pop_back();
            std::cout << "{\"ok\":true,\"result\":" << (value.empty() ? "null" : value) << "}\n";
        } catch (const std::exception& e) {
            faulted = faulted || running_guest;
            std::cout << "{\"ok\":false,\"error\":" << json_string(e.what())
                      << ",\"faulted\":" << (faulted ? "true" : "false") << "}\n";
        }
        std::cout.flush();
        if (!std::cin)
            return;
    }
}
} // namespace
int main(int argc, char** argv) {
    try {
        if (argc == 2 && std::string_view(argv[1]) == "--version") {
            std::cout << "Emu98 " EMU98_VERSION "\n";
            return 0;
        }
        if (argc == 3 && std::string_view(argv[1]) == "--msc-list") {
            const auto image = load_msc_image(argv[2]);
            const auto catalog = inspect_fat_image(image);
            std::ostringstream out;
            out << "{\"capacity_bytes\":" << catalog.usage.capacity_bytes
                << ",\"free_bytes\":" << catalog.usage.free_bytes << ",\"entries\":";
            print_fat_entries(out, catalog.entries);
            out << "}\n";
            std::cout << out.str();
            return 0;
        }
        if (argc == 5 && std::string_view(argv[1]) == "--msc-get") {
            const auto image = load_msc_image(argv[2]);
            output(argv[4], read_fat_image_file(image, sd_path(argv[3])));
            return 0;
        }
        if (argc == 4 && std::string_view(argv[1]) == "--create-sd-image") {
            const auto mib = num(argv[2]);
            if (!mib || mib > 32768)
                throw Fault("Unsupported SD capacity");
            FileSdImage::create(argv[3], mib * 1024 * 1024);
            return 0;
        }
        if (argc == 4 && std::string_view(argv[1]) == "--convert-sd-image") {
            FileSdImage::convert(argv[2], argv[3]);
            return 0;
        }
        if (argc == 3 && std::string_view(argv[1]) == "--sd-image-info") {
            const auto image = FileSdImage::open(argv[2], false);
            std::cout << "{\"format\":\""
                      << (image->format() == SdImageFormat::Raw ? "raw" : "fixed-vhd")
                      << "\",\"capacity_bytes\":" << image->size() << "}\n";
            return 0;
        }
        if (argc == 4 && std::string_view(argv[1]) == "--unpack-rom") {
            const auto size = std::filesystem::file_size(argv[2]);
            if (size != gii_sh4a.flash_bytes && size != gii_sh4a.flash_bytes + capture_overhead)
                throw Fault("Expected a complete raw or framed ROM capture");
            const auto capture = decode_rom_capture(load(argv[2], std::size_t(size)));
            output(argv[3], capture.image);
            print_identity(std::cout, identify_rom(capture.image));
            return 0;
        }
        if (argc == 3 && std::string_view(argv[1]) == "--bfile-inspect") {
            const auto abi = inspect_bfile_abi(load(argv[2]));
            std::cout << "{\"dispatcher\":" << abi.dispatcher << ",\"table\":" << abi.table
                      << ",\"verified_firmware\":" << (abi.verified_firmware ? "true" : "false")
                      << ",\"targets\":{";
            bool first = true;
            for (const auto& [id, target] : abi.targets) {
                if (!first)
                    std::cout << ',';
                first = false;
                std::cout << '"' << id << "\":" << target;
            }
            std::cout << "}}\n";
            return 0;
        }
        if (argc >= 2 && std::string_view(argv[1]) == "--sd-edit") {
            offline_sd_edit(argc, argv);
            return 0;
        }
        if (argc == 2 && std::string_view(argv[1]) == "--profiles") {
            print_profiles(std::cout);
            return 0;
        }
        if (argc == 4 && std::string_view(argv[1]) == "--create-giii-image") {
            const auto image = Machine::create_giii_image(load_flash(argv[2]));
            output(argv[3], image);
            return 0;
        }
        if (argc == 3 && std::string_view(argv[1]) == "--identify") {
            print_identity(std::cout, identify_rom(load_flash(argv[2], false)));
            return 0;
        }
        if (argc >= 2 && std::string_view(argv[1]) == "--serial-pair") {
            if ((argc != 5 && argc != 6) || std::string_view(argv[4]) != "--stdio" ||
                (argc == 6 && std::string_view(argv[5]) != "--nor-compat"))
                throw Fault("usage: emu98-cli --serial-pair LEFT RIGHT --stdio [--nor-compat]");
            serial_pair_session(argv[2], argv[3], argc == 5);
            return 0;
        }
        if (argc >= 2 && std::string_view(argv[1]) == "--serial-host") {
            if ((argc != 4 && argc != 5) || std::string_view(argv[3]) != "--stdio" ||
                (argc == 5 && std::string_view(argv[4]) != "--nor-compat"))
                throw Fault("usage: emu98-cli --serial-host ROM --stdio [--nor-compat]");
            serial_host_session(argv[2], argc == 4);
            return 0;
        }
        if (argc < 2 || std::string_view(argv[1]) == "--help") {
            std::cerr
                << "usage: emu98-cli ROM [--cycles N] [--lua-limits "
                   "CYCLES:INSTRUCTIONS:MEMORY_BYTES:OUTPUT_BYTES] [--lua FILE.lua [--isolated]] "
                   "[--frame FILE] "
                   "[--strict-mmio] [--recovery] [--nor-timed] [--nor-program-cycles N] "
                   "[--nor-erase-cycles N] [--sd IMAGE|--sd-rw IMAGE|--sd-file IMAGE|--sd-file-ro "
                   "IMAGE|--sd-new|--sd-create-mib N|--sd-empty] "
                   "[--import FILE ...] "
                   "[--import-bfile] [--large-addin] [--model ID] [--agent-session]\n"
                   "Also: --version | --profiles | --identify ROM | --bfile-inspect ROM\n"
                   "Virtual GIII unit: --create-giii-image PREFIX NEW.bin\n"
                   "GIII: [--research-giii] ROM [--virtual-unit] [--port-q BITS] "
                   "[--cycles N|--key KEY|--frame FILE|--restart|--save-state FILE|"
                   "--load-state FILE|--msc-read FILE|--msc-import HOST GUEST|--msc-export GUEST "
                   "HOST|"
                   "--msc-mount [FILE.vhd]|--msc-mount-manual [FILE.vhd]|--lua FILE.lua "
                   "[--isolated]]...\n"
                   "Captured USB disk: --msc-list IMAGE | --msc-get IMAGE GUEST OUTPUT\n"
                   "GIII also supports --agent-session as the sole operation. "
                   "Explicit board options: --research-graph35e2, --research-fx9750giii or "
                   "--research-fx9860giii.\n"
                   "ROM capture: --unpack-rom CAPTURE OUTPUT\n"
                   "SD creation: --create-sd-image MIB OUTPUT.img (portable RAW; .vhd optional)\n"
                   "Offline SD: --sd-image-info IMAGE | --convert-sd-image INPUT OUTPUT\n"
                   "Offline SD files: --sd-edit IMAGE import HOST GUEST | mkdir GUEST | rename "
                   "GUEST NAME | delete GUEST\n"
                   "SD transport: sd-insert PATH | sd-insert-ro PATH | sd-eject | sd-flush\n"
                   "Experimental: --serial-pair LEFT RIGHT --stdio [--nor-compat]\n"
                   "Physical serial: --serial-host ROM --stdio [--nor-compat]\n"
                   "Main memory transport: main-list | main-import [--skip|--replace] FILE ... | "
                   "main-export CATEGORY "
                   "NAME OUTPUT\n"
                   "Watchpoints: watch-add ADDRESS LENGTH read|write|access | watch-list | "
                   "watch-remove INDEX | watch-clear | watch-resume\n"
                   "Automation: device | rom-version | tap-sync KEY | press KEY | release KEY | "
                   "wait-ns NS | "
                   "hold-ns NS KEY ... | screen-capture | memory-read ADDRESS COUNT | "
                   "memory-write ADDRESS HEX\n"
                   "Snapshots: snapshot-save PATH | snapshot-replace PATH | snapshot-load PATH | "
                   "snapshot-base\n"
                   "SCIF transport: serial-enable | serial-disconnect | serial-rx HEX | "
                   "serial-tx | serial-status\n";
            return argc < 2 ? 2 : 0;
        }
        const std::string_view option = argv[1];
        const bool explicit_giii = option == "--research-graph35e2" ||
                                   option == "--research-fx9750giii" ||
                                   option == "--research-fx9860giii" || option == "--research-giii";
        if (explicit_giii && argc < 3)
            throw Fault("Missing GIII firmware image");
        ScriptLimits script_limits;
        AutomationClock automation_clock;
        const auto baseline = load_flash(argv[explicit_giii ? 2 : 1]);
        if (explicit_giii || matches_profile(baseline, giii_sh4a_research)) {
            using Board = Machine::GiiiResearchBoard;
            std::optional<Board> board;
            if (option == "--research-fx9750giii")
                board = Board::fx9750giii;
            else if (option == "--research-fx9860giii")
                board = Board::fx9860giii;
            else if (option == "--research-graph35e2")
                board = Board::graph35e2;
            int first = explicit_giii ? 3 : 2;
            std::optional<u8> port_q;
            bool virtual_unit = false;
            while (first < argc) {
                const std::string_view flag = argv[first];
                if (flag == "--virtual-unit" && !virtual_unit) {
                    virtual_unit = true;
                    ++first;
                    continue;
                }
                if (flag == "--model") {
                    if (++first >= argc || std::string_view(argv[first++]) != giii_sh4a_research.id)
                        throw Fault("Expected the matching GIII model");
                    continue;
                }
                if (flag != "--port-q" || port_q)
                    break;
                if (++first >= argc)
                    throw Fault("Missing GIII port Q reading");
                const std::string_view bits = argv[first++];
                if (bits.size() != 3 || bits.find_first_not_of("01") != std::string_view::npos)
                    throw Fault("Expected three binary digits Q2 Q1 Q0");
                port_q = u8(4 * (bits[0] - '0') + 2 * (bits[1] - '0') + (bits[2] - '0'));
            }
            const auto unit =
                virtual_unit ? Machine::create_giii_image(baseline) : std::vector<u8>{};
            Session session(
                Machine::open_giii_research(virtual_unit ? unit : baseline, board, port_q));
            if (argc == first + 1 && std::string_view(argv[first]) == "--agent-session") {
                agent_session(session);
                return 0;
            }
            const bool isolated =
                std::find(argv + first, argv + argc, std::string_view("--isolated")) != argv + argc;
            for (int i = first; i < argc; ++i) {
                const std::string_view op = argv[i];
                if (op == "--isolated")
                    continue;
                if (op == "--stdio") {
                    std::string line;
                    while (std::getline(std::cin, line)) {
                        command(session, line, std::cout, &automation_clock);
                        std::cout.flush();
                    }
                    continue;
                }
                if (op == "--restart") {
                    session.restart();
                    continue;
                }
                if (op == "--msc-mount" || op == "--msc-mount-manual") {
                    const auto staging =
                        i + 1 < argc && !std::string_view(argv[i + 1]).starts_with("--")
                            ? std::filesystem::path(argv[++i])
                            : std::filesystem::path{};
                    mount_msc_storage(session, staging, op == "--msc-mount-manual",
                                      argv[explicit_giii ? 2 : 1]);
                    continue;
                }
                if (++i == argc)
                    throw Fault("Missing GIII research argument");
                if (op == "--cycles") {
                    const auto cycles = num(argv[i]);
                    if (cycles > 500'000'000)
                        throw Fault("GIII research cycle budget exceeds 500 million");
                    session.run(cycles);
                } else if (op == "--key") {
                    session.machine().key(argv[i], "tap");
                } else if (op == "--frame") {
                    save_frame(argv[i], session.machine().visible_lcd(), true);
                } else if (op == "--save-state" || op == "--replace-state") {
                    save_state_file(argv[i], session.save_snapshot(), op == "--replace-state");
                } else if (op == "--load-state") {
                    session.load_snapshot(load_state(argv[i]));
                } else if (op == "--msc-read") {
                    output(argv[i], session.read_giii_usb_volume());
                } else if (op == "--msc-export") {
                    if (i + 1 >= argc)
                        throw Fault("GIII export requires GUEST HOST");
                    const auto bytes =
                        read_fat_image_file(session.read_giii_usb_volume(), sd_path(argv[i]));
                    output(argv[++i], bytes);
                } else if (op == "--msc-import") {
                    const auto size = std::filesystem::file_size(argv[i]);
                    if (size > giii_sh4a_research.flash_bytes || i + 1 >= argc)
                        throw Fault("GIII import requires HOST GUEST");
                    auto bytes = load(argv[i], std::size_t(size));
                    const SdEditRequest request{
                        SdEdit::import_file, sd_path(argv[++i]), {}, std::move(bytes), {}};
                    session.edit_giii_usb_storage(std::span(&request, 1));

                } else if (op == "--lua-limits") {
                    script_limits = parse_limits(argv[i]);
                } else if (op == "--lua") {
                    run_file(session, argv[i], isolated, script_limits);
                } else
                    throw Fault("Unknown GIII research option");
            }
            std::cout << session.machine().status_json() << '\n';
            return 0;
        }
        std::string script, frame, sd_path, model;
        bool sd_empty = false, sd_writable = false, sd_new = false, agent = false;
        bool sd_file = false, isolated = false, transport = false;
        std::vector<StorageFile> imports;
        u64 cycles = 0, sd_create_mib = 0;
        bool strict = false, recovery = false, bfile = false;
        std::optional<NorProfile> nor;
        for (int i = 2; i < argc; ++i) {
            std::string a = argv[i];
            if (a == "--stdio")
                transport = true;
            else if (a == "--isolated")
                isolated = true;
            else if (a == "--agent-session")
                agent = true;
            else if (a == "--strict-mmio")
                strict = true;
            else if (a == "--recovery")
                recovery = true;
            else if (a == "--import-bfile")
                bfile = true;
            else if (a == "--large-addin")
                continue; // Accepted for compatibility. The host always uses the volume capacity.
            else if (a == "--sd-new")
                sd_new = true;
            else if (a == "--sd-empty")
                sd_empty = true;
            else if (a == "--nor-timed") {
                if (!nor)
                    nor.emplace();
            } else {
                if (i + 1 == argc)
                    throw Fault("missing argument: " + a);
                std::string v = argv[++i];
                if (a == "--model")
                    model = v;
                else if (a == "--cycles")
                    cycles = num(v);
                else if (a == "--lua-limits")
                    script_limits = parse_limits(v);
                else if (a == "--lua")
                    script = v;
                else if (a == "--frame")
                    frame = v;
                else if (a == "--sd-create-mib") {
                    sd_create_mib = num(v);
                    if (!sd_create_mib || sd_create_mib > 32768)
                        throw Fault("Unsupported SD capacity");
                } else if (a == "--sd" || a == "--sd-rw" || a == "--sd-file" ||
                           a == "--sd-file-ro") {
                    if (!sd_path.empty())
                        throw Fault("choose one SD option");
                    sd_path = v;
                    sd_writable = a == "--sd-rw" || a == "--sd-file";
                    sd_file = a == "--sd-file" || a == "--sd-file-ro";
                } else if (a == "--import")
                    imports.push_back(storage_file(v, native_storage_capacity));
                else if (a == "--nor-program-cycles") {
                    if (!nor)
                        nor.emplace();
                    nor->program_cycles = num(v);
                } else if (a == "--nor-erase-cycles") {
                    if (!nor)
                        nor.emplace();
                    nor->erase_cycles = num(v);
                } else
                    throw Fault("unknown option: " + a);
            }
        }
        if ((isolated && script.empty()) || (transport && !script.empty()))
            throw Fault("Choose one scripting mode");
        if (agent && (transport || !script.empty() || !frame.empty() || cycles != 0))
            throw Fault("Agent mode cannot combine transport, initial cycles or frame output");
        if (baseline.size() == giii_sh4a_research.flash_bytes || model == giii_sh4a_research.id)
            throw Fault("GIII image: use --identify ROM to inspect it or --research-giii ROM to "
                        "start a supported board");
        auto image = baseline;
        if (recovery && !imports.empty())
            throw Fault("recovery cannot stage OS files");
        if (bfile && (imports.empty() || agent || recovery))
            throw Fault("--import-bfile requires offline --import, not agent or recovery mode");
        if (!imports.empty()) {
            if (has_sh3_boot_layout(image)) {
                Session staging(Machine::open_image(image, strict, nor, model));
                staging.run(25'000'000);
                staging.import_storage(imports);
                const auto staged = staging.machine().flash_image();
                image.assign(staged.begin(), staged.end());
            } else {
                image = bfile
                            ? Machine::stage_files_bfile(image, imports, nor.value_or(NorProfile{}))
                            : Machine::stage_files(image, imports, nor.value_or(NorProfile{}));
            }
        }
        if (int(sd_empty) + int(sd_new) + int(sd_create_mib != 0) + int(!sd_path.empty()) > 1)
            throw Fault("choose SD image or no card");
        auto m = recovery ? Machine::open_recovery(image, strict, nor.value_or(NorProfile{}))
                          : Machine::open_image(image, strict, nor, model);
        if (sd_empty)
            m->attach_sd({});
        else if (sd_new)
            m->attach_sd(make_sd_image(), true);
        else if (sd_create_mib) {
            const u64 size = sd_create_mib * 1024 * 1024;
            if (SparseSdImage::supported_size(size))
                m->attach_sparse_sd(SparseSdImage::formatted(size), true);
            else
                m->attach_sd(make_sd_image(std::size_t(size)), true);
        } else if (sd_file) {
            m->configure_file_sd(FileSdImage::open(sd_path, sd_writable));
        } else if (!sd_path.empty()) {
            const auto size = std::filesystem::file_size(sd_path);
            if (SparseSdImage::supported_size(size))
                m->attach_sparse_sd(SparseSdImage::load_raw(sd_path), sd_writable);
            else
                m->attach_sd(load_sd(sd_path), sd_writable);
        }
        Session session(std::move(m), baseline);
        if (agent) {
            agent_session(session);
            if (const auto* sd = session.machine().sd())
                sd->flush_media();
            return 0;
        }
        try {
            auto start = std::chrono::steady_clock::now();
            session.run(cycles);
            if (!script.empty())
                run_file(session, script, isolated, script_limits);
            if (transport) {
                std::string line;
                while (std::getline(std::cin, line)) {
                    command(session, line, std::cout, &automation_clock);
                    std::cout.flush();
                }
            }
            if (const auto* sd = session.machine().sd())
                sd->flush_media();
            if (!frame.empty())
                save_frame(frame, session.machine().visible_lcd(), false);
            std::cout << session.machine().status_json() << '\n';
            std::cerr << "elapsed_ms="
                      << std::chrono::duration_cast<std::chrono::milliseconds>(
                             std::chrono::steady_clock::now() - start)
                             .count()
                      << '\n';
            return 0;
        } catch (const std::exception& e) {
            std::cerr << "{\"fault\":" << json_string(e.what())
                      << ",\"state\":" << session.machine().status_json() << "}\n";
            return 1;
        }
    } catch (const std::exception& e) {
        std::cerr << "{\"error\":" << json_string(e.what()) << "}\n";
        return 2;
    }
}
