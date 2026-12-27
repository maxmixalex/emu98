#include "emu98/session.hpp"
#include "emu98/bfile.hpp"
#include "emu98/rom_capture.hpp"
#include "emu98/disassembly.hpp"
#include "emu98/runtime.hpp"
#include "emu98/host_serial.hpp"
#include "msc_mount.hpp"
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
    if (size != std::streamoff(gii_sh4a.flash_bytes) && size != std::streamoff(cg10.flash_bytes) &&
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
StorageFile storage_file(const std::string& path, std::size_t max_size = 128 * 1024) {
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
void output_cg_frame(const std::string& path, const Machine& machine) {
    const auto* display = machine.color_display();
    if (!display)
        throw Fault("CG display required");
    const std::string header =
        "P6\n" + std::to_string(R61524::width) + " " + std::to_string(R61524::height) + "\n255\n";
    std::vector<u8> data(header.begin(), header.end());
    data.reserve(data.size() + display->pixels().size() * 3);
    for (const auto pixel : display->pixels()) {
        const u16 p = display->display_enabled() ? pixel : 0;
        const auto r = (p >> 11) & 31u, g = (p >> 5) & 63u, b = p & 31u;
        data.push_back(u8((r << 3) | (r >> 2)));
        data.push_back(u8((g << 2) | (g >> 4)));
        data.push_back(u8((b << 3) | (b >> 2)));
    }
    output(path, data);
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
            o << '?';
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
    out << "],\"cg_research_profiles\":[";
    first = true;
    for (const auto& profile : cg_research_profiles()) {
        if (!first)
            out << ',';
        first = false;
        out << "{\"id\":" << json_string(profile.id) << ",\"soc\":" << json_string(profile.soc)
            << ",\"product_name\":" << json_string(profile.product_name)
            << ",\"architecture\":\"SH4A\",\"flash_bytes\":" << profile.flash_bytes
            << ",\"ram_bytes\":" << profile.ram_bytes << ",\"model_ips\":" << profile.model_ips
            << ",\"lcd_width\":" << R61524::width << ",\"lcd_height\":" << R61524::height << '}';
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
void command(Session& session, const std::string& line, std::ostream& out = std::cout) {
    auto& m = session.machine();
    std::istringstream in(line);
    std::string cmd, a, b;
    in >> cmd;
    if (cmd.empty() || cmd[0] == '#')
        return;
    if (m.profile.color_lcd) {
        constexpr std::string_view supported[] = {"status",
                                                  "profile",
                                                  "snapshot-base",
                                                  "wait",
                                                  "step",
                                                  "step-cycle",
                                                  "tap",
                                                  "down",
                                                  "up",
                                                  "release-all",
                                                  "frame",
                                                  "shot",
                                                  "flash-save",
                                                  "snapshot-save",
                                                  "snapshot-load",
                                                  "cold-restart",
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
                                                  "freeze-set",
                                                  "freeze-remove",
                                                  "freeze-clear",
                                                  "freeze-list",
                                                  "port-list",
                                                  "port-write",
                                                  "call-stack-capture",
                                                  "call-stack-clear",
                                                  "call-stack-list",
                                                  "storage-list",
                                                  "storage-import",
                                                  "storage-export",
                                                  "storage-delete",
                                                  "storage-rename",
                                                  "msc-read",
                                                  "usb-connect",
                                                  "basic-scalars",
                                                  "basic-scalar-edit",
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
                                                  "basic-resume"};
        if (std::ranges::find(supported, cmd) == std::end(supported))
            throw Fault("Unsupported CG command: " + cmd);
    }
    if (m.profile.id == giii_sh4a_research.id &&
        (cmd.starts_with("sd-") || cmd.starts_with("usb-")))
        throw Fault("This operation is not qualified for the GIII research runtime");
    if (cmd == "status")
        out << m.status_json() << '\n';
    else if (cmd == "profile") {
        out << "{\"id\":" << json_string(m.profile.id) << ",\"soc\":" << json_string(m.profile.soc)
            << ",\"model_ips\":" << m.profile.model_ips;
        if (m.profile.color_lcd)
            out << ",\"lcd_width\":" << R61524::width << ",\"lcd_height\":" << R61524::height
                << ",\"lcd_format\":\"rgb888\"";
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
        m.run(num(a));
    } else if (cmd == "tap" || cmd == "down" || cmd == "up") {
        if (!(in >> a))
            throw Fault("key required");
        m.key(a, cmd);
    } else if (cmd == "exit-exam") {
        session.exit_examination_mode();
        return;
    } else if (cmd == "release-all")
        m.key("", "release-all");
    else if (cmd == "frame" || cmd == "shot") {
        if (!(in >> a))
            throw Fault("output path required");
        if (m.color_display())
            output_cg_frame(a, m);
        else
            output(a, m.visible_lcd(), cmd == "shot");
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
    } else if (cmd == "snapshot-save" || cmd == "snapshot-load") {
        std::string path;
        if (!std::getline(in >> std::ws, path) || path.empty())
            throw Fault("snapshot path required");
        if (!path.empty() && path.back() == '\r')
            path.pop_back();
        if (path.empty())
            throw Fault("snapshot path required");
        if (cmd == "snapshot-save")
            output(path, session.save_snapshot());
        else
            session.load_snapshot(load_state(path));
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
        const auto bytes = session.read_array(address(a), std::size_t(count));
        constexpr std::string_view hex = "0123456789abcdef";
        out << "{\"hex\":\"";
        for (auto byte : bytes)
            out << hex[byte >> 4] << hex[byte & 15];
        out << "\"}\n";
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
    } else if (cmd == "msc-read") {
        std::string extra;
        if (!(in >> std::quoted(a)) || a.empty() || (in >> extra))
            throw Fault("Expected a quoted output path for the USB volume");
        output(a, session.read_cg_usb_volume());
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
        while (in >> std::ws && !in.eof()) {
            if (files.size() == 16 || !(in >> std::quoted(a)) || a.empty())
                throw Fault("Expected 1..16 quoted input paths");
            const auto limit = m.uses_usb_mass_storage() || is_cg100_family(m.profile.id)
                                   ? Session::export_byte_limit
                               : m.profile.color_lcd ? 2u * 1024 * 1024
                                                     : 128u * 1024;
            files.push_back(storage_file(a, limit));
        }
        if (cmd == "main-import")
            session.import_main_programs(files);
        else
            session.import_storage(files);
    } else if (cmd == "storage-delete" || cmd == "storage-rename") {
        std::vector<std::string> paths;
        while (in >> std::ws && !in.eof()) {
            if (!(in >> std::quoted(a)) || a.empty())
                throw Fault("Invalid storage edit path");
            if (paths.size() == Session::export_file_limit)
                throw Fault("Too many storage edit paths");
            paths.push_back(a);
        }
        session.edit_storage(
            cmd == "storage-delete" ? StorageEdit::delete_files : StorageEdit::rename_file, paths);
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
        m.usb_host().put(a, storage_file(b, 768 * 1024).data);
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
    } else
        throw Fault("unknown command: " + cmd);
}
// Deliberately separate from the stable single-machine replay and Agent API.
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
                         const std::string& script, bool timed = true) {
    SessionRuntime left(serial_endpoint(left_path, timed)),
        right(serial_endpoint(right_path, timed));
    auto cable = std::make_unique<SerialRuntimeLink>(left, right);
    std::optional<SerialPairClock> unplugged_clock;
    std::ifstream file;
    std::istream* input = &std::cin;
    if (script != "-") {
        file.open(script);
        if (!file)
            throw Fault("Serial pair replay open failed");
        input = &file;
    }
    constexpr std::array<std::string_view, 14> allowed{
        "basic-scalars",  "tap",           "down",  "up",   "release-all", "status",
        "profile",        "serial-status", "frame", "shot", "flash-save",  "storage-list",
        "storage-export", "basic-programs"};
    std::string line;
    while (std::getline(*input, line)) {
        if (line.size() > 8192)
            throw Fault("Serial pair replay line too long");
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
// Physical I/O is intentionally separate from deterministic replays and agents.
void serial_host_session(const std::string& rom, const std::string& script, bool timed) {
    using namespace std::chrono_literals;
    auto session = serial_endpoint(rom, timed);
    std::unique_ptr<HostSerialLink> link;
    bool accelerate = false;
    std::ifstream file;
    std::istream* input = &std::cin;
    if (script != "-") {
        file.open(script);
        if (!file)
            throw Fault("Physical serial replay open failed");
        input = &file;
    }
    constexpr std::array<std::string_view, 12> allowed{
        "tap",           "down",  "up",   "release-all", "status",       "profile",
        "serial-status", "frame", "shot", "flash-save",  "storage-list", "storage-export"};
    std::string line;
    while (std::getline(*input, line)) {
        if (line.size() > 8192)
            throw Fault("Physical serial replay line too long");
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
    constexpr std::string_view commands[]{"status",
                                          "profile",
                                          "snapshot-base",
                                          "wait",
                                          "step-cycle",
                                          "tap",
                                          "down",
                                          "up",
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
                                          "snapshot-load",
                                          "sd-insert",
                                          "sd-insert-ro",
                                          "sd-eject",
                                          "sd-flush",
                                          "sd-save",
                                          "cold-restart",
                                          "msc-read",
                                          "storage-import",
                                          "main-import",
                                          "storage-list",
                                          "storage-export",
                                          "storage-delete",
                                          "storage-rename",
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
                                          "quit"};
    constexpr std::array<std::string_view, 18> observational{
        "status",           "profile",        "snapshot-base",     "peek",
        "memory-read",      "disassemble",    "break-list",        "storage-list",
        "call-stack-list",  "basic-scalars",  "break-if-list",     "freeze-list",
        "port-list",        "basic-programs", "basic-debug-state", "basic-arrays",
        "basic-array-read", "basic-strings"};
    bool faulted = false;
    for (;;) {
        std::string line;
        bool oversized = false;
        for (int c; (c = std::cin.get()) != EOF && c != '\n';) {
            if (line.size() < 8192)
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
                std::ranges::find(commands, cmd) == std::end(commands))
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
                result << "{\"transport\":1,\"max_cycles\":50000000";
                if (session.machine().profile.id == giii_sh4a_research.id)
                    result << ",\"research_giii\":true,\"storage\":true,\"sd\":false,"
                              "\"basic_debugger\":true";
                if (session.machine().profile.architecture == CpuArchitecture::sh4a &&
                    session.machine().board != BoardVariant::fd10_pro &&
                    !session.machine().profile.color_lcd)
                    result << ",\"main_programs\":true";
                result << '}';
            } else {
                running_guest = cmd == "wait" || cmd == "step-cycle";
                command(session, line, result);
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
// Both families expose a FAT disk through the guest USB controller. The
// board-specific boot options are handled before opening this session.
void run_usb_operations(Session& session, int first, int argc, char** argv,
                        const std::filesystem::path& rom) {
    for (int i = first; i < argc; ++i) {
        const std::string_view op = argv[i];
        if (op == "--restart") {
            session.restart();
            continue;
        }
        if (op == "--msc-mount" || op == "--msc-mount-manual") {
            const auto staging = i + 1 < argc && !std::string_view(argv[i + 1]).starts_with("--")
                                     ? std::filesystem::path(argv[++i])
                                     : std::filesystem::path{};
            mount_msc_storage(session, staging, op == "--msc-mount-manual", rom);
            continue;
        }
        if (++i == argc)
            throw Fault("Missing USB storage argument");
        if (op == "--cycles") {
            const auto cycles = num(argv[i]);
            if (cycles > 500'000'000)
                throw Fault("USB storage cycle budget exceeds 500 million");
            session.run(cycles);
        } else if (op == "--key") {
            session.machine().key(argv[i], "tap");
        } else if (op == "--frame") {
            if (session.machine().profile.color_lcd)
                output_cg_frame(argv[i], session.machine());
            else
                output(argv[i], session.machine().visible_lcd(), true);
        } else if (op == "--save-state") {
            output(argv[i], session.save_snapshot());
        } else if (op == "--load-state") {
            session.load_snapshot(load_state(argv[i]));
        } else if (op == "--msc-read") {
            output(argv[i], session.read_usb_volume());
        } else if (op == "--msc-export") {
            if (i + 1 >= argc)
                throw Fault("USB export requires GUEST HOST");
            const auto bytes = read_fat_image_file(session.read_usb_volume(), sd_path(argv[i]));
            output(argv[++i], bytes);
        } else if (op == "--msc-import") {
            const auto size = std::filesystem::file_size(argv[i]);
            if (size > session.machine().profile.flash_bytes || i + 1 >= argc)
                throw Fault("USB import requires HOST GUEST");
            auto bytes = load(argv[i], std::size_t(size));
            const SdEditRequest request{
                SdEdit::import_file, sd_path(argv[++i]), {}, std::move(bytes), {}};
            session.edit_usb_storage(std::span(&request, 1));

        } else if (op == "--replay") {
            std::ifstream file;
            std::istream* input = &std::cin;
            if (std::string_view(argv[i]) != "-") {
                file.open(argv[i]);
                if (!file)
                    throw Fault("replay open failed");
                input = &file;
            }
            std::string line;
            while (std::getline(*input, line)) {
                command(session, line);
                std::cout.flush();
            }
        } else
            throw Fault("Unknown USB storage option");
    }
    std::cout << session.machine().status_json() << '\n';
}
} // namespace
int main(int argc, char** argv) {
    try {
        if (argc >= 2 && std::string_view(argv[1]) == "--cg-probe") {
            if (argc < 5 || std::string_view(argv[3]) != "--model")
                throw Fault(
                    "Usage: --cg-probe ROM --model "
                    "cg10|cg20|cg20au|cg20cn|cg50|cg50au|graph90e|cg100|graphmathplus|fx1au "
                    "[--cycles N] "
                    "[--strict-mmio] [--break ADDRESS] [--reset-event CODE] [--frame FILE.ppm] "
                    "[--replay FILE|-]");
            const auto& profile = find_profile(argv[4]);
            if (!profile.color_lcd)
                throw Fault("--cg-probe requires a CG research model");
            u64 cycles = 1'000'000;
            bool strict = false;
            std::optional<u32> breakpoint, reset_event;
            std::string frame, replay;
            for (int i = 5; i < argc; ++i) {
                const std::string_view opt = argv[i];
                if (opt == "--strict-mmio") {
                    strict = true;
                    continue;
                }
                if (++i == argc)
                    throw Fault("Missing CG probe option value");
                if (opt == "--cycles")
                    cycles = num(argv[i]);
                else if (opt == "--break") {
                    const u64 address = num(argv[i]);
                    if (address > 0xffffffffu)
                        throw Fault("Breakpoint exceeds address width");
                    breakpoint = u32(address);
                } else if (opt == "--reset-event") {
                    const u64 event = num(argv[i]);
                    if (event > 0xffffffffu)
                        throw Fault("Reset event exceeds register width");
                    reset_event = u32(event);
                } else if (opt == "--frame")
                    frame = argv[i];
                else if (opt == "--replay")
                    replay = argv[i];
                else
                    throw Fault("Unknown CG probe option");
            }
            const auto image = load(argv[2], profile.flash_bytes);
            auto machine = Machine::open_image(image, strict, std::nullopt, profile.id);
            machine->audit_boot_fetches();
            // Research input, not a guess hidden inside guest firmware handling.
            if (reset_event)
                machine->write(0xff000024, 4, *reset_event);
            if (breakpoint)
                machine->set_breakpoint(*breakpoint);
            Session session(std::move(machine), image);
            std::string error;
            try {
                session.run(cycles);
                if (!replay.empty()) {
                    std::ifstream file;
                    std::istream* input = &std::cin;
                    if (replay != "-") {
                        file.open(replay);
                        if (!file)
                            throw Fault("Could not open CG replay");
                        input = &file;
                    }
                    std::string line;
                    while (std::getline(*input, line)) {
                        command(session, line);
                        std::cout << std::flush;
                    }
                    if (input->bad())
                        throw Fault("CG replay read failed");
                }
            } catch (const std::exception& e) {
                error = e.what();
            }
            std::cout << session.machine().status_json() << '\n';
            if (!frame.empty())
                output_cg_frame(frame, session.machine());
            if (!error.empty())
                throw Fault(error);
            return 0;
        }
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
        if (argc >= 2 && std::string_view(argv[1]) == "--cg-init") {
            if (argc != 5)
                throw Fault("Usage: --cg-init cg100|graphmathplus|fx1au UPDATER NEW_FLASH");
            const auto size = std::filesystem::file_size(argv[3]);
            if (size != 0xb60000 && size != cg100.flash_bytes)
                throw Fault("Expected a decoded CG updater or its erased-tail image");
            auto image = load(argv[3], std::size_t(size));
            image.resize(cg100.flash_bytes, 0xff);
            initialize_cg_fixture(image, argv[2]);
            output(argv[4], image);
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
        if ((argc == 3 || (argc == 5 && std::string_view(argv[3]) == "--model")) &&
            std::string_view(argv[1]) == "--identify") {
            const auto image = load_flash(argv[2], false);
            if (image.size() == cg10.flash_bytes && argc != 5)
                throw Fault("CG identification requires --identify ROM --model ID");
            print_identity(std::cout, argc == 5 ? identify_cg_rom(image, find_profile(argv[4]))
                                                : identify_rom(image));
            return 0;
        }
        if (argc >= 2 && std::string_view(argv[1]) == "--serial-pair") {
            if ((argc != 6 && argc != 7) || std::string_view(argv[4]) != "--replay" ||
                (argc == 7 && std::string_view(argv[6]) != "--nor-compat"))
                throw Fault(
                    "usage: emu98-cli --serial-pair LEFT RIGHT --replay FILE|- [--nor-compat]");
            serial_pair_session(argv[2], argv[3], argv[5], argc == 6);
            return 0;
        }
        if (argc >= 2 && std::string_view(argv[1]) == "--serial-host") {
            if ((argc != 5 && argc != 6) || std::string_view(argv[3]) != "--replay" ||
                (argc == 6 && std::string_view(argv[5]) != "--nor-compat"))
                throw Fault("usage: emu98-cli --serial-host ROM --replay FILE|- [--nor-compat]");
            serial_host_session(argv[2], argv[4], argc == 5);
            return 0;
        }
        if (argc < 2 || std::string_view(argv[1]) == "--help") {
            std::cerr
                << "usage: emu98-cli ROM [--cycles N] [--replay FILE|-] [--frame FILE] "
                   "[--strict-mmio] [--recovery] [--nor-timed] [--nor-program-cycles N] "
                   "[--nor-erase-cycles N] [--sd IMAGE|--sd-rw IMAGE|--sd-file IMAGE|--sd-file-ro "
                   "IMAGE|--sd-new|--sd-create-mib N|--sd-empty] "
                   "[--import FILE ...] "
                   "[--import-bfile] [--large-addin] [--model ID] [--agent-session]\n"
                   "CG 02.20 fixture: --cg-init cg100|graphmathplus|fx1au UPDATER NEW_FLASH\n"
                   "Also: --version | --profiles | --identify ROM [--model CG_ID] | "
                   "--bfile-inspect ROM\n"
                   "CG hardware research: --cg-probe ROM --model "
                   "cg10|cg20|cg20au|cg20cn|cg50|cg50au|graph90e|cg100|graphmathplus|fx1au "
                   "[--cycles N] "
                   "[--frame FILE.ppm] [--replay FILE|-]\n"
                   "CG USB: ROM --model cg100|graphmathplus|fx1au [--strict-mmio] "
                   "--load-state FILE [--msc-read FILE|--msc-export GUEST HOST|--msc-import HOST "
                   "GUEST|"
                   "--msc-mount [FILE.vhd]|--msc-mount-manual [FILE.vhd]|--save-state FILE]...\n"
                   "Virtual GIII unit: --create-giii-image PREFIX NEW.bin\n"
                   "GIII: [--research-giii] ROM [--virtual-unit] [--port-q BITS] "
                   "[--cycles N|--key KEY|--frame FILE|--restart|--save-state FILE|"
                   "--load-state FILE|--msc-read FILE|--msc-import HOST GUEST|--msc-export GUEST "
                   "HOST|"
                   "--msc-mount [FILE.vhd]|--msc-mount-manual [FILE.vhd]|--replay FILE|-]...\n"
                   "Captured USB disk: --msc-list IMAGE | --msc-get IMAGE GUEST OUTPUT\n"
                   "GIII also supports --agent-session as the sole operation. "
                   "Explicit board options: --research-graph35e2, --research-fx9750giii or "
                   "--research-fx9860giii.\n"
                   "ROM capture: --unpack-rom CAPTURE OUTPUT\n"
                   "SD creation: --create-sd-image MIB OUTPUT.img (portable RAW; .vhd optional)\n"
                   "Offline SD: --sd-image-info IMAGE | --convert-sd-image INPUT OUTPUT\n"
                   "Offline SD files: --sd-edit IMAGE import HOST GUEST | mkdir GUEST | rename "
                   "GUEST NAME | delete GUEST\n"
                   "SD replay: sd-insert PATH | sd-insert-ro PATH | sd-eject | sd-flush\n"
                   "Experimental: --serial-pair LEFT RIGHT --replay FILE|- [--nor-compat]\n"
                   "Physical serial: --serial-host ROM --replay FILE|- [--nor-compat]\n"
                   "Replay: snapshot-save PATH | snapshot-load PATH | snapshot-base\n"
                   "SCIF replay: serial-enable | serial-disconnect | serial-rx HEX | "
                   "serial-tx | serial-status\n";
            return argc < 2 ? 2 : 0;
        }
        const std::string_view option = argv[1];
        const bool explicit_giii = option == "--research-graph35e2" ||
                                   option == "--research-fx9750giii" ||
                                   option == "--research-fx9860giii" || option == "--research-giii";
        if (explicit_giii && argc < 3)
            throw Fault("Missing GIII firmware image");
        const auto baseline = load_flash(argv[explicit_giii ? 2 : 1]);
        if (!explicit_giii && argc >= 5 && std::string_view(argv[2]) == "--model" &&
            is_cg100_family(argv[3])) {
            int first = 4;
            const bool strict = std::string_view(argv[first]) == "--strict-mmio";
            if (strict)
                ++first;
            // Use the ordered operation loop only for a USB/state workflow.
            // Plain replay, agent and cycle options keep their normal semantics.
            const auto op = first < argc ? std::string_view(argv[first]) : std::string_view{};
            if (op == "--load-state" || op == "--save-state" || op.starts_with("--msc-")) {
                Session session(Machine::open_image(baseline, strict, std::nullopt, argv[3]));
                run_usb_operations(session, first, argc, argv, argv[1]);
                return 0;
            }
        }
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
            run_usb_operations(session, first, argc, argv, argv[explicit_giii ? 2 : 1]);
            return 0;
        }
        std::string script, frame, sd_path, model;
        bool sd_empty = false, sd_writable = false, sd_new = false, agent = false;
        bool sd_file = false;
        std::vector<StorageFile> imports;
        u64 cycles = 0, sd_create_mib = 0;
        bool strict = false, recovery = false, large_addin = false, bfile = false;
        std::optional<NorProfile> nor;
        for (int i = 2; i < argc; ++i) {
            std::string a = argv[i];
            if (a == "--agent-session")
                agent = true;
            else if (a == "--strict-mmio")
                strict = true;
            else if (a == "--recovery")
                recovery = true;
            else if (a == "--import-bfile")
                bfile = true;
            else if (a == "--large-addin")
                large_addin = true;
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
                else if (a == "--replay")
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
                    imports.push_back(storage_file(v, 768 * 1024));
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
        if (agent && (!script.empty() || !frame.empty() || cycles != 0))
            throw Fault("Agent mode cannot combine replay, initial cycles or frame output");
        const auto& selected = model.empty() ? gii_sh4a : find_profile(model);
        if (selected.color_lcd &&
            (recovery || bfile || large_addin || !imports.empty() || nor || sd_empty || sd_new ||
             sd_file || sd_create_mib || !sd_path.empty()))
            throw Fault("CG recovery, timed NOR, storage import and SD are not qualified");
        if (baseline.size() == giii_sh4a_research.flash_bytes || model == giii_sh4a_research.id)
            throw Fault("GIII image: use --identify ROM to inspect it or --research-giii ROM to "
                        "start a supported board");
        auto image = baseline;
        if (recovery && !imports.empty())
            throw Fault("recovery cannot stage OS files");
        if (bfile && (imports.empty() || agent || recovery))
            throw Fault("--import-bfile requires offline --import, not agent or recovery mode");
        if (!imports.empty()) {
            const auto limit = large_addin ? 768 * 1024 : 128 * 1024;
            if (has_sh3_boot_layout(image)) {
                if (large_addin)
                    throw Fault("Large SH3 add-in staging is not qualified");
                Session staging(Machine::open_image(image, strict, nor, model));
                staging.run(25'000'000);
                staging.import_storage(imports);
                const auto staged = staging.machine().flash_image();
                image.assign(staged.begin(), staged.end());
            } else {
                image =
                    bfile ? Machine::stage_files_bfile(image, imports, nor.value_or(NorProfile{}),
                                                       limit)
                          : Machine::stage_files(image, imports, nor.value_or(NorProfile{}), limit);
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
            if (!script.empty()) {
                std::ifstream file;
                std::istream* in = &std::cin;
                if (script != "-") {
                    file.open(script);
                    if (!file)
                        throw Fault("replay open failed");
                    in = &file;
                }
                std::string line;
                while (std::getline(*in, line)) {
                    command(session, line);
                    std::cout.flush();
                }
            }
            if (const auto* sd = session.machine().sd())
                sd->flush_media();
            if (!frame.empty()) {
                if (session.machine().profile.color_lcd)
                    output_cg_frame(frame, session.machine());
                else
                    output(frame, session.machine().visible_lcd());
            }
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
