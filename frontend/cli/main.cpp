#include "emu98/session.hpp"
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
void command(Session& session, const std::string& line) {
    auto& m = session.machine();
    std::istringstream in(line);
    std::string cmd, a, b;
    in >> cmd;
    if (cmd.empty() || cmd[0] == '#')
        return;
    if (cmd == "status")
        std::cout << m.status_json() << '\n';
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
        std::cout << "{\"baseline_sha256\":" << json_string(session.baseline_digest()) << "}\n";
    } else if (cmd == "peek") {
        if (!(in >> a >> b))
            throw Fault("address and width required");
        auto w = num(b);
        if (w != 1 && w != 2 && w != 4)
            throw Fault("invalid width");
        std::cout << "{\"value\":" << m.peek(address(a), unsigned(w)) << "}\n";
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
        std::cout << "{\"protocol\":" << json_string(m.usb_host().recovery_protocol()) << "}\n";
    else if (cmd == "usb-end")
        m.usb_host().end();
    else if (cmd == "usb-free")
        std::cout << "{\"free_bytes\":" << m.usb_host().free_bytes() << "}\n";
    else if (cmd == "usb-list") {
        auto entries = m.usb_host().list();
        std::cout << "{\"entries\":[";
        bool first = true;
        for (auto& e : entries) {
            if (!first)
                std::cout << ',';
            first = false;
            std::cout << "{\"directory\":" << json_string(e.directory)
                      << ",\"name\":" << json_string(e.name) << ",\"size\":" << e.size << '}';
        }
        std::cout << "]}\n";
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
} // namespace
int main(int argc, char** argv) {
    try {
        if (argc < 2 || std::string_view(argv[1]) == "--help") {
            std::cerr << "usage: emu98-cli ROM [--cycles N] [--replay FILE|-] [--frame FILE] "
                         "[--strict-mmio] [--recovery] [--nor-timed] [--nor-program-cycles N] "
                         "[--nor-erase-cycles N] [--sd IMAGE|--sd-empty] [--import FILE ...] "
                         "[--large-addin]\n"
                         "Replay: snapshot-save PATH | snapshot-load PATH | snapshot-base\n";
            return argc < 2 ? 2 : 0;
        }
        std::string rom = argv[1], script, frame, sd_path;
        bool sd_empty = false;
        std::vector<StorageFile> imports;
        u64 cycles = 0;
        bool strict = false, recovery = false, large_addin = false;
        std::optional<NorProfile> nor;
        for (int i = 2; i < argc; ++i) {
            std::string a = argv[i];
            if (a == "--strict-mmio")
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
                if (a == "--cycles")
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
        const auto baseline = load(rom);
        auto image = baseline;
        if (recovery && !imports.empty())
            throw Fault("recovery cannot stage OS files");
        if (!imports.empty())
            image = Machine::stage_files(image, imports, nor.value_or(NorProfile{}),
                                         large_addin ? 768 * 1024 : 128 * 1024);
        if (sd_empty && !sd_path.empty())
            throw Fault("choose SD image or no card");
        auto m = recovery ? Machine::open_recovery(image, strict, nor.value_or(NorProfile{}))
                          : std::make_unique<Machine>(image, strict, nor);
        if (sd_empty)
            m->attach_sd({});
        else if (!sd_path.empty())
            m->attach_sd(load(sd_path, SdController::image_size));
        Session session(std::move(m), baseline);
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
