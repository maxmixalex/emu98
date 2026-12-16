#include "emu98/classpad_session.hpp"
#include "emu98/storage.hpp"
#include <sstream>

namespace emu98::classpad_bw {
namespace {
constexpr std::size_t state_bytes = 16 * 1024 * 1024;
constexpr u64 replay_cycles = 3600ULL * 30000000;
constexpr unsigned replay_resets = 64;
// Column and row in KEYSC scan order, verified with the guest Main editor.
struct MatrixKey {
    std::string_view name;
    unsigned column, row;
};
constexpr MatrixKey keys[] = {{"ON/OFF", 0, 1},   {"EXE", 1, 2},  {"+", 1, 3},   {"-", 1, 4},
                              {"*", 1, 5},        {"/", 1, 6},    {"DEL", 1, 7}, {"EXP", 2, 2},
                              {"3", 2, 3},        {"6", 2, 4},    {"9", 2, 5},   {"^", 2, 6},
                              {"CLEAR", 2, 7},    {"SET", 3, 1},  {"z", 3, 5},   {"LEFT", 3, 6},
                              {"RIGHT", 3, 7},    {".", 4, 2},    {"2", 4, 3},   {"5", 4, 4},
                              {"8", 4, 5},        {"DOWN", 4, 6}, {"UP", 4, 7},  {"0", 5, 2},
                              {"1", 5, 3},        {"4", 5, 4},    {"7", 5, 5},   {"y", 5, 6},
                              {"KEYBOARD", 5, 7}, {"MENU", 6, 1}, {"NEG", 6, 2}, {",", 6, 3},
                              {")", 6, 4},        {"(", 6, 5},    {"x", 6, 6},   {"=", 6, 7}};
std::unique_ptr<Probe> reset_board(std::span<const u8> bytes) {
    Map map{0, 0xa0000000, 0x08000000, 0x1000000, {}, true, {}};
    map.pll_seed = 0x5000;
    map.frq_seed = 0;
    map.sh7724_pfc = true;
    map.pull_seed = u8{0};
    map.rtc_hz = 30000000;
    map.pclk_hz = 14745600;
    map.follow_sleep = true;
    map.paired_pen = true;
    map.s29gl256p = true;
    map.nor_x16 = true;
    map.nor_buffer_start = u32(ClassPadSession::region_bytes);
    auto p = std::make_unique<Probe>(Model::cp330_plus, bytes, map);
    for (char port : std::string_view("RUQL"))
        p->gpio_inputs(port, 255, 255);
    for (unsigned i = 0; i < 4; ++i)
        p->adc_input(i, i == 2 ? 453 : 0);
    return p;
}
} // namespace
bool ClassPadSession::recognizes(std::span<const u8> image) {
    return image_size(image.size()) &&
           sha256(image.first(region_bytes)) ==
               "bf54256d1a578490d7c30992d39534170f1568bc504cac8c98b7662ec863fc51";
}
ClassPadSession::ClassPadSession(std::vector<u8> image) : initial_(std::move(image)) {
    if (!recognizes(initial_))
        throw Fault("Expected ClassPad 330 Plus 3.10.7000 region or matching flash");
    initial_.resize(flash_bytes, 255);
    digest_ = sha256(initial_);
    board_ = reset_board(initial_);
}
void ClassPadSession::execute(u64 cycles, const std::set<u32>& stops) {
    const auto result = board_->run(cycles, stops);
    if (result.stop == Stop::bus || result.stop == Stop::cpu_fault) {
        std::ostringstream message;
        message << result.detail << " at PC 0x" << std::hex << result.instruction_pc;
        if (result.bus)
            message << ", address 0x" << result.bus->address;
        throw Fault(message.str());
    }
}
void ClassPadSession::run(u64 cycles) {
    execute(cycles, breakpoints);
}
void ClassPadSession::step() {
    execute(1, {});
}
void ClassPadSession::cold_restart() {
    auto next = reset_board(board_->flash_image());
    events_.push_back({board_->cpu().cycles, 'R', 0, 0});
    held_.clear();
    sectors_ = 0;
    board_ = std::move(next);
}
void ClassPadSession::pen(unsigned x, unsigned y, bool move) {
    if (x >= lcd_width || y >= panel_height)
        throw Fault("Point outside 160x270 digitizer");
    auto& digitizer = board_->digitizer();
    if (move != digitizer.state().down)
        throw Fault("Invalid pen transition");
    events_.push_back({board_->cpu().cycles, move ? 'M' : 'D', x, y});
    digitizer.contact(u16(6554 + x * 52427 / (lcd_width - 1)),
                      u16(6554 + y * 52427 / (panel_height - 1)), true);
}
void ClassPadSession::release() {
    if (board_->digitizer().state().down) {
        events_.push_back({board_->cpu().cycles, 'U', 0, 0});
        board_->digitizer().cancel();
    }
}
void ClassPadSession::matrix(unsigned index, bool down) {
    if (index >= std::size(keys))
        throw Fault("Invalid ClassPad matrix event");
    if (held_.contains(index) == down)
        return;
    if (down)
        held_.insert(index);
    else
        held_.erase(index);
    events_.push_back({board_->cpu().cycles, 'K', index, unsigned(down)});
    board_->key_matrix(keys[index].row, keys[index].column, down);
}
void ClassPadSession::release_all() {
    release();
    while (!held_.empty())
        matrix(*held_.begin(), false);
}
void ClassPadSession::key(std::string_view name, std::string_view action) {
    for (unsigned i = 0; i < std::size(keys); ++i)
        if (keys[i].name == name) {
            if (action == "tap") {
                matrix(i, true);
                run(3600000);
                matrix(i, false);
                run(5400000);
            } else if (action == "down" || action == "up")
                matrix(i, action == "down");
            else
                throw Fault("Invalid key action");
            return;
        }
    throw Fault("Unknown ClassPad key");
}
void ClassPadSession::tap(unsigned x, unsigned y) {
    pen(x, y);
    run(3600000);
    release();
    run(5400000);
}
std::string ClassPadSession::status_json() const {
    const auto& cpu = board_->cpu();
    std::ostringstream out;
    out << R"({"profile":")" << profile << R"(","cycles":)" << cpu.cycles << R"(,"pc":)" << cpu.pc
        << R"(,"sr":)" << cpu.sr << R"(,"idle":)" << cpu.idle << R"(,"interrupts":)"
        << cpu.interrupts << R"(,"exceptions":)" << cpu.exceptions << R"(,"illegal":)"
        << cpu.illegal << R"(,"sleeping":)" << std::boolalpha << cpu.sleeping << R"(,"breakpoint":)"
        << breakpoints.contains(cpu.pc) << R"(,"pen_down":)" << board_->digitizer().state().down
        << R"(,"usb_attached":)" << board_->usb_attached() << R"(,"usb_ready":)"
        << board_->usb_ready() << R"(,"usb_sectors":)" << sectors_ << R"(,"panel_writes":)"
        << board_->panel_writes() << R"(,"nor_programs":)" << board_->nor_programs()
        << R"(,"nor_erases":)" << board_->nor_erases() << R"(,"registers":[)";
    for (unsigned i = 0; i < 16; ++i)
        out << (i ? "," : "") << cpu.r[i];
    out << R"(],"held_keys":[)";
    for (const auto index : held_)
        out << (index == *held_.begin() ? "" : ",") << '"' << keys[index].name << '"';
    out << "]}";
    return out.str();
}
// Store external events at guest cycle boundaries, never host pointers, padding or ROM bytes.
std::vector<u8> ClassPadSession::snapshot() const {
    std::ostringstream out;
    out << "E98CP1 " << digest_ << '\n';
    u64 remaining = replay_cycles;
    unsigned resets = 0;
    for (const auto& e : events_) {
        if (e.type == 'R') {
            if (e.cycle > remaining || ++resets > replay_resets)
                throw Fault("ClassPad snapshot replay limit exceeded");
            remaining -= e.cycle;
        }
        out << e.cycle << ' ' << e.type << ' ' << e.x << ' ' << e.y;
        if (!e.payload.empty())
            out << ' ' << e.payload;
        out << '\n';
    }
    if (board_->cpu().cycles > remaining)
        throw Fault("ClassPad snapshot replay limit exceeded");
    out << board_->cpu().cycles << " END\n";
    auto body = out.str();
    std::vector<u8> bytes(body.begin(), body.end());
    const auto hash = sha256(bytes);
    if (bytes.size() > state_bytes - hash.size())
        throw Fault("ClassPad snapshot size limit exceeded");
    bytes.insert(bytes.end(), hash.begin(), hash.end());
    return bytes;
}
void ClassPadSession::restore(std::span<const u8> bytes) {
    if (bytes.size() < 64 || bytes.size() > state_bytes)
        throw Fault("Invalid ClassPad state size");
    const auto body = bytes.first(bytes.size() - 64);
    if (sha256(body) != std::string(bytes.end() - 64, bytes.end()))
        throw Fault("ClassPad state checksum mismatch");
    std::istringstream in(std::string(body.begin(), body.end()));
    std::string tag, base;
    if (!(in >> tag >> base) || tag != "E98CP1" || base != digest_)
        throw Fault("ClassPad state baseline mismatch");
    ClassPadSession candidate(initial_);
    // Failed replay discards the candidate, so sector requests share this checkpoint.
    candidate.transferring_ = true;
    u64 cycle = 0, total = 0;
    unsigned x = 0, y = 0, resets = 0;
    for (;;) {
        if (!(in >> cycle >> tag) || cycle < candidate.board().cpu().cycles ||
            cycle > replay_cycles - total)
            throw Fault("Invalid ClassPad event clock");
        candidate.run(cycle - candidate.board().cpu().cycles);
        if (tag == "END")
            break;
        if (!(in >> x >> y))
            throw Fault("Missing ClassPad event data");
        if (tag == "D" || tag == "M")
            candidate.pen(x, y, tag == "M");
        else if (tag == "K" && y <= 1)
            candidate.matrix(x, y != 0);
        else if (tag == "C" && x <= 1)
            candidate.usb_connect(x != 0);
        else if (tag == "E")
            candidate.usb_enumerate();
        else if (tag == "B")
            candidate.usb_read(x);
        else if (tag == "W") {
            std::string payload;
            if (!(in >> payload))
                throw Fault("Missing USB sector");
            candidate.usb_write(x, payload);
        } else if (tag == "J")
            candidate.usb_eject();
        else if (tag == "U")
            candidate.release();
        else if (tag == "R" && ++resets <= replay_resets) {
            total += cycle;
            candidate.cold_restart();
        } else
            throw Fault("Invalid ClassPad event");
    }
    if (in >> tag)
        throw Fault("Trailing ClassPad state data");
    board_.swap(candidate.board_);
    held_.swap(candidate.held_);
    sectors_ = candidate.sectors_;
    events_.swap(candidate.events_);
}
} // namespace emu98::classpad_bw
