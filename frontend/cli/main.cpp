#include "emu98/classpad_session.hpp"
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
    const bool rgb =
        data.size() == classpad_bw::ColorPanel::width * classpad_bw::ColorPanel::height * 3;
    bool ok = !pbm || std::fputs(rgb                                     ? "P6\n320 528\n255\n"
                                 : data.size() == classpad_bw::lcd_bytes ? "P4\n160 240\n"
                                                                         : "P4\n128 64\n",
                                 file) >= 0;
    if (ok && !data.empty())
        ok = std::fwrite(data.data(), 1, data.size(), file) == data.size();
    if (std::fclose(file) != 0)
        ok = false;
    if (!ok)
        throw Fault("output write failed (partial output may remain): " + path);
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
using classpad_bw::ClassPadSession;
constexpr std::string_view cp_profile =
    R"({"id":"classpad-330-plus","soc":"SH7305","architecture":"SH4A","flash_bytes":33554432,"ram_bytes":16777216,"model_ips":30000000,"width":160,"height":240,"panel_height":270})";
bool color_id(std::string_view id) {
    return std::ranges::any_of(classpad_bw::models(), [id](const auto& m) {
        return classpad_bw::color_model(m.model) && id == m.id;
    });
}
std::string color_profile(std::string_view id) {
    return "{\"id\":" + json_string(std::string(id)) +
           R"(,"soc":"SH7305","architecture":"SH4A","flash_bytes":67108864,"ram_bytes":16777216,"model_ips":30000000,"width":320,"height":528,"panel_height":528,"pixel_format":"rgb888","experimental":true})";
}
void cp_frame(const ClassPadSession& s, const std::string& path, bool header = false) {
    if (s.color())
        output(path, s.board().color_panel().rgb(), header);
    else
        output(path, s.board().panel_frame().bytes, header);
}
void command(ClassPadSession& s, const std::string& line, std::ostream& out = std::cout) {
    std::istringstream in(line);
    std::string cmd, a, b;
    in >> cmd;
    const auto& board = s.board();
    if (cmd.empty() || cmd[0] == '#')
        return;
    if (cmd == "status")
        out << s.status_json() << '\n';
    else if (cmd == "profile")
        out << (s.color() ? color_profile(board.info().id) : std::string(cp_profile)) << '\n';
    else if (cmd == "snapshot-base")
        out << R"({"baseline_sha256":)" << json_string(s.baseline_digest()) << "}\n";
    else if (cmd == "wait" || cmd == "step") {
        in >> a;
        s.run(num(a));
    } else if (cmd == "step-cycle")
        s.step();
    else if (cmd == "cold-restart") {
        if (in >> a)
            throw Fault("ClassPad restart takes no NOR cut argument");
        s.cold_restart();
    } else if (cmd == "tap" || cmd == "down" || cmd == "up") {
        if (!(in >> a))
            throw Fault("ClassPad key required");
        s.key(a, cmd);
    } else if (cmd == "release-all")
        s.release_all();
    else if (cmd == "storage-list") {
        if ((in >> a) && (in >> b))
            throw Fault("Expected at most one USB Flash directory");
        const auto catalog = s.storage_list(a);
        out << "{\"free_bytes\":" << catalog.free_bytes << ",\"entries\":[";
        bool first = true;
        for (const auto& item : catalog.entries) {
            if (!first)
                out << ',';
            first = false;
            out << "{\"directory\":" << json_string(a) << ",\"name\":" << json_string(item.name)
                << ",\"size\":" << item.size
                << ",\"is_directory\":" << (item.folder ? "true" : "false") << '}';
        }
        out << "]}\n";
    } else if (cmd == "storage-export") {
        std::string extra;
        if (!(in >> a >> std::quoted(b)) || b.empty() || (in >> extra))
            throw Fault("Expected guest path and quoted output path");
        output(b, s.storage_export(a));
    } else if (cmd == "storage-import") {
        std::vector<StorageFile> files;
        in >> std::ws;
        if (in.peek() == '-') {
            if (!(in >> a >> b) || a != "--directory")
                throw Fault("Expected --directory and a guest folder");
        }
        std::size_t remaining = ClassPadSession::flash_bytes;
        while (in >> std::ws && !in.eof()) {
            if (files.size() == 16 || !(in >> std::quoted(a)) || a.empty())
                throw Fault("Expected 1..16 quoted input paths");
            files.push_back(storage_file(a, remaining));
            remaining -= files.back().data.size();
        }
        s.storage_import(files, b);
    } else if (cmd == "usb-connect") {
        if (!(in >> a) || (a != "on" && a != "off") || (in >> b))
            throw Fault("expected usb-connect on|off");
        s.usb_connect(a == "on");
    } else if (cmd == "usb-enumerate") {
        const auto sectors = s.usb_enumerate();
        out << R"({"sectors":)" << sectors << R"(,"sector_bytes":512})" << '\n';
    } else if (cmd == "usb-read") {
        if (!(in >> a) || (in >> b))
            throw Fault("Expected USB sector number");
        const auto bytes = s.usb_read(address(a));
        constexpr std::string_view hex = "0123456789abcdef";
        out << R"({"hex":")";
        for (const auto byte : bytes)
            out << hex[byte >> 4] << hex[byte & 15];
        out << "\"}\n";
    } else if (cmd == "usb-write") {
        std::string extra;
        if (!(in >> a >> b) || (in >> extra))
            throw Fault("Expected USB sector number and hex bytes");
        s.usb_write(address(a), b);
    } else if (cmd == "usb-eject")
        s.usb_eject();
    else if (cmd == "pen-up")
        s.release();
    else if (cmd == "pen-down" || cmd == "pen-move" || cmd == "pen-tap") {
        if (!(in >> a >> b))
            throw Fault("Panel coordinates required");
        if (cmd == "pen-tap")
            s.tap(address(a), address(b));
        else
            s.pen(address(a), address(b), cmd == "pen-move");
    } else if (cmd == "shot" || cmd == "frame" || cmd == "snapshot-save" ||
               cmd == "snapshot-load" || cmd == "flash-save") {
        if (!std::getline(in >> std::ws, a) || a.empty())
            throw Fault("Expected file path");
        if (cmd == "snapshot-save")
            output(a, s.snapshot());
        else if (cmd == "snapshot-load")
            s.restore(load_state(a));
        else if (cmd == "flash-save")
            output(a, board.flash_image());
        else
            cp_frame(s, a, cmd == "shot");
    } else if (cmd == "break" || cmd == "break-add" || cmd == "break-remove") {
        in >> a;
        auto pc = address(a);
        if (pc & 1)
            throw Fault("Unaligned breakpoint");
        if (cmd == "break-remove")
            s.breakpoints.erase(pc);
        else
            s.breakpoints.insert(pc);
    } else if (cmd == "clear-break")
        s.breakpoints.clear();
    else if (cmd == "break-list") {
        out << R"({"addresses":[)";
        for (auto pc : s.breakpoints)
            out << (pc == *s.breakpoints.begin() ? "" : ",") << pc;
        out << "]}\n";
    } else if (cmd == "memory-read" || cmd == "peek" || cmd == "disassemble") {
        if (!(in >> a >> b))
            throw Fault("Address and count required");
        auto addr = address(a);
        auto count = address(b);
        const bool dis = cmd == "disassemble";
        if (!count || count > (dis ? 256u : 4096u) || (dis && (addr & 1)) ||
            (cmd == "peek" && count != 1 && count != 2 && count != 4))
            throw Fault("Invalid memory range");
        const auto bytes = board.inspect(addr, dis ? 2 * count : count);
        if (dis) {
            out << R"({"rows":[)";
            for (unsigned i = 0; i < count; ++i, addr += 2) {
                auto opcode = u16((bytes[2 * i] << 8) | bytes[2 * i + 1]);
                out << (i ? "," : "") << R"({"address":)" << addr << R"(,"opcode":)" << opcode
                    << R"(,"text":)" << json_string(disassemble_sh(addr, opcode)) << R"(,"pc":)"
                    << (board.cpu().pc == addr ? "true" : "false") << R"(,"breakpoint":)"
                    << (s.breakpoints.contains(addr) ? "true" : "false") << '}';
            }
            out << "]}\n";
        } else if (cmd == "peek") {
            u32 value = 0;
            for (auto byte : bytes)
                value = (value << 8) | byte;
            out << R"({"value":)" << value << "}\n";
        } else {
            constexpr std::string_view hex = "0123456789abcdef";
            out << R"({"hex":")";
            for (auto byte : bytes)
                out << hex[byte >> 4] << hex[byte & 15];
            out << "\"}\n";
        }
    } else
        throw Fault("Unsupported ClassPad command: " + cmd);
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
    for (const auto& m : classpad_bw::models())
        if (classpad_bw::color_model(m.model))
            out << ',' << color_profile(m.id);
    out << ',' << cp_profile << "]}\n";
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
        << ",\"image_bytes\":" << identity.image_bytes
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
            files.push_back(storage_file(a, m.uses_usb_mass_storage() ? Session::export_byte_limit
                                                                      : 128 * 1024));
        }
        if (cmd == "main-import")
            session.import_main_programs(files);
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
template <class T> void replay_commands(T& session, const std::string& script) {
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
}
// Private child transport for the versioned JSON Lines agent adapter. Each bounded
// line produces exactly one JSON object. No implicit final status at EOF.
template <class T> void agent_session(T& session) {
    constexpr bool cp = std::is_same_v<T, ClassPadSession>;
    constexpr std::array<std::string_view, 70> commands{"pen-down",
                                                        "pen-move",
                                                        "pen-up",
                                                        "pen-tap",
                                                        "status",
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
                                                        "storage-import",
                                                        "main-import",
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
                                                        "quit"};
    constexpr std::array<std::string_view, 18> observational{
        "status",           "profile",        "snapshot-base",     "peek",
        "memory-read",      "disassemble",    "break-list",        "storage-list",
        "call-stack-list",  "basic-scalars",  "break-if-list",     "freeze-list",
        "port-list",        "basic-programs", "basic-debug-state", "basic-arrays",
        "basic-array-read", "basic-strings"};
    constexpr std::array<std::string_view, 5> cp_usb{"usb-connect", "usb-enumerate", "usb-read",
                                                     "usb-write", "usb-eject"};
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
                (std::ranges::find(commands, cmd) == commands.end() &&
                 !(cp && std::ranges::find(cp_usb, cmd) != cp_usb.end())))
                throw Fault("Invalid or unsupported agent command");
            if (cmd == "quit") {
                std::cout << "{\"ok\":true,\"result\":null}\n" << std::flush;
                return;
            }
            if (faulted && cmd != "cold-restart" && cmd != "snapshot-load" &&
                cmd != "capabilities" &&
                ((cp && cmd == "storage-list") ||
                 std::ranges::find(observational, cmd) == observational.end()))
                throw Fault("Guest execution fault; restore a state or cold-restart first");
            if (cmd == "wait") {
                std::string count, extra;
                if (!(input >> count) || num(count) > 50'000'000 || (input >> extra))
                    throw Fault("Agent run budget must be 0..50000000 model cycles");
            }
            std::ostringstream result;
            if (cmd == "capabilities") {
                if constexpr (cp) {
                    if (session.color())
                        result
                            << R"({"transport":1,"max_cycles":50000000,"width":320,"height":528,"panel_height":528,"pixel_format":"rgb888"})";
                    else
                        result
                            << R"({"transport":1,"max_cycles":50000000,"width":160,"height":240,"panel_height":270})";
                } else {
                    result << "{\"transport\":1,\"max_cycles\":50000000";
                    if (session.machine().profile.id == giii_sh4a_research.id)
                        result << ",\"research_giii\":true,\"storage\":true,\"sd\":false,"
                                  "\"basic_debugger\":true";
                    if (session.machine().profile.id == gii_sh4a.id &&
                        session.machine().board != BoardVariant::fd10_pro)
                        result << ",\"main_programs\":true";
                    result << '}';
                }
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
            const auto size = std::filesystem::file_size(argv[2]);
            if (ClassPadSession::image_size(size)) {
                const auto bytes = load(argv[2], std::size_t(size));
                const auto version = ClassPadSession::os_version(bytes);
                if (version.empty())
                    throw Fault("Unknown ClassPad image");
                if (version.starts_with("02.")) {
                    std::cout
                        << R"({"profile":"fx-cp400","compatible_profiles":["fx-cp400","fx-cg500","fx-cp400+e"],"experimental":true,"os_version":)"
                        << json_string(std::string(version)) << R"(,"sha256":)"
                        << json_string(sha256(bytes)) << "}\n";
                } else
                    std::cout
                        << R"({"profile":"classpad-330-plus","os_version":"3.10.7000","sha256":)"
                        << json_string(sha256(bytes)) << "}\n";
            } else
                print_identity(std::cout, identify_rom(load_flash(argv[2], false)));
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
                   "Also: --version | --profiles | --identify ROM | --bfile-inspect ROM\n"
                   "Virtual GIII unit: --create-giii-image PREFIX NEW.bin\n"
                   "GIII: [--research-giii] ROM [--virtual-unit] [--port-q BITS] "
                   "[--cycles N|--key KEY|--frame FILE|--restart|--save-state FILE|"
                   "--load-state FILE|--msc-read FILE|--msc-import HOST GUEST|--msc-export GUEST "
                   "HOST|"
                   "--msc-mount FILE.vhd|--msc-mount-manual FILE.vhd|--replay FILE|-]...\n"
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
                   "ClassPad files: storage-list [DIR] | storage-export GUEST PATH | "
                   "storage-import [--directory DIR] PATH...\n"
                   "ClassPad USB Flash: usb-connect on|off | usb-enumerate | usb-read LBA | "
                   "usb-write LBA HEX | usb-eject\n"
                   "ClassPad: pen-down X Y | pen-move X Y | pen-up | pen-tap X Y "
                   "(330 Plus 160x270, ClassPad II 320x528)\n"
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
        const auto* rom = argv[explicit_giii ? 2 : 1];
        const auto file_bytes = std::filesystem::file_size(rom);
        auto baseline = !explicit_giii && ClassPadSession::image_size(file_bytes)
                            ? load(rom, std::size_t(file_bytes))
                            : load_flash(rom);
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
            for (int i = first; i < argc; ++i) {
                const std::string_view op = argv[i];
                if (op == "--restart") {
                    session.restart();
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
                    output(argv[i], session.machine().visible_lcd(), true);
                } else if (op == "--save-state") {
                    output(argv[i], session.save_snapshot());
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
                } else if (op == "--msc-mount" || op == "--msc-mount-manual") {
                    mount_msc_storage(session, argv[i], op == "--msc-mount-manual");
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
                    throw Fault("Unknown GIII research option");
            }
            std::cout << session.machine().status_json() << '\n';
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
        if (model == ClassPadSession::profile || color_id(model) ||
            (model.empty() && ClassPadSession::image_size(file_bytes))) {
            if (!ClassPadSession::image_size(file_bytes) || strict || recovery || large_addin ||
                bfile || !imports.empty() || nor || !sd_path.empty() || sd_empty || sd_new ||
                sd_create_mib)
                throw Fault("Invalid ClassPad image or incompatible fx-series options");
            ClassPadSession session(std::move(baseline), model);
            if (agent)
                agent_session(session);
            else {
                session.run(cycles);
                replay_commands(session, script);
                if (!frame.empty())
                    cp_frame(session, frame);
                std::cout << session.status_json() << '\n';
            }
            return 0;
        }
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
            replay_commands(session, script);
            if (const auto* sd = session.machine().sd())
                sd->flush_media();
            if (!frame.empty())
                output(frame, session.machine().visible_lcd());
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
