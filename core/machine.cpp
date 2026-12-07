// Native mono machine and bus, using the archived 0.34 implementation as a
// behavioral reference. MIT notices for that lineage are in licenses/.
#include "emu98/machine.hpp"
#include <algorithm>
#include <cctype>
#include <chrono>
#include <iomanip>
#include <limits>
#include <sstream>
namespace emu98 {
namespace {
constexpr u64 never = std::numeric_limits<u64>::max();
constexpr u64 scan_period = 30'000'000 / 33;
constexpr u32 mask(unsigned n) {
    return n == 4 ? 0xffffffffu : (1u << (8 * n)) - 1;
}
void width(unsigned n) {
    if (n != 1 && n != 2 && n != 4)
        throw Fault("invalid bus width");
}
bool inside(u32 a, u32 base, std::size_t size, unsigned n = 1) {
    return a >= base && u64(a - base) + n <= size;
}
u32 get(std::span<const u8> b, u32 off, unsigned n) {
    if (u64(off) + n > b.size())
        throw Fault("array read outside mapped region");
    u32 v = 0;
    for (unsigned i = 0; i < n; ++i)
        v = (v << 8) | b[off + i];
    return v;
}
void put(std::span<u8> b, u32 off, unsigned n, u32 v) {
    if (u64(off) + n > b.size())
        throw Fault("array write outside mapped region");
    for (unsigned i = 0; i < n; ++i)
        b[off + i] = u8(v >> (8 * (n - i - 1)));
}
u32 pagemask(const TlbEntry& e) {
    constexpr u32 masks[] = {0x3ff, 0xfff, 0xffff, 0xfffff};
    return masks[((e.data >> 6) & 2) | ((e.data >> 4) & 1)];
}
std::string hex(u32 a) {
    std::ostringstream s;
    s << std::hex << std::setw(8) << std::setfill('0') << a;
    return s.str();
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
    {0xa20, 5, 4, 9, 2},     {0xbe0, 5, 12, 5, 128}, {0x560, 1, 12, 4, 8}};
constexpr u32 regblock[] = {0xa4050000, 0xa4080000, 0xa4140000, 0xa4150000, 0xa4490000, 0xa44a0000,
                            0xa44b0000, 0xa44d0000, 0xa4520000, 0xa4610000, 0xa4cb0000, 0xfec10000,
                            0xfe008000, 0xff000000, 0xff200000, 0xff2f0000};
u32 mmio_alias(u32 a) {
    if (a >= 0xe0000000)
        return a;
    return (a & 0x1fffffff) | 0xa0000000;
}
} // namespace
Machine::Machine(std::span<const u8> rom, bool strict, std::optional<NorProfile> nor,
                 std::string_view profile_id)
    : Machine(rom, strict, std::move(nor), false, profile_id) {}
Machine::Machine(std::span<const u8> rom, bool strict, std::optional<NorProfile> nor,
                 bool known_model, std::string_view profile_id)
    : profile(find_profile(profile_id)), flash_(rom.begin(), rom.end()), ram_(profile.ram_bytes),
      ilram_(profile.ilram_bytes), ocram_(profile.ocram_bytes), xyram_(profile.xyram_bytes),
      strict_(strict) {
    if (rom.size() != profile.flash_bytes || (!known_model && !matches_profile(rom, profile)))
        throw Fault("Expected a full flash image matching the selected machine profile");
    if (nor)
        timed_nor_.emplace(std::move(*nor));
    cpu.pc = profile.reset_pc;
    ipr_[1] = 0xc000;
    ipr_[5] = 0xd000;
    ipr_[10] = 0x8000;
    regs_[0xa4150000] = 0x0f011112;
}
std::unique_ptr<Machine> Machine::open_recovery(std::span<const u8> image, bool strict,
                                                NorProfile nor) {
    constexpr std::string_view boot_digest =
        "3d2d463ad7bd912e9a87b9303ad59f2ac610259273ae592996f0b288aa29a837";
    if (image.size() != gii_sh4a.flash_bytes || sha256(image.first(0x10000)) != boot_digest)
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
u32 Machine::reg(u32 a, u32 fallback) const {
    auto i = regs_.find(a);
    return i == regs_.end() ? fallback : i->second;
}
u32 Machine::translate(u32 a, bool write) {
    if (!mmu_at_ || !(a < 0x80000000 || (a >= 0xc0000000 && a < 0xe0000000)))
        return a;
    const bool priv = cpu.sr & MD;
    auto matches = [&](const TlbEntry& e) {
        return (e.data & 0x100) && !((a ^ e.vpn) & ~pagemask(e) & 0xfffffc00) &&
               ((e.data & 2) || (priv && (reg(0xff000010) & 0x100)) ||
                e.asid == (reg(0xff000000) & 255));
    };
    unsigned i = last_tlb_;
    if (!matches(tlb_[i])) {
        for (i = 0; i < tlb_.size() && !matches(tlb_[i]); ++i) {
        }
        if (i == tlb_.size())
            throw MmuFault{a, write ? 0x60u : 0x40u, 0x400};
    }
    last_tlb_ = i;
    auto& e = tlb_[i];
    u32 pr = (e.data >> 5) & 3;
    if ((priv && write && pr == 0) || (!priv && (pr < 2 || (write && pr == 2))))
        throw MmuFault{a, write ? 0xc0u : 0xa0u, 0x100};
    if (write && !(e.data & 4))
        throw MmuFault{a, 0x80, 0x100};
    auto m = pagemask(e);
    return 0xa0000000 | ((e.data & 0x1ffffc00 & ~m) | (a & m));
}
void Machine::load_tlb() {
    auto& e = tlb_[(reg(0xff000010) >> 10) & 63];
    auto h = reg(0xff000000);
    e = {h & 0xfffffc00, h & 255, reg(0xff000004) & 0x1ffffdff, reg(0xff000034)};
}
u32 Machine::peek(u32 a, unsigned n) const {
    width(n);
    u32 p = a & 0x1fffffff;
    if (inside(a, 0xfd800000, 0x10000, n))
        return get(ilram_, (a - 0xfd800000) & 0x3fff, n);
    if (inside(a, 0xe5000000, xyram_.size(), n))
        return get(xyram_, a - 0xe5000000, n);
    if (inside(a, 0xfe200000, ocram_.size(), n))
        return get(ocram_, a - 0xfe200000, n);
    if (a < 0xe0000000 && inside(p, profile.ram_base, ram_.size(), n))
        return get(ram_, p - profile.ram_base, n);
    if (a < 0xe0000000 && inside(p, 0, flash_.size(), n))
        return get(flash_, p, n);
    throw Fault("peek supports mapped array memory only: " + hex(a));
}
u32 Machine::read(u32 a, unsigned n) {
    width(n);
    a = translate(a, false);
    u32 p = a & 0x1fffffff;
    if (a >= 0xe0000000) {
        if (inside(a, 0xfd800000, 0x10000, n))
            return get(ilram_, (a - 0xfd800000) & 0x3fff, n);
        if (inside(a, 0xe5000000, xyram_.size(), n))
            return get(xyram_, a - 0xe5000000, n);
        if (inside(a, 0xfe200000, ocram_.size(), n))
            return get(ocram_, a - 0xfe200000, n);
        return read_mmio(a, n);
    }
    if (inside(p, profile.ram_base, ram_.size(), n))
        return get(ram_, p - profile.ram_base, n);
    if (a >= 0xa4000000 && a < 0xc0000000)
        return read_mmio(a, n);
    if (p < 0x08000000)
        return flash_read(p, n);
    throw Fault("unmapped memory read: " + hex(a));
}
void Machine::write(u32 a, unsigned n, u32 v) {
    width(n);
    v &= mask(n);
    a = translate(a, true);
    u32 p = a & 0x1fffffff;
    if (a >= 0xe0000000) {
        if (inside(a, 0xfd800000, 0x10000, n)) {
            put(ilram_, (a - 0xfd800000) & 0x3fff, n, v);
            return;
        }
        if (inside(a, 0xe5000000, xyram_.size(), n)) {
            put(xyram_, a - 0xe5000000, n, v);
            return;
        }
        if (inside(a, 0xfe200000, ocram_.size(), n)) {
            put(ocram_, a - 0xfe200000, n, v);
            return;
        }
        write_mmio(a, n, v);
        return;
    }
    if (inside(p, profile.ram_base, ram_.size(), n)) {
        put(ram_, p - profile.ram_base, n, v);
        return;
    }
    if (a >= 0xa4000000 && a < 0xc0000000) {
        write_mmio(a, n, v);
        return;
    }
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
    if (!mmu_at_ && a < 0xa4000000) {
        const auto p = a & 0x1fffffff;
        if (p + 2 <= flash_.size())
            return timed_nor_ ? u16(flash_read(p, 2, true))
                              : u16((u16(flash_[p]) << 8) | flash_[p + 1]);
        if (inside(p, profile.ram_base, ram_.size(), 2)) {
            auto i = p - profile.ram_base;
            return u16((u16(ram_[i]) << 8) | ram_[i + 1]);
        }
    }
    return u16(read(a, 2));
}
u32 Machine::flash_read(u32 a, unsigned n, bool) {
    if (u64(a) + n > flash_.size())
        return mask(n);
    if (timed_nor_)
        return timed_nor_->read(flash_, a, n, cpu.cycles);
    if (erase_reads_ && (a & ~(profile.sector_bytes - 1)) == erase_sector_) {
        --erase_reads_;
        erase_toggle_ ^= 0x44;
        return (8 | erase_toggle_) * (0x01010101u >> ((4 - n) * 8));
    }
    return get(flash_, a, n);
}
void Machine::flash_program(u32 a, unsigned n, u32 v) {
    if (u64(a) + n > flash_.size())
        return;
    for (unsigned i = 0; i < n; ++i)
        flash_[a + i] &= u8(v >> (8 * (n - i - 1)));
}
void Machine::flash_write(u32 a, unsigned n, u32 v) {
    if (timed_nor_) {
        timed_nor_->write(flash_, a, n, v, cpu.cycles);
        dirty_ = true;
        return;
    }
    const auto off = a & 0xfff, cmd = v & 255;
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
        else if (cmd == 0x25) {
            buffer_.clear();
            nor_ = Nor::buffer_count;
        } else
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
            erase_sector_ = a & ~(profile.sector_bytes - 1);
            if (u64(erase_sector_) + profile.sector_bytes <= flash_.size()) {
                std::fill_n(flash_.begin() + erase_sector_, profile.sector_bytes, u8{0xff});
                erase_reads_ = 4;
            }
        } else if (off == 0xaaa && cmd == 0x10)
            std::fill(flash_.begin(), flash_.end(), u8{0xff});
        nor_ = Nor::idle;
        break;
    case Nor::buffer_count:
        buffer_left_ = (v & 65535) + 1;
        nor_ = Nor::buffer_data;
        break;
    case Nor::buffer_data:
        buffer_.push_back({a, n, v});
        if (!--buffer_left_)
            nor_ = Nor::buffer_confirm;
        break;
    case Nor::buffer_confirm:
        if (cmd == 0x29)
            for (auto w : buffer_)
                flash_program(w.addr, w.bytes, w.value);
        buffer_.clear();
        nor_ = Nor::idle;
        break;
    }
}
int Machine::irq_priority(u32 event, bool& masked) const {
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
u32 Machine::key_data(unsigned w) const {
    u32 cols = reg(0xa44b001a, 0xfff), rows = reg(0xa44b001c, 255) & 255, m = 0;
    if (cols & (1u << (2 * w)))
        m |= rows;
    if (cols & (2u << (2 * w)))
        m |= rows << 8;
    return keys_[w] & m;
}
void Machine::key_matrix(unsigned row, unsigned col, bool down) {
    if (row >= 8 || col >= 12)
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
    struct KeyBinding {
        std::string_view name;
        u8 code;
    };
    static constexpr KeyBinding map[] = {
        {"EXE", 0x15},   {"EXIT", 0x74},   {"MENU", 0x84},  {"SHIFT", 0x81}, {"ALPHA", 0x71},
        {"OPTN", 0x82},  {"VARS", 0x83},   {"AC/ON", 7},    {"DEL", 0x44},   {"UP", 0x86},
        {"DOWN", 0x75},  {"LEFT", 0x85},   {"RIGHT", 0x76}, {"F1", 0x91},    {"F2", 0x92},
        {"F3", 0x93},    {"F4", 0x94},     {"F5", 0x95},    {"F6", 0x96},    {"XTT", 0x61},
        {"LOG", 0x62},   {"LN", 0x63},     {"SIN", 0x64},   {"COS", 0x65},   {"TAN", 0x66},
        {"FRAC", 0x51},  {"FD", 0x52},     {"(", 0x53},     {")", 0x54},     {",", 0x55},
        {"STORE", 0x56}, {"SQUARE", 0x72}, {"^", 0x73},     {"0", 0x11},     {"1", 0x21},
        {"2", 0x22},     {"3", 0x23},      {"4", 0x31},     {"5", 0x32},     {"6", 0x33},
        {"7", 0x41},     {"8", 0x42},      {"9", 0x43},     {".", 0x12},     {"EXP", 0x13},
        {"NEG", 0x14},   {"+", 0x24},      {"-", 0x25},     {"*", 0x34},     {"/", 0x35}};
    if (action == "release-all") {
        keys_.fill(0);
        tap_queue_.clear();
        tap_active_ = 0;
        key_down_at_.clear();
        key_release_at_.clear();
        dirty_ = true;
        return;
    }
    constexpr u8 letters[] = {0x61, 0x62, 0x63, 0x64, 0x65, 0x66, 0x51, 0x52, 0x53,
                              0x54, 0x55, 0x56, 0x41, 0x42, 0x43, 0x31, 0x32, 0x33,
                              0x34, 0x35, 0x21, 0x22, 0x23, 0x24, 0x25, 0x11};
    if (k.size() == 1 && k[0] >= 'A' && k[0] <= 'Z') {
        if (action != "tap")
            throw Fault("letters require tap");
        tap_queue_.push_back(0x71);
        tap_queue_.push_back(letters[k[0] - 'A']);
        dirty_ = true;
        return;
    }
    const auto it = std::ranges::find(map, k, &KeyBinding::name);
    if (it == std::end(map))
        throw Fault("unknown key: " + k);
    const u8 code = it->code;
    if (action == "tap")
        tap_queue_.push_back(code);
    else if (action == "down") {
        key_release_at_.erase(code);
        key_down_at_[code] = cpu.cycles;
        key_matrix(7 - (code & 15), code >> 4, true);
    } else if (action == "up") {
        auto j = key_down_at_.find(code);
        if (j != key_down_at_.end() && cpu.cycles < j->second + 3 * scan_period)
            key_release_at_[code] = j->second + 3 * scan_period;
        else
            key_matrix(7 - (code & 15), code >> 4, false);
        key_down_at_.erase(code);
    } else
        throw Fault("unknown key action");
    dirty_ = true;
}
void Machine::scan_keys() {
    if (cpu.cycles < scan_next_)
        return;
    scan_next_ = cpu.cycles + scan_period;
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
    if (key_flags_ & key_ie_)
        request_irq(0xbe0, 13);
}
void Machine::drive_keys() {
    for (auto i = key_release_at_.begin(); i != key_release_at_.end();) {
        if (cpu.cycles >= i->second) {
            key_matrix(7 - (i->first & 15), i->first >> 4, false);
            i = key_release_at_.erase(i);
        } else
            ++i;
    }
    if (tap_active_) {
        if (cpu.cycles >= tap_release_) {
            key_matrix(7 - (tap_active_ & 15), tap_active_ >> 4, false);
            tap_active_ = 0;
            tap_next_ = cpu.cycles + 3 * scan_period;
        }
        return;
    }
    if (!tap_queue_.empty() && cpu.cycles >= tap_next_) {
        tap_active_ = tap_queue_.front();
        tap_queue_.pop_front();
        key_matrix(7 - (tap_active_ & 15), tap_active_ >> 4, true);
        tap_release_ = cpu.cycles + 3 * scan_period;
    }
}
u64 Machine::rtc_period() const {
    constexpr unsigned div[] = {0, 256, 64, 16, 4, 2, 1};
    unsigned p = (rtc2_ >> 4) & 7;
    return p == 7 ? 2 * profile.model_ips : p ? profile.model_ips / div[p] : 0;
}
void Machine::tick() {
    if (timed_nor_)
        timed_nor_->advance(flash_, cpu.cycles);
    tick_timers();
    scan_keys();
    if (usb_)
        sync_usb_irq();
    if (cpu.sleeping && (reg(0xa4150020) & 0x20) && (key_flags_ & 8))
        cpu.sleeping = false;
    if (rtc_period() && cpu.cycles >= rtc_next_) {
        rtc_next_ += rtc_period();
        rtc2_ |= 0x80;
        request_irq(0xaa0, 9);
    }
    if (!adc_mode_) {
        if (cpu.cycles >= timer_next_) {
            timer_next_ = cpu.cycles + 30000;
            regs_[0xa4610088] |= 0xc000;
            request_irq(0x560, 8);
        }
    } else {
        if (adc_sw_ && cpu.cycles >= adc_sw_done_) {
            adc_sw_ = false;
            regs_[0xa4610088] |= 0xc000;
            request_irq(0x560, 8);
        }
        if (adc_armed_ && cpu.idle >= adc_done_) {
            adc_armed_ = false;
            regs_[0xa461008c] &= ~0x8000;
            regs_[0xa4610088] |= 0xc000;
            request_irq(0x560, 8);
        }
    }
}
u64 Machine::next_event() const {
    u64 d = std::min(scan_next_, next_timer_event());
    if (timed_nor_)
        d = std::min(d, timed_nor_->deadline());
    if (rtc_period())
        d = std::min(d, rtc_next_);
    if (!adc_mode_)
        d = std::min(d, timer_next_);
    if (adc_sw_)
        d = std::min(d, adc_sw_done_);
    if (adc_armed_ && cpu.sleeping)
        d = std::min(d, cpu.cycles + (adc_done_ > cpu.idle ? adc_done_ - cpu.idle : 0));
    if (tap_active_)
        d = std::min(d, tap_release_ ? tap_release_ - 1 : 0);
    else if (!tap_queue_.empty())
        d = std::min(d, tap_next_ ? tap_next_ - 1 : 0);
    for (auto [k, t] : key_release_at_)
        d = std::min(d, t);
    return d;
}
void Machine::run(u64 n) {
    if (n > never - cpu.cycles)
        throw Fault("cycle overflow");
    const auto end = cpu.cycles + n;
    dirty_ = true;
    while (cpu.cycles < end && !at_breakpoint()) {
        if (dirty_ || cpu.cycles >= next_event()) {
            dirty_ = false;
            tick();
            step();
            drive_keys();
            continue;
        }
        auto stop = std::min(end, next_event());
        if (cpu.sleeping && pending_.empty()) {
            cpu.idle += stop - cpu.cycles;
            cpu.cycles = stop;
            continue;
        }
        while (cpu.cycles < stop && !dirty_ && !cpu.sleeping && !at_breakpoint())
            step();
        if (cpu.sleeping && !pending_.empty())
            step();
    }
    if (timed_nor_)
        timed_nor_->advance(flash_, cpu.cycles);
}
u32 Machine::read_mmio(u32 raw, unsigned n) {
    const auto a = mmio_alias(raw);
    if (sd_ && a >= SdController::base && a < SdController::base + 0x100)
        return sd_->read(a - SdController::base, n);
    if (usb_ && a >= UsbController::base && a < UsbController::base + 0x1000)
        return usb_->read(a - UsbController::base, n);
    const u32 b = a & ~0xfffu, o = a & 0xfff;
    if (usb_ && a == 0xa4050162 && n == 1)
        return (reg(a) & ~2u) | (usb_->attached() ? 2 : 0);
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
        if (!(a & 0x10000))
            return lcd_counter_ & 3;
        return (lcd_reg_ == 7 || lcd_reg_ == 10) ? lcd[(lcd_row_ & 63) * 16 + (lcd_col_ & 15)] : 0;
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
        if (o == 0x60)
            return 0;
        if (o == 0)
            return reg(a) & 0x7fffffff;
    }
    if (b == 0xa4610000) {
        if (o == 0x82 || o == 0x84)
            return 0x7140;
        if (o >= 0x88 && o < 0x8c)
            return reg(0xa4610088);
    }
    if (a >= 0xa413fec0 && a < 0xa413ff00) {
        const auto cyc = cpu.cycles, sec = cyc / profile.model_ips;
        auto bcd = [](u64 v) { return u32((v / 10) * 16 + v % 10); };
        switch (a - 0xa413fec0) {
        case 0:
            return u32((cyc % profile.model_ips) * 128 / profile.model_ips) & 127;
        case 2:
            return bcd(sec % 60);
        case 4:
            return bcd(sec / 60 % 60);
        case 6:
            return bcd(sec / 3600 % 24);
        case 8:
            return u32((sec / 86400 + 5) % 7);
        case 0xa:
            return 1;
        case 0xc:
            return 1;
        case 0xe:
            return 0x2010;
        case 0x1c:
            return rtc1_;
        case 0x1e:
            return rtc2_;
        default:
            return reg(a);
        }
    }
    if (a >= 0xa4130000 && a < 0xa4140000)
        return (++free_counter_) & mask(n);
    if (b == 0xa44a0000 && o == 0x60)
        return 0x8000;
    if (b == 0xa44d0000 || b == 0xa4490000)
        return timer_read(a);
    if (b == 0xfe008000 && (o & 15) == 12)
        return reg(a, 2);
    if (b == 0xff000000) {
        if (o == 0x24)
            return reg(a, 0x0a02);
        if (o == 0x30)
            return 0x10300b00;
        if (o == 0x44)
            return 0x00002c00;
    }
    if (a >= 0xf6000000 && a < 0xf8000000) {
        const auto& e = tlb_[(a >> 8) & 63];
        return a < 0xf7000000   ? e.vpn | ((e.data & 4) << 7) | (e.data & 0x100) | e.asid
               : a < 0xf7800000 ? e.data
                                : e.ptea;
    }
    if (b == 0xa4cb0000) {
        if ((o & 15) == 12)
            return reg(0xa4cb000c);
        if ((o & 15) == 0)
            return reg(0xa4cb0000) ? 0x10040000 : 0x10000;
    }
    if (std::find(std::begin(regblock), std::end(regblock), b) != std::end(regblock))
        return reg(a);
    ++unknown_[raw];
    if (strict_)
        throw Fault("unknown MMIO read: " + hex(raw));
    return 0;
}
void Machine::write_mmio(u32 raw, unsigned n, u32 v) {
    const auto a = mmio_alias(raw), b = a & ~0xfffu, o = a & 0xfff;
    dirty_ = true;
    if (usb_ && a >= UsbController::base && a < UsbController::base + 0x1000) {
        usb_->write(a - UsbController::base, n, v);
        sync_usb_irq();
        return;
    }
    if (usb_ && b == 0xa4140000 && n == 1 && (o == 0x44 || o == 0x64)) {
        if (o == 0x44)
            regs_[b + 0x44] |= v;
        else
            regs_[b + 0x44] &= ~v;
        sync_usb_irq();
        return;
    }
    if (sd_ && a >= SdController::base && a < SdController::base + 0x100) {
        sd_->write(a - SdController::base, n, v);
        return;
    }
    if (a >= 0xb4000000 && a < 0xb4020000) {
        for (unsigned i = n; i > 0; --i) {
            u8 ch = u8(v >> (8 * (i - 1)));
            if (!(a & 0x10000)) {
                lcd_reg_ = ch;
                continue;
            }
            switch (lcd_reg_) {
            case 1:
                lcd_counter_ = ch & 3;
                break;
            case 4:
                if (ch & 128)
                    lcd_row_ = ch & 63;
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
                auto& p = lcd[(lcd_row_ & 63) * 16 + (lcd_col_ & 15)];
                ++lcd_writes;
                if (p != ch) {
                    p = ch;
                    ++lcd_generation;
                }
                if (lcd_reg_ == 10 || lcd_counter_ == 1)
                    lcd_col_ = (lcd_col_ + 1) & 15;
                else if (!lcd_counter_)
                    lcd_col_ = (lcd_col_ - 1) & 15;
                else if (lcd_counter_ == 3)
                    lcd_row_ = (lcd_row_ + 1) & 63;
                else
                    lcd_row_ = (lcd_row_ - 1) & 63;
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
        if (o == 0x88 && (v & 0x2000)) {
            adc_mode_ = adc_sw_ = true;
            adc_sw_done_ = cpu.cycles + profile.model_ips / 10000;
            v &= ~0x2000;
        }
        if (o >= 0x88 && o < 0x8c) {
            regs_[0xa4610088] = v;
            return;
        }
        if (o == 0x8c) {
            adc_armed_ = v & 0x8000;
            if (adc_armed_) {
                adc_mode_ = true;
                adc_done_ = cpu.idle + profile.model_ips / 64;
            }
        }
    }
    if (a >= 0xa413fec0 && a < 0xa413ff00) {
        if (a == 0xa413fedc) {
            rtc1_ = v & 255;
            return;
        }
        if (a == 0xa413fede) {
            auto prev = rtc_period();
            rtc2_ = v & 255;
            auto p = rtc_period();
            if (p && (p != prev || !rtc_next_))
                rtc_next_ = (cpu.cycles / p + 1) * p;
            return;
        }
        regs_[a] = v;
        return;
    }
    if (a >= 0xa4130000 && a < 0xa4140000) {
        regs_[a] = v;
        return;
    }
    if (b == 0xa44d0000 || b == 0xa4490000) {
        timer_write(a, v);
        return;
    }
    if (b == 0xa4140000 && o == 0x24 && n == 1) {
        regs_[a] &= v;
        return;
    }
    if (a == 0xff000010) {
        if (v & 4) {
            for (auto& e : tlb_)
                e.data &= ~0x100u;
            v &= ~4u;
        }
        mmu_at_ = v & 1;
    }
    if (a >= 0xf6000000 && a < 0xf8000000) {
        auto& e = tlb_[(a >> 8) & 63];
        if (a >= 0xf7800000)
            e.ptea = v;
        else if (a >= 0xf7000000)
            e.data = v & 0x1ffffdff;
        else {
            auto setvd = [&](TlbEntry& x) {
                x.data = (x.data & ~0x104u) | (v & 0x100) | ((v >> 7) & 4);
            };
            if (!(a & 0x80)) {
                e.vpn = v & 0xfffffc00;
                e.asid = v & 255;
                setvd(e);
            } else
                for (auto& x : tlb_)
                    if (!((v ^ x.vpn) & ~pagemask(x) & 0xfffffc00) &&
                        ((x.data & 2) || (reg(0xff000010) & 0x100) || x.asid == (v & 255)))
                        setvd(x);
        }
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
    if (b == 0xfe008000 && (o & 15) == 12 && o >= 0x2c && o <= 0x8c &&
        (v & 3) == 1) { // bounded instantaneous DMA; no host addresses
        const u32 off = a - 12;
        auto src = reg(off), dst = reg(off + 4), count = reg(off + 8) & 0xffffff;
        constexpr unsigned sizes[] = {1, 2, 4, 16, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32};
        unsigned unit = sizes[((v >> 3) & 3) | ((v >> 18) & 12)];
        if (src % unit || dst % unit) {
            regs_[0xfe008060] |= 4;
            regs_[a] = v;
            return;
        }
        if (u64(count) * unit > 0x400000)
            throw Fault("DMA exceeds research model transfer limit");
        auto dmaaddr = [](u32 x) {
            return x >= 0xe5000000 && x < 0xe5210000 ? x : 0xa0000000 | (x & 0x1fffffff);
        };
        std::array<u8, 32> data{};
        for (u32 i = 0; i < count; ++i) {
            for (unsigned j = 0; j < unit; ++j)
                data[j] = u8(read(dmaaddr(src + j), 1));
            for (unsigned j = 0; j < unit; ++j)
                write(dmaaddr(dst + j), 1, data[j]);
            unsigned sm = (v >> 12) & 3, dm = (v >> 14) & 3;
            if (sm == 1)
                src += unit;
            else if (sm == 2)
                src -= unit;
            if (dm == 1)
                dst += unit;
            else if (dm == 2)
                dst -= unit;
        }
        regs_[a] = v | 2;
        if (v & 4) {
            unsigned ch = o < 0x60 ? (o - 0x20) / 16 : o == 0x7c ? 4 : 5;
            constexpr u32 ev[] = {0x800, 0x820, 0x840, 0x860, 0xb80, 0xba0};
            request_irq(ev[ch], 0);
        }
        return;
    }
    if (std::find(std::begin(regblock), std::end(regblock), b) != std::end(regblock)) {
        regs_[a] = v;
        return;
    }
    ++unknown_[raw];
    if (strict_)
        throw Fault("unknown MMIO write: " + hex(raw));
}
void Machine::enable_usb() {
    if (!timed_nor_)
        throw Fault("virtual USB requires timed NOR");
    if (!usb_)
        usb_ = std::make_unique<UsbController>();
    dirty_ = true;
}
UsbHost Machine::usb_host() {
    if (!usb_ || has_breakpoint_)
        throw Fault("virtual USB requires enabled controller and debugger off");
    return UsbHost(*this, *usb_);
}
void Machine::usb_connect(bool on) {
    if (!usb_)
        throw Fault("virtual USB not enabled");
    const bool old = usb_->attached();
    usb_->connect(on);
    if (old != on) {
        auto sense = (reg(0xa414001c) >> 12) & 3;
        if (sense == 3 || (sense == 2 && on) || (sense == 1 && !on) || (sense == 0 && !on))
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
    auto sense = (reg(0xa414001c) >> 12) & 3;
    if (!sense) {
        if (usb_->attached())
            regs_[0xa4140024] &= ~0x40u;
        else
            regs_[0xa4140024] |= 0x40;
    }
    clear(0x620);
    auto level = (reg(0xa4140010) >> 24) & 15;
    if ((reg(0xa4140024) & 0x40) && !(reg(0xa4140044) & 0x40) && level)
        raise_irq(0x620, level);
}
void Machine::attach_sd(std::span<const u8> image) {
    if (!timed_nor_ || cpu.cycles || sd_)
        throw Fault("SDHI requires a fresh timed machine");
    sd_ = std::make_unique<SdController>(image);
}
std::optional<NorStatus> Machine::nor_status() const {
    if (!timed_nor_)
        return std::nullopt;
    return timed_nor_->status(cpu.cycles);
}
std::unique_ptr<Machine> Machine::cold_restart(std::optional<CutOutcome> cut) {
    std::optional<NorProfile> profile_copy;
    if (timed_nor_) {
        timed_nor_->advance(flash_, cpu.cycles);
        if (cut)
            timed_nor_->cut(flash_, cpu.cycles, *cut);
        else if (timed_nor_->status(cpu.cycles).busy)
            throw Fault("cold restart requires explicit busy NOR cut outcome");
        profile_copy = timed_nor_->profile();
    } else if (cut)
        throw Fault("power cut requires timed NOR");
    auto fresh = std::unique_ptr<Machine>(
        new Machine(flash_, strict_, std::move(profile_copy), true, profile.id));
    if (sd_)
        fresh->attach_sd(sd_->image());
    fresh->gpio_keys_ = gpio_keys_;
    return fresh;
}
std::string Machine::status_json() const {
    std::ostringstream s;
    s << "{\"pc\":\"" << hex(cpu.pc) << "\",\"pr\":\"" << hex(cpu.pr) << "\",\"sr\":\""
      << hex(cpu.sr) << "\",\"cycles\":" << cpu.cycles << ",\"executed\":" << cpu.cycles - cpu.idle
      << ",\"interrupts\":" << cpu.interrupts << ",\"exceptions\":" << cpu.exceptions
      << ",\"illegal\":" << cpu.illegal << ",\"lcd_writes\":" << lcd_writes
      << ",\"lcd_generation\":" << lcd_generation
      << ",\"sleeping\":" << (cpu.sleeping ? "true" : "false")
      << ",\"breakpoint\":" << (at_breakpoint() ? "true" : "false") << ",\"registers\":[";
    for (unsigned i = 0; i < 16; ++i) {
        if (i)
            s << ',';
        s << cpu.r[i];
    }
    s << "],\"unknown_mmio\":{";
    bool first = true;
    for (auto [a, c] : unknown_) {
        if (!first)
            s << ',';
        first = false;
        s << '"' << hex(a) << "\":" << c;
    }
    s << '}';
    if (auto n = nor_status()) {
        s << ",\"nor\":{\"busy\":" << (n->busy ? "true" : "false") << ",\"mode\":\"" << n->mode
          << "\",\"operation\":\"" << n->operation << "\",\"offset\":" << n->offset
          << ",\"remaining_cycles\":" << n->remaining << ",\"program_words\":" << n->programs
          << ",\"sector_erases\":" << n->erases << ",\"rejected_commands\":" << n->rejected << '}';
    }
    if (audit_boot_)
        s << ",\"boot_fetches\":" << boot_fetches_ << ",\"boot_first_outside\":"
          << (boot_outside_ ? std::to_string(*boot_outside_) : "null");
    if (usb_)
        s << ",\"usb\":{\"attached\":" << (usb_->attached() ? "true" : "false")
          << ",\"ready\":" << (usb_->ready() ? "true" : "false")
          << ",\"p7_active\":" << (usb_->active() ? "true" : "false") << '}';
    if (sd_)
        s << ",\"sd\":{\"present\":" << (sd_->image().empty() ? "false" : "true")
          << ",\"sectors_read\":" << sd_->sectors_read() << ",\"commands\":" << sd_->trace().size()
          << '}';
    s << '}';
    return s.str();
}
} // namespace emu98
