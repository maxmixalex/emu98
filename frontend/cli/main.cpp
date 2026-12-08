#include "emu98/session.hpp"
#include "emu98/disassembly.hpp"
#include "emu98/sh3_board.hpp"
#include <iomanip>
#include <fstream>
#include <iostream>
#include <sstream>
#include <chrono>
#include <filesystem>
#include <limits>
#include <cstdio>
#include <utility>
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
// Explicit research entry, deliberately outside the supported Machine/Agent ABI.
int sh3_probe(int argc, char** argv) {
    if (argc < 3)
        throw Fault("--sh3-probe requires a full flash image");
    u64 steps = 1000, clocks = 1;
    u32 peripheral_hz = 0, trace_depth = 0;
    std::string frame_path;
    std::vector<std::pair<unsigned, unsigned>> keys;
    for (int i = 3; i < argc; ++i) {
        const std::string option = argv[i];
        if (i + 1 == argc)
            throw Fault("Missing SH3 probe argument: " + option);
        const std::string value = argv[++i];
        if (option == "--steps")
            steps = num(value);
        else if (option == "--clocks-per-step")
            clocks = num(value);
        else if (option == "--peripheral-hz")
            peripheral_hz = address(value);
        else if (option == "--trace-depth")
            trace_depth = address(value);
        else if (option == "--frame")
            frame_path = value;
        else if (option == "--key") {
            const auto comma = value.find(',');
            if (comma == std::string::npos)
                throw Fault("SH3 probe key requires ROW,COLUMN");
            const auto row = num(value.substr(0, comma));
            const auto col = num(value.substr(comma + 1));
            if (row >= 12 || col >= 8 || keys.size() >= 96)
                throw Fault("SH3 probe key outside matrix or key limit exceeded");
            keys.emplace_back(unsigned(row), unsigned(col));
        } else
            throw Fault("Unknown SH3 probe option: " + option);
    }
    if (steps == 0 || steps > 10'000'000 || clocks == 0 || clocks > 1024)
        throw Fault("SH3 probe requires 1..10000000 steps and 1..1024 clocks per step");
    if (trace_depth > 4096)
        throw Fault("SH3 probe trace depth must be 0..4096");
    const auto image = load(argv[2], Sh3BoardMemory::flash_bytes);
    // The verified SH7305 Bootcode also contains the SH735501 product string.
    // Reject that exact Bootcode even if the OS or user storage was modified.
    if (sha256(std::span<const u8>(image).first(0x10000)) ==
        "3d2d463ad7bd912e9a87b9303ad59f2ac610259273ae592996f0b288aa29a837")
        throw Fault("Known SH4A Bootcode; use the supported SH4A machine instead");
    const auto digest = sha256(image);
    Sh3Board board(image, std::nullopt, peripheral_hz);
    for (const auto& [row, col] : keys)
        board.system().keyboard().set_key(row, col, true);
    const auto& state = board.system().cpu().state();
    u64 completed = 0;
    u32 last_pc = state.pc;
    std::string error;
    struct TracePoint {
        u64 step = 0, cycles = 0;
        u32 pc = 0, sr = 0, sp = 0, pr = 0;
        bool sleeping = false;
    };
    std::vector<TracePoint> trace(trace_depth);
    u64 attempts = 0;
    while (completed < steps) {
        last_pc = state.pc;
        if (trace_depth)
            trace[attempts % trace_depth] = {attempts,    state.cycles, state.pc,      state.sr,
                                             state.r[15], state.pr,     state.sleeping};
        ++attempts;
        try {
            board.step(clocks);
        } catch (const Fault& fault) {
            error = fault.what();
            break;
        }
        ++completed;
        if (state.illegal != 0) {
            error = "Illegal SH3 instruction";
            break;
        }
    }
    if (!frame_path.empty())
        output(frame_path, board.memory().lcd().frame());
    std::cout << "{\"experimental\":true,\"architecture\":\"SH3-reference\",\"stop\":"
              << json_string(error.empty() ? "budget" : "fault") << ",\"steps\":" << completed
              << ",\"clocks\":" << board.memory().clocks() << ",\"last_pc\":" << last_pc
              << ",\"pc\":" << state.pc << ",\"sr\":" << state.sr << ",\"cycles\":" << state.cycles
              << ",\"interrupts\":" << state.interrupts << ",\"exceptions\":" << state.exceptions
              << ",\"illegal\":" << state.illegal
              << ",\"sleeping\":" << (state.sleeping ? "true" : "false")
              << ",\"peripheral_hz\":" << peripheral_hz
              << ",\"rtc_seconds_bcd\":" << board.system().rtc().read(Sh3Rtc::rseccnt, 1)
              << ",\"rtc_r64cnt\":" << board.system().rtc().read(Sh3Rtc::r64cnt, 1)
              << ",\"wdt_counter\":" << board.system().wdt().read(Sh3Wdt::wtcnt, 1)
              << ",\"wdt_control\":" << board.system().wdt().read(Sh3Wdt::wtcsr, 1)
              << ",\"standby_control\":" << unsigned(board.system().standby_control())
              << ",\"lcd_writes\":" << board.memory().lcd().writes()
              << ",\"rom_sha256\":" << json_string(digest) << ",\"flash_unchanged\":"
              << (sha256(board.memory().flash_image()) == digest ? "true" : "false")
              << ",\"fault\":" << (error.empty() ? "null" : json_string(error));
    if (trace_depth) {
        std::cout << ",\"trace\":[";
        const u64 first = attempts > trace_depth ? attempts - trace_depth : 0;
        for (u64 i = first; i < attempts; ++i) {
            const auto& point = trace[i % trace_depth];
            if (i != first)
                std::cout << ',';
            std::cout << "{\"step\":" << point.step << ",\"pc\":" << point.pc
                      << ",\"sr\":" << point.sr << ",\"sp\":" << point.sp << ",\"pr\":" << point.pr
                      << ",\"cycles\":" << point.cycles
                      << ",\"sleeping\":" << (point.sleeping ? "true" : "false") << '}';
        }
        std::cout << ']';
    }
    std::cout << "}\n";
    return error.empty() ? 0 : 1;
}
void print_profiles(std::ostream& out) {
    out << "{\"profiles\":[";
    bool first = true;
    for (const auto& profile : machine_profiles()) {
        if (!first)
            out << ',';
        first = false;
        out << "{\"id\":" << json_string(profile.id) << ",\"soc\":" << json_string(profile.soc)
            << ",\"architecture\":\"SH4A\",\"flash_bytes\":" << profile.flash_bytes
            << ",\"ram_bytes\":" << profile.ram_bytes << ",\"model_ips\":" << profile.model_ips
            << '}';
    }
    out << "]}\n";
}
void print_identity(std::ostream& out, const RomIdentity& identity) {
    out << "{\"profile\":" << json_string(identity.profile_id)
        << ",\"sha256\":" << json_string(identity.sha256)
        << ",\"exact_reference\":" << (identity.exact_reference ? "true" : "false") << "}\n";
}
void command(Session& session, const std::string& line, std::ostream& out = std::cout) {
    auto& m = session.machine();
    std::istringstream in(line);
    std::string cmd, a, b;
    in >> cmd;
    if (cmd.empty() || cmd[0] == '#')
        return;
    if (cmd == "status")
        out << m.status_json() << '\n';
    else if (cmd == "profile") {
        out << "{\"id\":" << json_string(m.profile.id) << ",\"soc\":" << json_string(m.profile.soc)
            << ",\"model_ips\":" << m.profile.model_ips << "}\n";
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
    } else if (cmd == "release-all")
        m.key("", "release-all");
    else if (cmd == "frame" || cmd == "shot") {
        if (!(in >> a))
            throw Fault("output path required");
        output(a, m.lcd, cmd == "shot");
    } else if (cmd == "flash-save") {
        if (!(in >> a))
            throw Fault("output path required");
        output(a, m.flash_image());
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
    } else if (cmd == "storage-list") {
        const auto catalog = session.storage_catalog();
        out << "{\"free_bytes\":" << catalog.free_bytes << ",\"entries\":[";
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
        if (!(in >> a >> std::quoted(b)) || b.empty())
            throw Fault("Expected guest path and quoted output path");
        std::string extra;
        if (in >> extra)
            throw Fault("Unexpected export argument");
        output(b, session.export_storage(a));
    } else if (cmd == "storage-import") {
        std::vector<StorageFile> files;
        while (in >> std::ws && !in.eof()) {
            if (files.size() == 16 || !(in >> std::quoted(a)) || a.empty())
                throw Fault("Expected 1..16 quoted input paths");
            files.push_back(storage_file(a));
        }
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
    else if (cmd == "usb-enable")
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
// Private child transport for the versioned JSON Lines agent adapter. Each bounded
// line produces exactly one JSON object. No implicit final status at EOF.
void agent_session(Session& session) {
    constexpr std::array<std::string_view, 28> commands{"status",        "profile",
                                                        "snapshot-base", "wait",
                                                        "step-cycle",    "tap",
                                                        "down",          "up",
                                                        "release-all",   "peek",
                                                        "memory-read",   "disassemble",
                                                        "break",         "break-add",
                                                        "break-remove",  "break-list",
                                                        "clear-break",   "frame",
                                                        "shot",          "flash-save",
                                                        "snapshot-save", "snapshot-load",
                                                        "cold-restart",  "storage-import",
                                                        "storage-list",  "storage-export",
                                                        "capabilities",  "quit"};
    constexpr std::array<std::string_view, 8> observational{
        "status",      "profile",     "snapshot-base", "peek",
        "memory-read", "disassemble", "break-list",    "storage-list"};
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
            if (cmd == "capabilities")
                result << "{\"transport\":1,\"max_cycles\":50000000}";
            else {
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
        if (argc >= 2 && std::string_view(argv[1]) == "--sh3-probe")
            return sh3_probe(argc, argv);
        if (argc == 2 && std::string_view(argv[1]) == "--profiles") {
            print_profiles(std::cout);
            return 0;
        }
        if (argc == 3 && std::string_view(argv[1]) == "--identify") {
            print_identity(std::cout, identify_rom(load(argv[2])));
            return 0;
        }
        if (argc < 2 || std::string_view(argv[1]) == "--help") {
            std::cerr << "usage: emu98-cli ROM [--cycles N] [--replay FILE|-] [--frame FILE] "
                         "[--strict-mmio] [--recovery] [--nor-timed] [--nor-program-cycles N] "
                         "[--nor-erase-cycles N] [--sd IMAGE|--sd-empty] [--import FILE ...] "
                         "[--large-addin] [--model ID] [--agent-session]\n"
                         "Also: --version | --profiles | --identify ROM\n"
                         "Research only: --sh3-probe ROM [--steps N] [--clocks-per-step N] "
                         "[--peripheral-hz N] [--trace-depth N] "
                         "[--key ROW,COLUMN] [--frame FILE]\n"
                         "Replay: snapshot-save PATH | snapshot-load PATH | snapshot-base\n";
            return argc < 2 ? 2 : 0;
        }
        std::string rom = argv[1], script, frame, sd_path, model(gii_sh4a.id);
        bool sd_empty = false, agent = false;
        std::vector<StorageFile> imports;
        u64 cycles = 0;
        bool strict = false, recovery = false, large_addin = false;
        std::optional<NorProfile> nor;
        for (int i = 2; i < argc; ++i) {
            std::string a = argv[i];
            if (a == "--agent-session")
                agent = true;
            else if (a == "--strict-mmio")
                strict = true;
            else if (a == "--recovery")
                recovery = true;
            else if (a == "--large-addin")
                large_addin = true;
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
                else if (a == "--sd")
                    sd_path = v;
                else if (a == "--import")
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
        const auto& profile = find_profile(model);
        if (agent && (!script.empty() || !frame.empty() || cycles != 0))
            throw Fault("Agent mode cannot combine replay, initial cycles or frame output");
        const auto baseline = load(rom, profile.flash_bytes);
        auto image = baseline;
        if (recovery && !imports.empty())
            throw Fault("recovery cannot stage OS files");
        if (!imports.empty())
            image = Machine::stage_files(image, imports, nor.value_or(NorProfile{}),
                                         large_addin ? 768 * 1024 : 128 * 1024);
        if (sd_empty && !sd_path.empty())
            throw Fault("choose SD image or no card");
        auto m = recovery ? Machine::open_recovery(image, strict, nor.value_or(NorProfile{}))
                          : std::make_unique<Machine>(image, strict, nor, profile.id);
        if (sd_empty)
            m->attach_sd({});
        else if (!sd_path.empty())
            m->attach_sd(load(sd_path, SdController::image_size));
        Session session(std::move(m), baseline);
        if (agent) {
            agent_session(session);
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
            if (!frame.empty())
                output(frame, session.machine().lcd);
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
