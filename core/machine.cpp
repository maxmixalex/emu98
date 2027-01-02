// Native mono machine and bus, using the archived 0.34 implementation as a
// behavioral reference. MIT notices for that lineage are in licenses/.
#include "emu98/machine.hpp"
#include "emu98/keymap.hpp"
#include <algorithm>
#include <cctype>
#include <chrono>
#include <iomanip>
#include <limits>
#include <sstream>
namespace emu98 {
namespace {
constexpr u32 mask(unsigned n) {
    return n == 4 ? 0xffffffffu : (1u << (8 * n)) - 1;
}
std::string hex(u32 a) {
    std::ostringstream s;
    s << std::hex << std::setw(8) << std::setfill('0') << a;
    return s.str();
}
void write_source(std::ostringstream& s, const std::string& source) {
    s << '"';
    for (char c : source) {
        if (c == '"' || c == '\\')
            s << '\\' << c;
        else if (static_cast<unsigned char>(c) < 0x20)
            s << "\\u" << hex(u32(c)).substr(4);
        else
            s << c;
    }
    s << '"';
}
struct IrqMap {
    u32 event;
    unsigned pri, shift, maskidx, bit;
};
constexpr IrqMap irqmap[] = {
    {0x400, 0, 12, 4, 0x10}, {0x420, 0, 8, 4, 0x20}, {0x440, 0, 4, 4, 0x40}, {0x9e0, 9, 12, 6, 8},
    {0xc20, 6, 8, 5, 2},     {0xc40, 6, 4, 5, 4},    {0x900, 4, 4, 2, 1},    {0xd00, 8, 12, 6, 16},
    {0xfa0, 11, 12, 8, 2},   {0x800, 4, 12, 1, 1},   {0x820, 4, 12, 1, 2},   {0x840, 4, 12, 1, 4},
    {0x860, 4, 12, 1, 8},    {0xb80, 5, 8, 5, 16},   {0xba0, 5, 8, 5, 32},   {0xaa0, 10, 12, 10, 2},
    {0xa80, 10, 12, 10, 1},  {0xac0, 10, 12, 10, 4}, {0xa20, 5, 4, 9, 2},    {0xbe0, 5, 12, 5, 128},
    {0x560, 1, 12, 4, 8},    {0xc00, 6, 12, 5, 1}};
constexpr u32 sh4a_dmaor = 0xfe008060;
constexpr std::array<u32, 6> sh4a_dma_channels{0xfe008020, 0xfe008030, 0xfe008040,
                                               0xfe008050, 0xfe008070, 0xfe008080};
constexpr std::array<u32, 6> sh4a_dma_events{0x800, 0x820, 0x840, 0x860, 0xb80, 0xba0};
constexpr u32 regblock[] = {0xa4050000, 0xa4080000, 0xa4140000, 0xa4150000, 0xa4490000, 0xa44a0000,
                            0xa44b0000, 0xa44d0000, 0xa4520000, 0xa4610000, 0xa4cb0000, 0xfec10000,
                            0xfe008000, 0xff000000, 0xff200000, 0xff2f0000};
u32 mmio_alias(u32 a) {
    if (a >= 0xe0000000)
        return a;
    return (a & 0x1fffffff) | 0xa0000000;
}
const MachineProfile& runnable_profile(std::string_view id) {
    const auto& profile = find_profile(id);
    if (!profile.execution_supported || profile.id == giii_sh4a_research.id)
        throw Fault("Use Machine::open_image to select the GIII board and timed NOR");
    return profile;
}
} // namespace
Machine::Machine(std::span<const u8> rom, bool strict, std::optional<NorProfile> nor,
                 std::string_view profile_id)
    : Machine(rom, strict, std::move(nor), false, profile_id) {}
Machine::Machine(std::span<const u8> rom, bool strict, std::optional<NorProfile> nor,
                 bool known_model, std::string_view profile_id)
    : Machine(rom, strict, std::move(nor), known_model, runnable_profile(profile_id)) {}
Machine::Machine(std::span<const u8> rom, bool strict, std::optional<NorProfile> nor,
                 bool known_model, const MachineProfile& model)
    : profile(board_defaults(model, rom)), board(identify_board(rom)), memory_(rom, profile),
      strict_(strict) {
    if (rom.size() != profile.flash_bytes || (!known_model && !matches_profile(rom, profile)))
        throw Fault("Expected a full flash image matching the selected machine profile "
                    "(use --profiles to list experimental SH3 models)");
    if (profile.id == giii_sh4a_research.id)
        ml_lcd_.emplace();
    // Nominal board pin voltages in 10-bit ADC codes until calibrated.
    analog_.fill(profile.architecture == CpuArchitecture::sh3 ? 576u : 453u);
    if (profile.battery_adc)
        analog_.at(profile.battery_channel) = profile.battery_adc;
    if (nor)
        timed_nor_.emplace(std::move(*nor), profile.flash_bytes);
    serial_ =
        std::make_unique<Scif>(profile.model_ips, profile.architecture == CpuArchitecture::sh3);
    // Standard TMU only. TCOR and TCNT power up with all bits set
    // (SH7705 sec. 12.3 and SH7724 sec. 20.2).
    for (auto& t : tmu_)
        t.reload = t.counter = 0xffffffffu;
    cpu.pc = profile.reset_pc;
    ipr_[1] = 0xc000;
    ipr_[5] = 0xd000;
    ipr_[10] = 0x8000;
    regs_[0xa4150000] = 0x0f011112;
    sync_serial_clock();
    if (profile.architecture == CpuArchitecture::sh3) {
        ipr_.fill(0);
    }
}
std::unique_ptr<Machine> Machine::open_image(std::span<const u8> image, bool strict,
                                             std::optional<NorProfile> nor,
                                             std::string_view profile_id) {
    if (legacy_prefix_size(image.size()))
        return open_image(expand_legacy_prefix(image), strict, std::move(nor), profile_id);
    if (matches_profile(image, giii_sh4a_research)) {
        if (!profile_id.empty() && profile_id != giii_sh4a_research.id)
            throw Fault("GIII image does not match the selected profile");
        if (nor)
            throw Fault("GIII selects its own timed NOR");
        return open_giii_research(image);
    }
    const auto identity = identify_rom(image);
    (void)runnable_profile(identity.profile_id);
    if (profile_id.empty())
        profile_id = identity.profile_id;
    const auto& selected = find_profile(profile_id);
    if ((selected.architecture == CpuArchitecture::sh3 ||
         identity.board == BoardVariant::fd10_pro) &&
        !nor)
        nor.emplace();
    return std::make_unique<Machine>(image, strict, std::move(nor), profile_id);
}
std::vector<u8> Machine::create_giii_image(std::span<const u8> prefix) {
    if (prefix.size() != giii_firmware_bytes)
        throw Fault("Expected an uninitialized GIII firmware prefix");
    (void)giii_research_model(prefix);
    const auto slot = prefix.subspan(0xffd0, 32);
    if (!std::ranges::all_of(slot, [](u8 byte) { return byte == 0xff; }))
        throw Fault("Refusing to replace an existing GIII unit record");
    // Only the erased unit record is populated. Both checksum ranges are unchanged.
    std::vector<u8> image(prefix.begin(), prefix.end());
    std::copy_n("EMU98SIM", 8, image.begin() + 0xffd0);
    image.resize(giii_sh4a_research.flash_bytes, 0xff);
    return image;
}
std::unique_ptr<Machine> Machine::open_graph35e2_research(std::span<const u8> image) {
    return open_giii_research(image, GiiiResearchBoard::graph35e2);
}
std::unique_ptr<Machine> Machine::open_giii_research(std::span<const u8> image,
                                                     std::optional<GiiiResearchBoard> requested,
                                                     std::optional<u8> port_q, NorSpeed speed) {
    auto [board, model] = giii_research_model(image);
    if (port_q && *port_q != model.port_q_inputs) {
        if (!valid_giii_q(board, *port_q))
            throw Fault("Invalid GIII board input calibration");
        model.port_q_inputs = *port_q;
    }
    if (requested && *requested != board)
        throw Fault("GIII firmware does not match the selected board");
    // S29GL064S model 04, datasheet reference only, not a captured chip dump.
    NorIdentification id;
    id.source = "S29GL064S model 04 rev K, datasheet reference";
    id.cfi = {0x51, 0x52, 0x59, 0x02, 0x00, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x27, 0x36,
              0x00, 0x00, 0x08, 0x08, 0x09, 0x10, 0x03, 0x03, 0x01, 0x00, 0x17, 0x02, 0x00,
              0x08, 0x00, 0x02, 0x07, 0x00, 0x20, 0x00, 0x7e, 0x00, 0x00, 0x01};
    id.autoselect = {
        {0u, u16{0x0001}}, {1u, u16{0x227e}}, {0x0eu, u16{0x2210}}, {0x0fu, u16{0x2200}}};
    NorProfile nor;
    nor.identification = std::move(id);
    // Ordinary sessions and the SDK retain the historical single-word
    // budget. Scale the *whole* GL-S timing curve by the same ratio.
    const auto hz =
        speed == NorSpeed::datasheet ? model.model_ips : nor.program_cycles * 1000000 / 150;
    nor.use_gl064s_timings(u32(hz));
    std::vector<u8> scratch(image.begin(), image.end());
    scratch.resize(model.flash_bytes, 0xff);
    auto m = std::unique_ptr<Machine>(new Machine(scratch, true, std::move(nor), true, model));
    m->enable_usb(); // On-chip controller present, no host cable.
    return m;
}
std::unique_ptr<Machine> Machine::open_recovery(std::span<const u8> image, bool strict,
                                                NorProfile nor) {
    if (!matches_reference_bootcode(image))
        throw Fault("recovery requires the validated intact SH4A Bootcode fingerprint");
    return std::unique_ptr<Machine>(new Machine(image, strict, std::move(nor), true, gii_sh4a.id));
}
void Machine::set_breakpoint(u32 addr) {
    if (addr & 1u)
        throw Fault("Breakpoint must be halfword-aligned");
    clear_breakpoint();
    breakpoint_ = addr;
    has_breakpoint_ = true;
}
void Machine::add_breakpoint(u32 addr) {
    if (addr & 1u)
        throw Fault("Breakpoint must be halfword-aligned");
    if (!has_breakpoint_) {
        set_breakpoint(addr);
        return;
    }
    if (addr == breakpoint_)
        return;
    const auto pos = std::lower_bound(extra_breakpoints_.begin(), extra_breakpoints_.end(), addr);
    if (pos != extra_breakpoints_.end() && *pos == addr)
        return;
    if (extra_breakpoints_.size() >= 255)
        throw Fault("Breakpoint limit reached (256)");
    extra_breakpoints_.insert(pos, addr);
}
void Machine::remove_breakpoint(u32 addr) {
    if (!has_breakpoint_)
        return;
    if (addr == breakpoint_) {
        if (extra_breakpoints_.empty())
            clear_breakpoint();
        else {
            breakpoint_ = extra_breakpoints_.front();
            extra_breakpoints_.erase(extra_breakpoints_.begin());
        }
    } else {
        const auto pos =
            std::lower_bound(extra_breakpoints_.begin(), extra_breakpoints_.end(), addr);
        if (pos != extra_breakpoints_.end() && *pos == addr)
            extra_breakpoints_.erase(pos);
    }
}
void Machine::clear_breakpoint() noexcept {
    has_breakpoint_ = false;
    extra_breakpoints_.clear();
}
std::vector<u32> Machine::breakpoints() const {
    if (!has_breakpoint_)
        return {};
    auto result = extra_breakpoints_;
    result.push_back(breakpoint_);
    std::ranges::sort(result);
    return result;
}
void Machine::add_watchpoint(Watchpoint point) {
    if (!point.size || u64(point.address) + point.size > (u64{1} << 32) ||
        (point.access != WatchAccess::read && point.access != WatchAccess::write &&
         point.access != WatchAccess::access))
        throw Fault("Invalid watchpoint range or access mode");
    if (std::ranges::find(watchpoints_, point) != watchpoints_.end())
        return;
    if (watchpoints_.size() >= 64)
        throw Fault("Watchpoint limit reached (64)");
    watchpoints_.push_back(point);
}
static bool watches(const Watchpoint& point, u32 address, unsigned width, WatchAccess access) {
    return (u8(point.access) & u8(access)) && u64(address) < u64(point.address) + point.size &&
           u64(point.address) < u64(address) + width;
}
void Machine::remove_watchpoint(std::size_t index) {
    if (index >= watchpoints_.size())
        throw Fault("Invalid watchpoint index");
    watchpoints_.erase(watchpoints_.begin() + std::ptrdiff_t(index));
    if (watch_hit_ && std::ranges::none_of(watchpoints_, [this](const Watchpoint& p) {
            return watches(p, watch_hit_->address, watch_hit_->width, watch_hit_->access);
        }))
        clear_watchpoint_hit();
}
void Machine::clear_watchpoints() noexcept {
    watchpoints_.clear();
    clear_watchpoint_hit();
}
void Machine::observe_access(u32 pc, u32 address, unsigned width, u32 value, WatchAccess access) {
    if (watch_hit_)
        return; // Stop at the first matching access in this atomic instruction.
    for (const auto& point : watchpoints_) {
        if (watches(point, address, width, access)) {
            watch_hit_ = WatchpointHit{pc, address, width, value, access};
            return;
        }
    }
}
u32 Machine::port_q_data() const {
    // SH7305 PQDR: board straps are visible only in GPIO input modes.
    // The GII default is Q0-high; the verified 801A/B Graph35 board is Q0-low.
    // Preserve output latches and peripheral-function bits; no OS identity check.
    u32 input_mask = 0;
    const auto control = reg(0xa405011a);
    for (unsigned pin = 0; pin < 8; ++pin) {
        if ((control >> (2 * pin)) & 2u)
            input_mask |= 1u << pin;
    }
    const u32 levels = board == BoardVariant::graph35e ? 0u : profile.port_q_inputs;
    return ((reg(0xa405013a) & ~input_mask) | (levels & input_mask)) & 0xffu;
}

u32 Machine::reg(u32 a, u32 fallback) const {
    auto i = regs_.find(a);
    return i == regs_.end() ? fallback : i->second;
}
u32 Machine::translate(u32 a, bool write, bool instruction) {
    if (!mmu_.translates(a))
        return a;
    if (profile.architecture == CpuArchitecture::sh3)
        return sh3_translate(a, write);
    auto& control = regs_.at(0xff000010);
    const auto advance_urc = [&] {
        // Compare after increment. Software can seed URC above URB, in
        // which case it must reach 63 before wrapping (sec. 7.2.5).
        const auto next = ((control >> 10) + 1) & 63u;
        const auto boundary = (control >> 18) & 63u;
        control = (control & ~0xfc00u) | (next == boundary ? 0u : next << 10);
    };
    u32 result;
    try {
        result = mmu_.translate(a, write, (cpu.sr & MD) != 0, reg(0xff000000), control);
    } catch (const MmuFault&) {
        if (issuing_)
            advance_urc();
        throw;
    }
    // Host probes are side-effect free. Guest data accesses always use
    // the UTLB. Instruction fetches only use it on an ITLB miss.
    if (issuing_ && (!instruction || mmu_.instruction_miss(&control))) {
        advance_urc();
        if (instruction && bus_.bus_hz) {
            ++bus_stats_.itlb_fills;
            bus_stats_.stalls += bus_.itlb_refill;
            wait_cycles_ += bus_.itlb_refill;
        }
    }
    return result;
}
void Machine::load_tlb() {
    if (profile.architecture == CpuArchitecture::sh3) {
        const auto control = reg(0xffffffe0), pteh = reg(0xfffffff0), ptel = reg(0xfffffff4);
        const u32 set = ((pteh >> 12) ^ ((control & 2u) ? pteh : 0u)) & 31u;
        const u32 offset = (set << 12) | (((control >> 4) & 3u) << 8);
        regs_[0xf2000000 | offset] = (pteh & 0xfffe0cffu) | (ptel & 0x100u);
        regs_[0xf3000000 | offset] = ptel & 0x1ffffc7eu;
        return;
    }
    mmu_.load_entry(reg(0xff000010), reg(0xff000000), reg(0xff000004), reg(0xff000034));
}
u32 Machine::peek(u32 a, unsigned n) const {
    if (const auto value = memory_.peek(a, n))
        return *value;
    throw Fault("peek supports mapped array memory only: " + hex(a));
}
u32 Machine::read(u32 a, unsigned n) {
    return data_read(a, n, false);
}
u32 Machine::data_read(u32 va, unsigned n, bool instruction) {
    MemoryBus::check_width(n);
    const auto a = translate(va, false, instruction);
    if (a < 0xe0000000) {
        const auto physical = MemoryBus::physical(a);
        if (ccr_ && cacheable(va, physical, instruction))
            return cached_read(va, physical, n, instruction);
        if (bus_.bus_hz)
            transfer_bus(physical, n);
    }
    if (const auto value = memory_.read_ram(a, n))
        return *value;
    if (a >= 0xe0000000 || (a >= 0xa4000000 && a < 0xc0000000)) {
        const auto value = read_mmio(a, n);
        if (trace_pc_)
            record_port(a, n, value, false);
        return value;
    }
    const auto p = MemoryBus::physical(a);
    if (p < 0x08000000)
        return flash_read(p, n);
    throw Fault("unmapped memory read: " + hex(a));
}
void Machine::write(u32 a, unsigned n, u32 v) {
    MemoryBus::check_width(n);
    v &= mask(n);
    const auto va = a;
    a = translate(a, true);
    if (a < 0xe0000000) {
        const auto physical = MemoryBus::physical(a);
        if (ccr_ && cacheable(va, physical, false) && cached_write(va, physical, n, v))
            return;
        if (bus_.bus_hz)
            transfer_bus(physical, n);
    }
    if (memory_.write_ram(a, n, v)) {
        if (!freezes_.empty())
            apply_memory_freezes();
        return;
    }
    if (a >= 0xe0000000 || (a >= 0xa4000000 && a < 0xc0000000)) {
        write_mmio(a, n, v);
        if (trace_pc_)
            record_port(a, n, v, true);
        return;
    }
    const auto p = MemoryBus::physical(a);
    if (p < 0x08000000) {
        flash_write(p, n, v);
        return;
    }
    throw Fault("unmapped memory write: " + hex(a));
}
u16 Machine::fetch(u32 a) {
    if (audit_boot_) {
        ++boot_fetches_;
        if (!boot_outside_ && (a < 0xa0000000 || a >= 0xa0010000))
            boot_outside_ = a;
    }
    if (!mmu_.enabled() && a < 0xa4000000 && !bus_.bus_hz &&
        (a >= 0xa0000000 ||
         !(ccr_ & (profile.architecture == CpuArchitecture::sh3 ? 1u : 0x100u)))) {
        const auto p = a & 0x1fffffff;
        if (p + 2 <= memory_.flash_.size())
            return timed_nor_ ? u16(flash_read(p, 2, true))
                              : u16((u16(memory_.flash_[p]) << 8) | memory_.flash_[p + 1]);
        if (const auto value = memory_.fetch_ram(p))
            return *value;
    }
    return u16(data_read(a, 2, true));
}
void Machine::finish_erase() {
    if (!erase_end_ || cpu.cycles < erase_end_)
        return;
    std::fill_n(memory_.flash_.begin() + nor_sector_, profile.sector_bytes, u8{0xff});
    ++flash_change_count_;
    erase_end_ = 0;
}
u32 Machine::flash_read(u32 a, unsigned n, bool) {
    if (u64(a) + n > memory_.flash_.size())
        return mask(n);
    if (timed_nor_)
        return timed_nor_->read(memory_.flash_, a, n, cpu.cycles);
    if (erase_end_ && (a & ~(profile.sector_bytes - 1)) == nor_sector_) {
        erase_toggle_ ^= 0x44;
        return (8 | erase_toggle_) * (0x01010101u >> ((4 - n) * 8));
    }
    return MemoryBus::read_be(std::span<const u8>(memory_.flash_).subspan(a, n));
}
void Machine::flash_program(u32 a, unsigned n, u32 v) {
    if (u64(a) + n > memory_.flash_.size())
        return;
    for (unsigned i = 0; i < n; ++i) {
        auto& byte = memory_.flash_[a + i];
        const auto next = u8(byte & u8(v >> (8 * (n - i - 1))));
        if (byte != next) {
            byte = next;
            ++flash_change_count_;
        }
    }
}
void Machine::flash_write(u32 a, unsigned n, u32 v) {
    if (timed_nor_) {
        timed_nor_->write(memory_.flash_, a, n, v, cpu.cycles);
        dirty_ = true;
        return;
    }
    if (erase_end_)
        return;
    // The compatibility path is also x16. Do not interpret
    // a byte/long store or the low byte of an unrelated word as a command.
    const auto sector = a & ~(profile.sector_bytes - 1);
    const bool buffering =
        nor_ == Nor::buffer_count || nor_ == Nor::buffer_data || nor_ == Nor::buffer_confirm;
    if (n != 2 || (a & 1u) || a >= memory_.flash_.size() || (buffering && sector != nor_sector_)) {
        nor_ = Nor::idle;
        buffer_.clear();
        buffer_left_ = 0;
        return;
    }
    const auto off = a & 0xfff, cmd = v & 65535;
    const bool aa = off == 0xaaa && cmd == 0xaa, bb = off == 0x554 && cmd == 0x55;
    switch (nor_) {
    case Nor::idle:
        if (aa)
            nor_ = Nor::unlock1;
        break;
    case Nor::unlock1:
        nor_ = bb ? Nor::unlock2 : Nor::idle;
        break;
    case Nor::unlock2:
        if (off == 0xaaa && cmd == 0xa0)
            nor_ = Nor::program;
        else if (off == 0xaaa && cmd == 0x80)
            nor_ = Nor::erase1;
        else if (off == 0xaaa && n == 2 && v == 0x20)
            nor_ = Nor::bypass;
        else if (cmd == 0x25) {
            nor_sector_ = sector;
            buffer_.clear();
            nor_ = Nor::buffer_count;
        } else
            nor_ = Nor::idle;
        break;
    case Nor::bypass:
        if (n == 2 && v == 0xa0)
            nor_ = Nor::bypass_program;
        else if (n == 2 && v == 0x90)
            nor_ = Nor::bypass_exit;
        else if (n == 2 && v == 0xf0)
            nor_ = Nor::idle;
        break;
    case Nor::bypass_program:
        flash_program(a, n, v);
        nor_ = Nor::bypass;
        break;
    case Nor::bypass_exit:
        if (n == 2 && v == 0)
            nor_ = Nor::idle;
        break;
    case Nor::program:
        flash_program(a, n, v);
        nor_ = Nor::idle;
        break;
    case Nor::erase1:
        nor_ = aa ? Nor::erase2 : Nor::idle;
        break;
    case Nor::erase2:
        nor_ = bb ? Nor::erase3 : Nor::idle;
        break;
    case Nor::erase3:
        if (cmd == 0x30) {
            nor_sector_ = a & ~(profile.sector_bytes - 1);
            if (u64(nor_sector_) + profile.sector_bytes <= memory_.flash_.size()) {
                if (cpu.cycles > std::numeric_limits<u64>::max() - 4096)
                    throw Fault("NOR deadline overflow");
                erase_end_ = cpu.cycles + 4096;
                dirty_ = true;
            }
        } else if (off == 0xaaa && cmd == 0x10) {
            std::fill(memory_.flash_.begin(), memory_.flash_.end(), u8{0xff});
            ++flash_change_count_;
        }
        nor_ = Nor::idle;
        break;
    case Nor::buffer_count:
        // No chip-specific page size is known in compatibility mode.
        if (v >= profile.sector_bytes / 2) {
            nor_ = Nor::idle;
            break;
        }
        buffer_left_ = v + 1;
        nor_ = Nor::buffer_data;
        break;
    case Nor::buffer_data:
        buffer_.push_back({a, n, v});
        if (!--buffer_left_)
            nor_ = Nor::buffer_confirm;
        break;
    case Nor::buffer_confirm:
        if (cmd == 0x29 && std::ranges::all_of(buffer_, [&](const FlashWord& w) {
                return w.bytes == 2 && !(w.addr & 1u) &&
                       (w.addr & ~(profile.sector_bytes - 1)) == sector;
            }))
            for (auto w : buffer_)
                flash_program(w.addr, w.bytes, w.value);
        buffer_.clear();
        nor_ = Nor::idle;
        break;
    }
}
int Machine::irq_priority(u32 event, bool& masked) const {
    if (profile.architecture == CpuArchitecture::sh3) {
        masked = false;
        // SH7705-compatible ADC and CASIO's custom RTC-clock timer.
        if (event >= 0x400 && event <= 0x440 && !(event & 0x1fu))
            return int((reg(0xfffffee2) >> (12u - (event - 0x400) / 8u)) & 15u);
        if (event == 0x480 || event == 0x4a0 || event == 0x4c0)
            return int(reg(0xfffffee2) & 15u);
        if (event == 0x700)
            return int((reg(0xa4000018) >> 12) & 15u);
        if (event >= 0x800 && event <= 0x860 && !(event & 0x1fu))
            return int((reg(0xa400001a) >> 12) & 15u);
        if (event == 0x900 || event == 0x920 || event == 0x960)
            return int((reg(0xa400001a) >> 4) & 15u);
        if (event == 0x980)
            return int(reg(0xa400001a) & 15u);
        if (event == 0xa20 || event == 0xa40)
            return int((reg(0xa4080000) >> 4) & 15u);
        if (event == 0xf00)
            return int(reg(0xa4080000) & 15u);
        return 0;
    }
    for (auto x : irqmap)
        if (x.event == event) {
            masked = (imr_[x.maskidx] & x.bit) != 0;
            return (ipr_[x.pri] >> x.shift) & 15;
        }
    masked = false;
    return -1;
}
void Machine::request_irq(u32 event, u32 level) {
    bool m;
    int p = irq_priority(event, m);
    if (!m && p != 0)
        raise_irq(event, level ? level : p > 0 ? u32(p) : 8);
}
void Machine::sync_irq_source(u32 event, bool asserted) {
    if (asserted)
        request_irq(event, 0);
    else
        std::erase_if(pending_, [event](const auto& p) { return p.event == event; });
}
u32 Machine::key_data(unsigned w) const {
    u32 cols = reg(0xa44b001a, 0xfff), rows = reg(0xa44b001c, 255) & 255, m = 0;
    if (cols & (1u << (2 * w)))
        m |= rows;
    if (cols & (2u << (2 * w)))
        m |= rows << 8;
    return keys_[w] & m;
}
void Machine::key_matrix(unsigned row, unsigned col, bool down) {
    if (row >= 8 || col >= (profile.architecture == CpuArchitecture::sh3 ? 10u : 12u))
        throw Fault("key outside matrix");
    auto& w = keys_[col / 2];
    u16 m = u16(1u << (row + 8 * (col % 2)));
    if (down) {
        if (std::none_of(keys_.begin(), keys_.end(), [](auto v) { return v != 0; }))
            scan_next_ = 0;
        w |= m;
    } else
        w &= ~m;
    dirty_ = true;
}
void Machine::key(std::string_view name, std::string_view action) {
    std::string k(name);
    for (auto& c : k)
        c = char(std::toupper(static_cast<unsigned char>(c)));
    if (action == "release-all") {
        keys_.fill(0);
        tap_queue_.clear();
        tap_active_ = 0;
        tap_next_ = tap_release_ = 0;
        key_down_at_.clear();
        key_release_at_.clear();
        dirty_ = true;
        return;
    }
    constexpr u8 letters[] = {0x61, 0x62, 0x63, 0x64, 0x65, 0x66, 0x51, 0x52, 0x53,
                              0x54, 0x55, 0x56, 0x41, 0x42, 0x43, 0x31, 0x32, 0x33,
                              0x34, 0x35, 0x21, 0x22, 0x23, 0x24, 0x25, 0x11};
    if (k.size() == 1 && k[0] >= 'A' && k[0] <= 'Z') {
        if (board == BoardVariant::fd10_pro)
            throw Fault("Select letters from the FD10 ALPHA menu");
        if (action != "tap")
            throw Fault("letters require tap");
        tap_queue_.push_back(physical_key_code(profile.id, 0x71));
        tap_queue_.push_back(physical_key_code(profile.id, letters[k[0] - 'A']));
        dirty_ = true;
        return;
    }
    const auto bindings =
        key_bindings(board == BoardVariant::fd10_pro ? "fx-fd10-pro" : profile.id);
    const auto it = std::ranges::find(bindings, k, &KeyBinding::name);
    if (it == bindings.end())
        throw Fault("unknown key: " + k);
    const u8 code = it->code;
    if (action == "tap")
        tap_queue_.push_back(code);
    else if (action == "down" || action == "press") {
        // Physical input may repeat. Automation owns each contact until
        // release and must never silently take over a previous press.
        if (action == "press" && key_down_at_.contains(code))
            throw Fault("Key already held: " + k);
        key_release_at_.erase(code);
        key_down_at_.try_emplace(code, cpu.cycles);
        key_matrix(7 - (code & 15), code >> 4, true);
    } else if (action == "release") {
        if (!key_down_at_.erase(code))
            throw Fault("Key not held: " + k);
        key_release_at_.erase(code);
        if (code != tap_active_)
            key_matrix(7 - (code & 15), code >> 4, false);
    } else if (action == "up") {
        auto j = key_down_at_.find(code);
        if (j != key_down_at_.end() &&
            cpu.cycles < j->second + profile.tap_scans * profile.scan_period())
            key_release_at_[code] = j->second + profile.tap_scans * profile.scan_period();
        else if (code != tap_active_ && !key_release_at_.contains(code))
            key_matrix(7 - (code & 15), code >> 4, false);
        key_down_at_.erase(code);
    } else
        throw Fault("unknown key action");
    dirty_ = true;
}
void Machine::scan_keys() {
    if (cpu.cycles < scan_next_)
        return;
    scan_next_ = cpu.cycles + profile.scan_period();
    bool held = false;
    for (unsigned w = 0; w < 6; ++w)
        held |= key_data(w) != 0;
    if (!(key_ctrl_ & 0x8000) || !key_mode_) {
        was_held_ = held;
        return;
    }
    if (held && !was_held_)
        key_flags_ |= 8;
    if (held)
        scan_left_ = 2;
    if ((key_mode_ & 0x800) || ((key_mode_ & 0x200) && (held || scan_left_))) {
        key_flags_ |= 2;
        if (!held && scan_left_)
            --scan_left_;
    }
    was_held_ = held;
}
void Machine::drive_keys() {
    for (auto i = key_release_at_.begin(); i != key_release_at_.end();) {
        if (cpu.cycles >= i->second) {
            if (tap_active_ != i->first)
                key_matrix(7 - (i->first & 15), i->first >> 4, false);
            i = key_release_at_.erase(i);
        } else
            ++i;
    }
    if (tap_active_) {
        if (cpu.cycles >= tap_release_) {
            // The contact closes while either input source owns the switch.
            if (!key_down_at_.contains(tap_active_) && !key_release_at_.contains(tap_active_))
                key_matrix(7 - (tap_active_ & 15), tap_active_ >> 4, false);
            tap_active_ = 0;
            tap_next_ = cpu.cycles + profile.gap_scans * profile.scan_period();
        }
        return;
    }
    if (!tap_queue_.empty() && cpu.cycles >= tap_next_) {
        tap_active_ = tap_queue_.front();
        tap_queue_.pop_front();
        key_matrix(7 - (tap_active_ & 15), tap_active_ >> 4, true);
        tap_release_ = cpu.cycles + profile.tap_scans * profile.scan_period();
    }
}
u32 Machine::read_mmio(u32 raw, unsigned n) {
    u32 data = 0;
    if (raw >= 0xf0000000 && cache_array(raw, n, data, false))
        return data;
    auto a = mmio_alias(raw);
    if (profile.architecture == CpuArchitecture::sh3) {
        if (a >= 0xfffffec0 && a <= 0xfffffede)
            a = 0xa413fec0 + (a - 0xfffffec0);
        else if (auto result = read_sh3_boot_mmio(a, n))
            return *result;
        else if (a < 0xb4000000 || a >= 0xb4020000) {
            ++unknown_[raw];
            throw Fault("unimplemented SH3 MMIO read: " + hex(raw));
        }
    }
    if (serial_ && a >= Scif::base && a < Scif::base + 0x100) {
        const auto value = serial_->read(a - Scif::base, n, cpu.cycles);
        sync_serial_irq();
        return value;
    }
    if (a >= SdController::base && a < SdController::base + 0x100) {
        if (!sd_)
            sd_ = std::make_unique<SdController>(std::span<const u8>{});
        return sd_->read(a - SdController::base, n);
    }
    if (usb_ && a >= UsbController::base && a < UsbController::base + 0x1000)
        return usb_->read(a - UsbController::base, n);
    const u32 b = a & ~0xfffu, o = a & 0xfff;
    // Other observed Cmod control registers have only latch semantics so far.
    if (profile.architecture == CpuArchitecture::sh4a &&
        ((a == 0xa44c0004 && n == 2) || (a == 0xa44c0006 && n == 1))) {
        ++shadow_mmio_[a][0];
        return reg(a);
    }
    // Cmod is part of the SH7305; the LED connected to its clock output is
    // board-specific. Only the observed register widths are modeled here.
    if (profile.architecture == CpuArchitecture::sh4a &&
        ((a == 0xa44c0000 && n == 2) || (a == 0xa44c0020 && n == 1)))
        return reg(a);
    if (a == 0xa405011a && n == 2)
        return reg(a);
    if (b == 0xa4140000 &&
        ((o == 0x10 && n == 4) || (o == 0x1c && n == 2) || ((o == 0x24 || o == 0x44) && n == 1)))
        return reg(a);
    if (a == 0xa4140064 && n == 1)
        return 0;
    if (n == 4 && (a == 0xff000010 || a == 0xff000028 || a == 0xfec10024 || a == 0xfec1002c))
        return reg(a);
    if (a == sh4a_dmaor && (n == 2 || n == 4))
        return reg(a) & mask(n);
    if (b == 0xfe008000 && n == 4 && !(a & 3u) &&
        std::ranges::any_of(sh4a_dma_channels,
                            [a](u32 base) { return a >= base && a < base + 12; }))
        return reg(a);
    if (a == 0xa405013a && n == 1)
        return port_q_data();
    // SH7305 PINT0 is multiplexed with PTK4/SD_DET. The socket's
    // active-low detect line is also visible through PINTSRD bit 0,
    // independently of SDHI power and interrupt masking.
    if (profile.architecture == CpuArchitecture::sh4a && a == 0xa40501fa && n == 1)
        return (reg(a) & ~1u) | (sd_ && sd_->present() ? 0u : 1u);
    if (profile.architecture == CpuArchitecture::sh4a && a == 0xa4050162 && n == 1)
        return (reg(a) & ~2u) | (usb_ && usb_->attached() ? 2u : 0u);
    if (gpio_keys_ && a == 0xa405016c && n == 1 && !(key_ctrl_ & 0x8000) &&
        reg(0xa405014c) == 0xaaaa && (reg(0xa40501c6) & 255) == 255) {
        u32 low = 0;
        for (unsigned col = 0; col < 12; ++col) {
            unsigned bank = col / 6, pin = col % 6;
            if (((reg(0xa4050116 + bank * 2) >> (2 * pin)) & 3) == 1 &&
                !(reg(0xa4050136 + bank * 2) & (1u << pin)))
                low |= (keys_[col / 2] >> (8 * (col % 2))) & 255;
        }
        return 255 & ~low;
    }
    if (a >= 0xb4000000 && a < 0xb4020000) {
        if (ml_lcd_) {
            ++shadow_mmio_[a][0]; // ML9801A status/readback remains provisional.
            return (a & 0x10000) ? ml_lcd_->read_data() : ml_lcd_->status();
        }
        if (!(a & 0x10000))
            return lcd_counter_ & 3;
        if (lcd_reg_ != 7 && lcd_reg_ != 10)
            return 0;
        u32 result = 0;
        for (unsigned i = 0; i < n; ++i) {
            result = result << 8 | lcd_cell();
            advance_lcd();
        }
        return result;
    }
    if (b == 0xa44b0000) {
        if (o < 12) {
            u32 v = key_data(o / 2);
            if (n == 1)
                return o & 1 ? v & 255 : v >> 8;
            if (n == 2)
                return v;
            return (v << 16) | (o / 2 + 1 < 6 ? key_data(o / 2 + 1) : 0);
        }
        if (o == 12)
            return key_ctrl_;
        if (o == 16)
            return key_mode_;
        if (o == 18)
            return 2;
        if (o == 20)
            return key_ie_ << 8 | key_flags_;
    }
    if (b == 0xa4080000) {
        if (o < 0x30 && !(o & 3))
            return ipr_[o / 4];
        if (o >= 0x80 && o < 0xb4 && !(o & 3))
            return imr_[(o - 0x80) / 4];
        if (o >= 0xc0 && o < 0xf4)
            return 0;
    }
    if (b == 0xa4150000) {
        if (o == 0x60) {
            // PLL/FLL transition/lock status is still an approximation.
            ++shadow_mmio_[a][0];
            return 0;
        }
        if (o == 0)
            return reg(a) & 0x7fffffff;
        if (o == 0x30 && n == 4) {
            if (reg(a) & ~0xc080u)
                ++shadow_mmio_[a][0];
            return reg(a);
        }
        if (o == 0x38 && n == 4) {
            if (reg(a) & ~0x08000000u)
                ++shadow_mmio_[a][0];
            return reg(a);
        }
    }
    if (b == 0xa4610000) {
        advance_adc();
        // SH7305 probes read the same words at +0x90..+0x9c. During
        // idle acquisition only CR/TR are visible. Keep the programmed
        // channel internally for conversion and interrupt delivery.
        const auto offset = o & ~0x10u;
        if (n == 2 && offset >= 0x80 && offset <= 0x8c && !(o & 1u))
            return adc_armed_ && offset <= 0x88 ? 0 : reg(b + offset);
    }
    if (a >= 0xa413fec0 && a < 0xa413ff00) {
        if (a > 0xa413fede || (a & 1u))
            ++shadow_mmio_[a][0];
        if (a == 0xa413fedc)
            advance_alarm();
        if (a == 0xa413fede)
            rtc_latch_periodic();
        return rtc_read(a - 0xa413fec0);
    }
    // No verified device backs this broad range outside the RTC window.
    // Do not fabricate a clock that advances on reads (including debugging).
    if (a >= 0xa4130000 && a < 0xa4140000) {
        ++unknown_[raw];
        if (strict_)
            throw Fault("unknown MMIO read: " + hex(raw));
        return 0;
    }
    if (b == 0xa44a0000 &&
        ((n == 2 && (o == 0 || o == 0x60)) || (n == 4 && (o == 0x64 || o == 0x68))))
        return delay_read(a);
    if (b == 0xa44d0000 || b == 0xa4490000)
        return timer_read(a);
    if (b == 0xfe008000 && n == 4 &&
        std::ranges::any_of(sh4a_dma_channels, [a](u32 base) { return a == base + 12; }))
        return reg(a);
    if (b == 0xff000000) {
        if (o == 0x1c && n == 4 && profile.architecture == CpuArchitecture::sh4a)
            return reg(a) & ~0x808u;
        if (o == 0x24)
            return reg(a); // EXPEVT: power-on reset = 0 (SH-4A §5.6.1)
        if (o == 0x30)
            return 0x10300b00;
        if (o == 0x44)
            return 0x00002c00;
    }
    if (a >= 0xf6000000 && a < 0xf8000000)
        return mmu_.read_array(a);
    if (b == 0xa4cb0000) {
        if ((o & 15) == 12)
            return reg(0xa4cb000c);
        if ((o & 15) == 0)
            return reg(0xa4cb0000) ? 0x10040000 : 0x10000;
    }
    if (std::find(std::begin(regblock), std::end(regblock), b) != std::end(regblock)) {
        ++shadow_mmio_[a][0];
        return reg(a);
    }
    ++unknown_[raw];
    if (strict_)
        throw Fault("unknown MMIO read: " + hex(raw));
    return 0;
}
// Native factory defaults observed in the contrast menus: T6K11 R6=0xa7,
// ML9801A R2=14. Keep display drive separate from raw VRAM.
int Machine::lcd_contrast_offset() const noexcept {
    return ml_lcd_ ? ml_lcd_->contrast_offset() : int(reg(0xb4010006, 0xa7) & 63u) - 39;
}
bool Machine::lcd_display_enabled() const noexcept {
    if (ml_lcd_)
        return ml_lcd_->preview_enabled();
    // Older states did not capture R0; retain the legacy visible default until
    // the guest writes its display-control register.
    return (reg(0xb4010000, 0x0f) & 1u) != 0;
}
const std::array<u8, 1024>& Machine::visible_lcd() const noexcept {
    static constexpr std::array<u8, 1024> blank{};
    if (!lcd_display_enabled())
        return blank;
    if (ml_lcd_)
        return lcd;
    // The Slim panel is wired in the opposite COM and SEG directions. At
    // reset its OS selects 0x03 for the same bitmap other boards show at 0x0f.
    const unsigned wiring = profile.id == fx_sh3_slim_boot.id ? 12u : 0u;
    const auto mode = reg(0xb4010000, 15 ^ wiring) ^ wiring;
    if (!(mode & 2))
        return blank; // Icon-only mode
    const auto z = reg(0xb4010005) & 63u;
    if (!z && mode == 15)
        return lcd;
    for (unsigned y = 0; y < 64; ++y) {
        const auto row = ((mode & 8 ? y : 63 - y) + z) & 63;
        for (unsigned x = 0; x < 16; ++x) {
            auto bits = lcd[row * 16 + x];
            if (!(mode & 4)) {
                bits = u8(((bits & 0x55u) << 1) | ((bits >> 1) & 0x55u));
                bits = u8(((bits & 0x33u) << 2) | ((bits >> 2) & 0x33u));
                bits = u8((bits << 4) | (bits >> 4));
            }
            lcd_scanout_[y * 16 + x] = bits;
        }
    }
    return lcd_scanout_;
}
u8& Machine::lcd_cell() {
    const auto page = lcd_reg_ == 10 ? lcd_col_ & 15u : lcd_col_ % 20u;
    if (lcd_reg_ == 7 && lcd_row_ == 64)
        return lcd_extra_[256 + page];
    const unsigned row = lcd_row_ & 63u;
    if (page >= 16)
        return lcd_extra_[row * 4 + page - 16];
    return lcd[row * 16 + page];
}
void Machine::advance_lcd() {
    // T6K11 CSE controls both R7 reads and writes (datasheet, pp. 23-28).
    // The later controller's streaming interface (R10) has 16 visible pages.
    if (lcd_reg_ == 10)
        lcd_col_ = (lcd_col_ + 1) & 15;
    else if (lcd_counter_ < 2)
        lcd_col_ = u8((lcd_col_ + (lcd_counter_ ? 1 : 19)) % 20);
    else if (lcd_row_ != 64)
        lcd_row_ = (lcd_row_ + (lcd_counter_ == 3 ? 1 : 63)) & 63;
}
bool Machine::examination_mode() const noexcept {
    // The stock OS marks the preserved CASIOMEM backup during an exam.
    // The two sectors alternate. Ignore stale records, erased sectors and
    // incomplete headers. No dependence on the optional French indicator.
    const bool giii = profile.id == giii_sh4a_research.id;
    if (!giii && (profile.id != gii_sh4a.id || board == BoardVariant::fd10_pro))
        return false;
    const auto flash = flash_image();
    constexpr std::string_view magic = "CASIOMEMDATA***";
    const auto first = giii ? 0x3c0000u : 0x250000u;
    for (const auto base : {first, first + 0x10000u}) {
        if (flash.size() >= base + 24 && flash[base + 0x16] == 0x95 && flash[base + 15] == 0 &&
            std::ranges::equal(flash.subspan(base, magic.size()), magic))
            return true;
    }
    return false;
}

u8 Machine::exam_led_level() const noexcept {
    // 835A explicitly gates each pulse off (Cmod 5 -> 4). Respect the
    // full native interval instead of the older boards' 100 ms envelope.
    if (board == BoardVariant::generic_gii || board == BoardVariant::fd10_pro ||
        (board != BoardVariant::graph35e2 && cpu.cycles >= exam_led_until_) ||
        !(reg(0xa44c0020) & 1u))
        return 0;
    switch (reg(0xa44c0000)) {
    case 0xc003:
        return 1;
    case 0xc001:
        return 2;
    default:
        return 0;
    }
}
void Machine::write_mmio(u32 raw, unsigned n, u32 v) {
    if (raw >= 0xf0000000 && cache_array(raw, n, v, true))
        return;
    auto a = mmio_alias(raw);
    dirty_ = true;
    if (profile.architecture == CpuArchitecture::sh3) {
        if (a >= 0xfffffec0 && a <= 0xfffffede)
            a = 0xa413fec0 + (a - 0xfffffec0);
        else if (write_sh3_boot_mmio(a, n, v))
            return;
        else if (a < 0xb4000000 || a >= 0xb4020000) {
            ++unknown_[raw];
            throw Fault("unimplemented SH3 MMIO write: " + hex(raw));
        }
    }
    // SH7305 area-3 SDRAM mode-set commands encode the mode on the address
    // lines, not in the written data. Only observed x16 CL2/CL3 commands
    // are supported; the flat array model does not yet time SDRAM transfers.
    if (profile.architecture == CpuArchitecture::sh4a && n == 2 &&
        (a == 0xfec15040 || a == 0xfec15060)) {
        // Retain the last command address bits for diagnostics and snapshots.
        // This internal state is NOT a guest-readable register.
        regs_[0xfec15000] = a & 0xfffu;
        return;
    }
    const auto b = a & ~0xfffu, o = a & 0xfff;
    // DDCLKR2 and DDCS_CNTR: observed control latches; their external
    // clock/chip-select electrical effects have not been qualified.
    if (profile.architecture == CpuArchitecture::sh4a &&
        ((a == 0xa44c0004 && n == 2) || (a == 0xa44c0006 && n == 1))) {
        ++shadow_mmio_[a][1];
        regs_[a] = v;
        return;
    }
    // The Graph E firmware drives the Cmod external clock, not a GPIO latch.
    // Preserve its register values and trigger times. The visible 100-ms
    // envelope is an approximation pending electrical measurements.
    if (profile.architecture == CpuArchitecture::sh4a && a == 0xa44c0000 && n == 2) {
        regs_[a] = v;
        if (v == 0)
            exam_led_until_ = 0;
        return;
    }
    if (profile.architecture == CpuArchitecture::sh4a && a == 0xa44c0020 && n == 1) {
        const bool rising = (v & 1u) && !(reg(a) & 1u);
        regs_[a] = v;
        if (!(v & 1u))
            exam_led_until_ = 0;
        else if (rising && (board == BoardVariant::graph35e || board == BoardVariant::graph75e))
            exam_led_until_ = cpu.cycles + profile.model_ips / 10;
        return;
    }
    if (serial_ && a >= Scif::base && a < Scif::base + 0x100) {
        serial_->write(a - Scif::base, n, v, cpu.cycles);
        sync_serial_irq();
        return;
    }
    if (usb_ && a >= UsbController::base && a < UsbController::base + 0x1000) {
        usb_->write(a - UsbController::base, n, v);
        sync_usb_irq();
        return;
    }
    if (usb_ && a == 0xa40501d4 && n == 2) {
        regs_[a] = v & 0xffffu;
        if (!(v & 0x0600u))
            usb_->power_off();
        sync_usb_irq();
        return;
    }
    if ((a == 0xa405011a && n == 2) || (a == 0xa405013a && n == 1) ||
        (n == 4 && (a == 0xff000028 || a == 0xfec10024 || a == 0xfec1002c))) {
        regs_[a] = v;
        return;
    }
    if (b == 0xa4140000 && ((n == 1 && (o == 0x24 || o == 0x44 || o == 0x64)) ||
                            (n == 2 && o == 0x1c) || (n == 4 && o == 0x10))) {
        if (n == 1 && (o == 0x44 || o == 0x64)) {
            if (o == 0x44)
                regs_[b + 0x44] |= v;
            else
                regs_[b + 0x44] &= ~v;
        } else if (o == 0x24 && n == 1) {
            regs_[a] &= v;
        } else {
            if (o == 0x1c && ((reg(a) ^ v) & 0x3000u))
                regs_[b + 0x24] &= ~0x40u;
            regs_[a] = v;
        }
        if (usb_)
            sync_usb_irq();
        return;
    }
    if (a >= SdController::base && a < SdController::base + 0x100) {
        if (!sd_)
            sd_ = std::make_unique<SdController>(std::span<const u8>{});
        if (a == SdController::base + 0xd8 && v)
            throw Fault("SH7305 SDHI DMA not yet modeled");
        sd_->write(a - SdController::base, n, v);
        return;
    }
    if (a >= 0xb4000000 && a < 0xb4020000) {
        for (unsigned i = n; i > 0; --i) {
            u8 ch = u8(v >> (8 * (i - 1)));
            if (ml_lcd_) {
                if (!(a & 0x10000)) {
                    ml_lcd_->select(ch);
                    continue;
                }
                const bool before = ml_lcd_->preview_enabled();
                const auto effect = ml_lcd_->write(ch, lcd);
                if (!effect.modeled)
                    ++shadow_mmio_[a][1];
                if (effect.data)
                    ++lcd_writes;
                if (effect.visible_changed || before != ml_lcd_->preview_enabled())
                    ++lcd_generation;
                continue;
            }
            if (!(a & 0x10000)) {
                lcd_reg_ = ch & 15u;
                continue;
            }
            switch (lcd_reg_) {
            case 0: {
                const auto previous = reg(0xb4010000, 15);
                regs_[0xb4010000] = ch & 0x0fu;
                if (previous != (ch & 15u))
                    ++lcd_generation;
                break;
            }
            case 6: {
                const int previous = lcd_contrast_offset();
                regs_[0xb4010006] = ch;
                if (previous != lcd_contrast_offset())
                    ++lcd_generation;
                break;
            }
            case 1:
                lcd_counter_ = ch & 3;
                break;
            case 5:
                if (reg(0xb4010005) != (ch & 63u)) {
                    regs_[0xb4010005] = ch & 63u;
                    ++lcd_generation;
                }
                break;
            case 4:
                if (ch & 128)
                    lcd_row_ = ch & 64 ? ch & 63 : 64;
                else
                    lcd_col_ = ch & 31;
                break;
            case 8:
                if (ch & 128)
                    lcd_row_ = ch & 63;
                else
                    lcd_col_ = 0;
                break;
            case 7:
            case 10: {
                auto& p = lcd_cell();
                ++lcd_writes;
                if (p != ch) {
                    p = ch;
                    if (lcd_reg_ == 10 || (lcd_row_ < 64 && lcd_col_ < 16))
                        ++lcd_generation;
                }
                advance_lcd();
                break;
            }
            default:
                break;
            }
        }
        return;
    }
    if (b == 0xa44b0000) {
        if (o == 12) {
            key_ctrl_ = v & 65535;
            return;
        }
        if (o == 16) {
            key_mode_ = v & 65535;
            return;
        }
        if (o == 20) {
            key_ie_ = (v >> 8) & 255;
            key_flags_ &= ~(v & 255);
            return;
        }
    }
    if (b == 0xa4080000) {
        if (o < 0x30 && !(o & 3)) {
            ipr_[o / 4] = u16(v);
            return;
        }
        if (o >= 0x80 && o < 0xb4 && !(o & 3)) {
            imr_[(o - 0x80) / 4] |= u8(v);
            return;
        }
        if (o >= 0xc0 && o < 0xf4 && !(o & 3)) {
            imr_[(o - 0xc0) / 4] &= ~u8(v);
            return;
        }
    }
    if (b == 0xa4610000) {
        advance_adc();
        if (n == 2 && o >= 0x80 && o < 0x88 && !(o & 1u))
            return;
        if (o == 0x88 && n == 2) {
            // ADF is hardware set. Do not restart an in-flight conversion
            // just because software acknowledges the previous completion.
            v = (v & 0x7fffu) | (reg(a) & v & 0x8000u);
            if ((v & 0x2000u) && !adc_sw_) {
                if (adc_armed_)
                    stop_idle_adc();
                begin_adc(v);
            } else if (!(v & 0x2000u))
                adc_sw_ = false;
            regs_[a] = v;
            return;
        }
        if (o == 0x8a && n == 2) {
            regs_[a] = v;
            return;
        }
        if (o == 0x8c && n == 2) {
            if (v & 0x8000u) {
                adc_mode_ = adc_armed_ = true;
                adc_sw_ = false;
                regs_[0xa4610088] &= ~0xa000u; // clear stale ADF and ADST
                // Nominal interval in ordinary sleep, independent of ADST.
                adc_idle_left_ = profile.model_ips / 2;
            } else if (adc_armed_)
                stop_idle_adc();
            regs_[a] = v;
            return;
        }
    }
    if (a >= 0xa413fec0 && a < 0xa413ff00) {
        rtc_write(a - 0xa413fec0, v);
        return;
    }
    if (a >= 0xa4130000 && a < 0xa4140000) {
        ++unknown_[raw];
        if (strict_)
            throw Fault("unknown MMIO write: " + hex(raw));
        return;
    }
    if (a == 0xa4150038 && n == 4) {
        write_adc_clock_gate(v);
        return;
    }
    if (b == 0xa4150000 && n == 4 && (o == 0 || o == 0x30)) {
        write_clock_control(a, v);
        return;
    }
    if (b == 0xa44a0000 &&
        ((n == 2 && (o == 0 || o == 0x60)) || (n == 4 && (o == 0x64 || o == 0x68)))) {
        delay_write(a, v);
        return;
    }
    if (b == 0xa44d0000 || b == 0xa4490000) {
        timer_write(a, v);
        return;
    }
    if (a == 0xff000010 && n == 4) {
        regs_[a] = mmu_.write_control(v, reg(a));
        return;
    }
    // ICI and OCI are invalidate commands, not latched cache enable bits.
    if (a == 0xff00001c && n == 4 && profile.architecture == CpuArchitecture::sh4a)
        return set_ccr(v);
    if (a >= 0xf6000000 && a < 0xf8000000) {
        mmu_.write_array(a, v, reg(0xff000010));
        return;
    }
    if (b == 0xa4cb0000) {
        auto off = o & 15;
        if (off == 4 || off == 8) {
            regs_[0xa4cb0000 + off] = v;
            return;
        }
        if (off == 0) {
            u32 x = reg(0xa4cb0004), y = reg(0xa4cb0008), res = 0;
            int f = v & 4 ? 1 : v & 2 ? int(reg(0xa4cb0000)) : 0;
            for (unsigned i = 0; i < 8; ++i) {
                int s =
                    int((x >> (4 * i)) & 15) + (v & 1 ? 1 : -1) * (int((y >> (4 * i)) & 15) + f);
                if (v & 1) {
                    f = s >= 10;
                    if (f)
                        s -= 10;
                } else {
                    f = s < 0;
                    if (f)
                        s += 10;
                }
                res |= u32(s) << (4 * i);
            }
            regs_[0xa4cb000c] = res;
            regs_[0xa4cb0000] = u32(f);
            return;
        }
    }
    if (b == 0xfe008000) {
        if (a == sh4a_dmaor && (n == 2 || n == 4)) {
            regs_[a] = (v & ~6u) | (reg(a) & v & 6u);
            service_sh4a_dma();
            return;
        }
        for (const auto base : sh4a_dma_channels) {
            if (n != 4 || a < base || a > base + 12 || (a & 3u))
                continue;
            if (a == base + 12) {
                // TE is hardware-set and write-zero-to-clear.
                regs_[a] = (v & ~2u) | (reg(a) & v & 2u);
                service_sh4a_dma();
            } else
                regs_[a] = a == base + 8 ? v & 0xffffffu : v;
            return;
        }
    }
    if (std::find(std::begin(regblock), std::end(regblock), b) != std::end(regblock)) {
        ++shadow_mmio_[a][1];
        regs_[a] = v;
        return;
    }
    ++unknown_[raw];
    if (strict_)
        throw Fault("unknown MMIO write: " + hex(raw));
}
void Machine::service_sh4a_dma() {
    // Only dual-address auto requests. In timed mode the controller
    // grants one transfer unit at a time in channel order.
    const bool timed = bus_.bus_hz != 0;
    if ((reg(sh4a_dmaor) & 7u) != 1u) {
        dma_next_ = 0;
        sync_sh4a_dma_irq();
        return;
    }
    if (dma_next_) {
        const auto chcr = reg(sh4a_dma_channels[dma_channel_] + 12);
        if ((chcr & 0xf03u) != 0x401u)
            dma_next_ = 0;
        else if (cpu.cycles < dma_next_) {
            sync_sh4a_dma_irq();
            return;
        }
    }
    const auto first = dma_next_ ? dma_channel_ : 0;
    for (unsigned ch = first; ch < sh4a_dma_channels.size(); ++ch) {
        const auto base = sh4a_dma_channels[ch];
        const auto control = reg(base + 12);
        if ((control & 3u) != 1u || ((control >> 8) & 15u) != 4u)
            continue;
        auto src = reg(base), dst = reg(base + 4), count = reg(base + 8) & 0xffffffu;
        const auto size_code = ((control >> 3) & 3u) | ((control >> 18) & 12u);
        // SH4A TS encodings used by the existing model. Unverified encodings
        // are not silently substituted with a 32-byte transfer.
        constexpr std::array<unsigned, 5> sizes{1, 2, 4, 16, 32};
        if (size_code >= sizes.size())
            throw Fault("Unsupported SH4A DMA transfer size");
        const auto unit = sizes[size_code];
        const auto sm = (control >> 12) & 3u, dm = (control >> 14) & 3u;
        if (src % unit || dst % unit || sm == 3u || dm == 3u) {
            regs_[sh4a_dmaor] |= 4u;
            return;
        }
        if (!count)
            count = 0x1000000u;
        if (u64(count) * unit > 0x400000)
            throw Fault("DMA exceeds research model transfer limit");
        auto dmaaddr = [](u32 x) {
            return x >= 0xe5000000 && x < 0xe5210000 ? x : 0xa0000000 | (x & 0x1fffffff);
        };
        if (timed && !dma_next_) {
            auto cost = [&](u32 a) {
                if (a >= 0xe5000000 && a < 0xe5210000)
                    return u64{1};
                return std::max(u64{1}, bus_cost(a & 0x1fffffffu, unit));
            };
            dma_channel_ = ch;
            dma_next_ = cpu.cycles + wait_cycles_ + cost(src) + cost(dst);
            dirty_ = true;
            break;
        }
        dma_next_ = 0;
        std::array<u8, 32> data{};
        // Claim the synchronous transaction before memory accesses so an
        // emulated DMA write cannot recursively service the same channel.
        regs_[base + 12] = control & ~1u;
        try {
            while (count) {
                for (unsigned j = 0; j < unit; ++j)
                    data[j] = u8(read(dmaaddr(src + j), 1));
                for (unsigned j = 0; j < unit; ++j)
                    write(dmaaddr(dst + j), 1, data[j]);
                if (sm == 1)
                    src += unit;
                else if (sm == 2)
                    src -= unit;
                if (dm == 1)
                    dst += unit;
                else if (dm == 2)
                    dst -= unit;
                regs_[base] = src;
                regs_[base + 4] = dst;
                regs_[base + 8] = --count;
                if (timed)
                    break;
            }
        } catch (...) {
            regs_[base + 12] = control;
            regs_[sh4a_dmaor] |= 4u;
            throw;
        }
        regs_[base + 12] = count ? control : control | 2u;
        if (timed) {
            service_sh4a_dma();
            return;
        }
    }
    sync_sh4a_dma_irq();
}
void Machine::sync_sh4a_dma_irq() {
    for (unsigned ch = 0; ch < sh4a_dma_channels.size(); ++ch) {
        const auto event = sh4a_dma_events[ch];
        if ((reg(sh4a_dma_channels[ch] + 12) & 6u) == 6u)
            request_irq(event, 0);
        else
            std::erase_if(pending_, [event](const auto& p) { return p.event == event; });
    }
}
void Machine::enable_serial() {
    if (!freezes_.empty())
        throw Fault("Clear frozen values before connecting serial transport");
    // Compatibility entry point: attach a host byte endpoint, not the controller.
    serial_->connect();
    dirty_ = true;
}
void Machine::sync_serial_irq() {
    if (!serial_)
        return;
    if (profile.architecture == CpuArchitecture::sh3) {
        std::erase_if(pending_, [](const Interrupt& p) {
            return p.event == 0x900 || p.event == 0x920 || p.event == 0x960;
        });
        // One SCIF2 interrupt group, highest-priority active source first.
        if (serial_->error_irq())
            request_irq(0x900, 0);
        else if (serial_->rx_irq())
            request_irq(0x920, 0);
        else if (serial_->tx_irq())
            request_irq(0x960, 0);
        return;
    }
    std::erase_if(pending_, [](const Interrupt& p) { return p.event == Scif::event; });
    if (serial_->irq())
        request_irq(Scif::event, 0);
}
void Machine::serial_inject(std::span<const u8> bytes) {
    if (!serial_)
        throw Fault("Experimental SCIF not enabled");
    serial_->inject(bytes, cpu.cycles);
    sync_serial_irq();
    dirty_ = true;
}
void Machine::serial_inject_frames(std::span<const SerialFrame> frames) {
    serial_->inject_frames(frames, cpu.cycles);
    sync_serial_irq();
    dirty_ = true;
}
std::vector<u8> Machine::serial_drain() {
    if (!serial_)
        throw Fault("Experimental SCIF not enabled");
    auto bytes = serial_->drain();
    sync_serial_irq();
    dirty_ = true;
    return bytes;
}
std::vector<SerialFrame> Machine::serial_drain_frames() {
    auto frames = serial_->drain_frames();
    sync_serial_irq();
    dirty_ = true;
    return frames;
}
void Machine::serial_disconnect() noexcept {
    if (serial_) {
        serial_->disconnect();
        dirty_ = true;
    }
}
bool Machine::storage_transfer_idle() const noexcept {
    return profile.architecture == CpuArchitecture::sh4a && !deep_standby() && !has_breakpoint_ &&
           conditional_breakpoints_.empty() && freezes_.empty() && cpu.sleeping && !tap_active_ &&
           tap_queue_.empty() && key_down_at_.empty() && key_release_at_.empty() &&
           std::ranges::none_of(keys_, [](u16 key) { return key != 0; }) && nor_ == Nor::idle &&
           !erase_end_;
}
// A software breakpoint may return before SLEEP or key debounce completes.
// Only the private capture may finish the current instruction stream. Never
// consume queued input, manufacture key-up events, or run through a debugger.
bool Machine::can_settle_usb_capture() const noexcept {
    return cpu.cycles && uses_usb_mass_storage() && !deep_standby() && !has_debug_stops() &&
           !cpu.illegal && tap_queue_.empty() && key_down_at_.empty() && nor_ == Nor::idle &&
           !erase_end_ &&
           (tap_active_ || !key_release_at_.empty() ||
            std::ranges::none_of(keys_, [](u16 key) { return key != 0; }));
}
bool Machine::sh3_storage_idle() const {
    if (profile.architecture != CpuArchitecture::sh3 || !timed_nor_ || deep_standby() ||
        has_breakpoint_ || !conditional_breakpoints_.empty() || !freezes_.empty() ||
        !cpu.sleeping || !lcd_display_enabled() || tap_active_ || !tap_queue_.empty() ||
        !key_down_at_.empty() || !key_release_at_.empty() ||
        std::ranges::any_of(keys_, [](u16 key) { return key != 0; }) || serial_attached() ||
        (sd_ && sd_->busy()) || (usb_ && usb_->attached()) ||
        (cpu.exceptions && cpu.last_exception != 0x40u && cpu.last_exception != 0x60u &&
         cpu.last_exception != 0x80u) ||
        cpu.illegal || !unknown_.empty())
        return false;
    const auto state = timed_nor_->status(cpu.cycles);
    if (!timed_nor_->array_idle() || state.rejected)
        return false;
    // Recognize the actual native idle routine, not a firmware digest or an
    // absolute PC. This sequence masks interrupts, tests the standby flag,
    // executes SLEEP and begins the original wake-up sequence. It is shared
    // by the observed SH3 OS revisions, including resource-modified images.
    constexpr std::array<u8, 26> idle_code{0xe0, 0x80, 0x40, 0x1e, 0xe0, 0x02, 0xcf, 0x80, 0xc4,
                                           0x02, 0x60, 0x0c, 0x20, 0x48, 0x89, 0x00, 0x00, 0x1b,
                                           0xe3, 0x80, 0x43, 0x1e, 0xe0, 0x02, 0xcd, 0x7f};
    if ((cpu.pc & 1u) || cpu.pc < 0x80010000u + 18u || cpu.pc > 0x80250000u - 8u)
        return false;
    const auto offset = cpu.pc - 0x80000000u - 18u;
    return std::ranges::equal(flash_image().subspan(offset, idle_code.size()), idle_code);
}
void Machine::enable_usb() {
    if (!usb_) {
        const bool byte =
            profile.architecture == CpuArchitecture::sh3 && profile.id != fx_sh3_gii_boot.id;
        usb_ = std::make_unique<UsbController>(byte);
        if (byte) {
            for (const auto off : {0x30u, 0x34u, 0x38u, 0x40u, 0x44u, 0x48u, 0x60u})
                usb_->write(off, 1,
                            reg(0xa4480000 + off, off == 0x48 ? 7u : 0u) &
                                (off == 0x40 ? ~3u : 0xffu));
        }
        if (profile.id == fx_sh3_gii_boot.id) {
            // Reconstitute the detached reset latches from older snapshots.
            for (const auto off : {0u, 2u, 0x20u, 0x30u, 0x32u, 0x3cu, 0x5cu, 0x5eu, 0xc2u})
                usb_->write(off, 2, reg(0xa4480000 + off));
        }
    }
    dirty_ = true;
}
UsbHost Machine::usb_host() {
    if (!usb_ || has_debug_stops())
        throw Fault("virtual USB requires enabled controller and debugger off");
    return UsbHost(*this, *usb_);
}
void Machine::usb_connect(bool on) {
    if (on && !freezes_.empty())
        throw Fault("Clear frozen values before connecting USB");
    if (!usb_)
        throw Fault("virtual USB not enabled");
    const bool old = usb_->attached();
    usb_->connect(on);
    if (profile.architecture == CpuArchitecture::sh4a && old != on) {
        auto sense = (reg(0xa414001c) >> 12) & 3;
        // SH4A INTC ICR1: falling edge, rising edge, low level, high level.
        // The level modes are evaluated continuously, not only on a cable edge.
        if ((sense == 0 && !on) || (sense == 1 && on))
            regs_[0xa4140024] |= 0x40;
    }
    sync_usb_irq();
    dirty_ = true;
}
void Machine::sync_usb_irq() {
    if (!usb_)
        return;
    auto clear = [&](u32 evt) {
        std::erase_if(pending_, [&](const Interrupt& p) { return p.event == evt; });
    };
    if (usb_->irq())
        request_irq(0xa20, 0);
    else
        clear(0xa20);
    if (profile.architecture == CpuArchitecture::sh3) {
        if (usb_->irq_secondary())
            request_irq(0xa40, 0);
        else
            clear(0xa40);
        return;
    }
    auto sense = (reg(0xa414001c) >> 12) & 3;
    if (sense >= 2) {
        if (usb_->attached() == (sense == 3))
            regs_[0xa4140024] |= 0x40u;
        else
            regs_[0xa4140024] &= ~0x40u;
    }
    clear(0x620);
    auto level = (reg(0xa4140010) >> 24) & 15;
    if ((reg(0xa4140024) & 0x40) && !(reg(0xa4140044) & 0x40) && level)
        raise_irq(0x620, level);
}
void Machine::attach_sd(std::span<const u8> image, bool writable) {
    if (sd_)
        throw Fault("SDHI already enabled");
    configure_sd(image, writable);
}
void Machine::configure_sd(std::span<const u8> image, bool writable) {
    replace_sd(std::make_unique<SdController>(image, writable));
}
void Machine::attach_sparse_sd(SparseSdImage image, bool writable) {
    if (sd_)
        throw Fault("SDHI already enabled");
    configure_sparse_sd(std::move(image), writable);
}
void Machine::configure_sparse_sd(SparseSdImage image, bool writable) {
    replace_sd(std::make_unique<SdController>(std::move(image), writable));
}
void Machine::configure_file_sd(std::shared_ptr<FileSdImage> image) {
    replace_sd(std::make_unique<SdController>(std::move(image)));
}
void Machine::replace_sd(std::unique_ptr<SdController> next) {
    if (sd_ && sd_->busy())
        throw Fault("Finish SD transfers before changing the card");
    if (sd_) {
        sd_->flush_media();
        if (sd_->present())
            sd_->set_inserted(false);
        next->regs_ = sd_->regs_;
        next->info1_ = sd_->info1_;
        next->info2_ = sd_->info2_;
    }
    if (cpu.cycles && next->present()) {
        next->inserted_ = false;
        next->set_inserted(true);
    }
    sd_ = std::move(next);
}
void Machine::reinsert_sd() {
    if (!sd_ || !sd_->present() || sd_->busy())
        throw Fault("SD card is unavailable or transferring");
    sd_->set_inserted(false);
    // Keep the removal visible for a polling driver, not merely two events in
    // the same scheduler cycle. A breakpoint still stops execution normally.
    try {
        if (cpu.cycles)
            run(profile.model_ips / 5);
    } catch (...) {
        sd_->set_inserted(true);
        throw;
    }
    sd_->set_inserted(true);
}
void Machine::mark_sd_saved() {
    if (!sd_ || sd_->busy())
        throw Fault("SD card is unavailable or transferring");
    sd_->mark_saved();
}
std::optional<NorStatus> Machine::nor_status() const {
    if (!timed_nor_)
        return std::nullopt;
    return timed_nor_->status(cpu.cycles);
}
std::unique_ptr<Machine> Machine::cold_restart(std::optional<CutOutcome> cut) {
    std::optional<NorProfile> profile_copy;
    if (timed_nor_) {
        timed_nor_->advance(memory_.flash_, cpu.cycles);
        if (cut)
            timed_nor_->cut(memory_.flash_, cpu.cycles, *cut);
        else if (timed_nor_->status(cpu.cycles).busy)
            throw Fault("cold restart requires explicit busy NOR cut outcome");
        profile_copy = timed_nor_->profile();
    } else if (cut)
        throw Fault("power cut requires timed NOR");
    auto fresh = std::unique_ptr<Machine>(
        new Machine(memory_.flash_, strict_, std::move(profile_copy), true, profile));
    if (sd_ && (profile.architecture == CpuArchitecture::sh4a || sd_->present())) {
        sd_->flush_media();
        if (sd_->file_) {
            fresh->configure_file_sd(sd_->file_);
            fresh->sd_->file_write_blocked_ = sd_->file_write_blocked_;
        } else if (const auto* sparse = sd_->sparse_image())
            fresh->attach_sparse_sd(*sparse, sd_->writable());
        else
            fresh->attach_sd(sd_->image(), sd_->writable());
        fresh->sd_->modified_ = sd_->modified_;
    }
    fresh->gpio_keys_ = gpio_keys_;
    fresh->configure_bus(bus_);
    fresh->analog_ = analog_;
    if (battery_.kind != Battery::manual) {
        fresh->battery_ = battery_;
        fresh->battery_elapsed_ = battery_age();
    }
    fresh->custom_adc_ = custom_adc_;
    return fresh;
}
std::string Machine::status_json() const {
    std::ostringstream s;
    s << "{\"pc\":\"" << hex(cpu.pc) << "\",\"pr\":\"" << hex(cpu.pr) << "\",\"sr\":\""
      << hex(cpu.sr) << "\",\"cycles\":" << cpu.cycles << ",\"executed\":" << cpu.cycles - cpu.idle
      << ",\"interrupts\":" << cpu.interrupts << ",\"exceptions\":" << cpu.exceptions
      << ",\"illegal\":" << cpu.illegal << ",\"lcd_writes\":" << lcd_writes
      << ",\"lcd_contrast_offset\":" << lcd_contrast_offset()
      << ",\"lcd_generation\":" << lcd_generation
      << ",\"lcd_display_enabled\":" << (lcd_display_enabled() ? "true" : "false")
      << ",\"examination_mode\":" << (examination_mode() ? "true" : "false")
      << ",\"exam_led_level\":" << unsigned(exam_led_level())
      << ",\"sleeping\":" << (cpu.sleeping ? "true" : "false")
      << ",\"deep_standby\":" << (deep_standby() ? "true" : "false")
      << ",\"breakpoint\":" << (at_breakpoint() ? "true" : "false") << ",\"registers\":[";
    for (unsigned i = 0; i < 16; ++i) {
        if (i)
            s << ',';
        s << cpu.r[i];
    }
    s << "],\"watchpoint_hit\":";
    if (watch_hit_) {
        const auto& hit = *watch_hit_;
        s << "{\"pc\":" << hit.pc << ",\"address\":" << hit.address << ",\"width\":" << hit.width
          << ",\"value\":" << hit.value << ",\"access\":\""
          << (hit.access == WatchAccess::read ? "read" : "write") << "\"}";
    } else
        s << "null";
    s << ",\"unknown_mmio\":{";
    bool first = true;
    for (auto [a, c] : unknown_) {
        if (!first)
            s << ',';
        first = false;
        s << '"' << hex(a) << "\":" << c;
    }
    s << "},\"shadow_mmio\":{";
    first = true;
    for (const auto& [a, counts] : shadow_mmio_) {
        if (!first)
            s << ',';
        first = false;
        s << '"' << hex(a) << "\":{\"reads\":" << counts[0] << ",\"writes\":" << counts[1] << '}';
    }
    s << '}';
    if (auto n = nor_status()) {
        s << ",\"nor\":{\"busy\":" << (n->busy ? "true" : "false") << ",\"mode\":\"" << n->mode
          << "\",\"operation\":\"" << n->operation << "\",\"offset\":" << n->offset
          << ",\"remaining_cycles\":" << n->remaining << ",\"program_words\":" << n->programs
          << ",\"sector_erases\":" << n->erases << ",\"rejected_commands\":" << n->rejected;
        const auto& config = *nor_profile();
        s << ",\"program_cycles\":" << config.program_cycles
          << ",\"erase_cycles\":" << config.erase_cycles << ",\"gl064s_hz\":" << config.gl064s_hz
          << ",\"identification_source\":";
        if (const auto& id = config.identification) {
            write_source(s, id->source);
            s << ",\"protected_sector_count\":" << id->protected_sectors.size();
        } else
            s << "null";
        s << '}';
    }
    if (ml_lcd_)
        s << ",\"lcd_dialect\":\"ml9801a-research\",\"lcd_enable_qualified\":false"
          << ",\"research_port_q_inputs\":" << unsigned(profile.port_q_inputs);
    if (audit_boot_)
        s << ",\"boot_fetches\":" << boot_fetches_ << ",\"boot_first_outside\":"
          << (boot_outside_ ? std::to_string(*boot_outside_) : "null");
    if (usb_)
        s << ",\"usb\":{\"attached\":" << (usb_->attached() ? "true" : "false")
          << ",\"ready\":" << (usb_->ready() ? "true" : "false")
          << ",\"p7_active\":" << (usb_->active() ? "true" : "false") << '}';
    if (sd_)
        s << ",\"sd\":{\"present\":" << (sd_->present() ? "true" : "false")
          << ",\"capacity\":" << sd_->capacity()
          << ",\"high_capacity\":" << (sd_->high_capacity() ? "true" : "false")
          << ",\"file_backed\":" << (sd_->file_backed() ? "true" : "false")
          << ",\"sectors_read\":" << sd_->sectors_read()
          << ",\"sectors_written\":" << sd_->sectors_written()
          << ",\"writable\":" << (sd_->writable() ? "true" : "false")
          << ",\"modified\":" << (sd_->modified() ? "true" : "false")
          << ",\"commands\":" << sd_->trace().size() << '}';
    s << '}';
    return s.str();
}
} // namespace emu98
