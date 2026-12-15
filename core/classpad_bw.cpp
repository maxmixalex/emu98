#include "emu98/classpad_bw.hpp"
#include "emu98/detail/rtc_divider.hpp"

#include <algorithm>
#include <sstream>
#include <utility>

namespace emu98::classpad_bw {
namespace {
constexpr std::array catalog{
    ModelInfo{Model::cp300, "classpad-300", "ClassPad 300", CpuFamily::sh3_candidate, "SH7291"},
    ModelInfo{Model::cp300_plus, "classpad-300-plus", "ClassPad 300 Plus", CpuFamily::sh3_candidate,
              "SH7291 / SH7337 (conflicting reports)"},
    ModelInfo{Model::cp330, "classpad-330", "ClassPad 330", CpuFamily::sh3_candidate,
              "SH7291 / SH7337 (conflicting reports)"},
    ModelInfo{Model::cp330_plus, "classpad-330-plus", "ClassPad 330 Plus",
              CpuFamily::sh4a_candidate, "SH7305"},
};
constexpr u64 external_end = 0x20000000;
constexpr std::size_t max_image = 64 * 1024 * 1024;
struct PortDescriptor {
    char port;
    u32 control, data;
    u16 reset, control_mask;
    u8 pins;
};
// CPU7291.dll register descriptors and initialization handlers, not
// inherited from the fx-series PFC. In particular M is at +0x118/+0x138
// rather than +0x116/+0x136; the latter pair is the SC port.
constexpr PortDescriptor ports[] = {
    {'A', 0xa4000100, 0xa4000120, 0x0000, 0xffff, 0xff},
    {'B', 0xa4000102, 0xa4000122, 0x0000, 0xffff, 0xff},
    {'C', 0xa4000104, 0xa4000124, 0xf000, 0xffff, 0xff},
    {'D', 0xa4000106, 0xa4000126, 0xf0cc, 0xffff, 0xff},
    {'E', 0xa4000108, 0xa4000128, 0xa0ba, 0xffff, 0xff},
    {'F', 0xa400010a, 0xa400012a, 0x22aa, 0xffff, 0xff},
    {'G', 0xa400010c, 0xa400012c, 0x0200, 0xffff, 0xff},
    {'H', 0xa400010e, 0xa400012e, 0x3c00, 0x3fff, 0x7f},
    {'J', 0xa4000110, 0xa4000130, 0x0000, 0xffff, 0xff},
    {'K', 0xa4000112, 0xa4000132, 0x0000, 0xffff, 0xff},
    {'L', 0xa4000114, 0xa4000134, 0x0000, 0x00ff, 0x0f},
    {'M', 0xa4000118, 0xa4000138, 0x20aa, 0x33ff, 0x5f},
    {'N', 0xa400011a, 0xa400013a, 0xaaaa, 0xffff, 0xff},
};
static_assert(std::size(ports) == 13);

// SH7305 register inventory, SH7724 manual REJ09B0560 section 48.
// The latter is a reference hypothesis, NOT measured ClassPad reset data.
// SH7305-specific Port P has no established reset value; leave it strict.
constexpr PortDescriptor sh7305_ports[] = {
    {'A', 0xa4050100, 0xa4050120, 0x0000, 0xffff, 0xff},
    {'B', 0xa4050102, 0xa4050122, 0x0000, 0xffff, 0xff},
    {'C', 0xa4050104, 0xa4050124, 0xaaaa, 0xffff, 0xff},
    {'D', 0xa4050106, 0xa4050126, 0xaaaa, 0xffff, 0xff},
    {'E', 0xa4050108, 0xa4050128, 0xaaaa, 0xffff, 0xff},
    {'F', 0xa405010a, 0xa405012a, 0xaaaa, 0xffff, 0xff},
    {'G', 0xa405010c, 0xa405012c, 0x0555, 0x0fff, 0x3f},
    {'H', 0xa405010e, 0xa405012e, 0xaaaa, 0xffff, 0xff},
    {'J', 0xa4050110, 0xa4050130, 0x0000, 0xfcff, 0xef},
    {'K', 0xa4050112, 0xa4050132, 0xaaaa, 0xffff, 0xff},
    {'L', 0xa4050114, 0xa4050134, 0xaaaa, 0xffff, 0xff},
    {'M', 0xa4050116, 0xa4050136, 0xaaaa, 0xffff, 0xff},
    {'N', 0xa4050118, 0xa4050138, 0xaaaa, 0xffff, 0xff},
    {'Q', 0xa405011a, 0xa405013a, 0x0000, 0xffff, 0xff},
    {'R', 0xa405011c, 0xa405013c, 0x0000, 0xffff, 0xff},
    {'S', 0xa405011e, 0xa405013e, 0x2aaa, 0x3fff, 0x7f},
    {'T', 0xa4050140, 0xa4050160, 0x0000, 0xffff, 0xff},
    {'U', 0xa4050142, 0xa4050162, 0xaaaa, 0xffff, 0xff},
    {'V', 0xa4050144, 0xa4050164, 0xaaaa, 0xffff, 0xff},
};
std::span<const PortDescriptor> gpio_ports(const Map& map) {
    if (map.sh7291_init)
        return ports;
    if (map.sh7724_pfc)
        return sh7305_ports;
    return {};
}

u32 physical(u32 address) noexcept {
    return address >= 0x80000000 && address < 0xc0000000 ? address & 0x1fffffff : address;
}
bool covers(u32 base, std::size_t size, u32 address, std::size_t count) noexcept {
    return address >= base && u64(address) - base <= size && count <= size - (u64(address) - base);
}
void validate_map(std::size_t rom_size, const Map& m) {
    if (!rom_size || rom_size > max_image || !m.ram_size || m.ram_size > max_image ||
        u64(m.rom_base) + rom_size > external_end || u64(m.ram_base) + m.ram_size > external_end)
        throw Fault("invalid external ROM/RAM mapping");
    if (m.ram_load) {
        if (!covers(m.ram_base, m.ram_size, physical(*m.ram_load), rom_size))
            throw Fault("initial image is outside mapped RAM");
        if ((m.entry & 1) || !covers(physical(*m.ram_load), rom_size, physical(m.entry), 2))
            throw Fault("entry is not an aligned address in the loaded RAM image");
    } else {
        if (u64(m.rom_base) < u64(m.ram_base) + m.ram_size &&
            u64(m.ram_base) < u64(m.rom_base) + rom_size)
            throw Fault("ROM and RAM mappings overlap");
        if ((m.entry & 1) || !covers(m.rom_base, rom_size, physical(m.entry), 2))
            throw Fault("entry is not an aligned ROM address");
    }
    if (m.stack && ((*m.stack & 3) || !covers(m.ram_base, m.ram_size, physical(*m.stack), 0)))
        throw Fault("stack is outside mapped RAM or unaligned");
}
struct StopAccess : Fault {
    BusStop stop;
    explicit StopAccess(BusStop s) : Fault(s.reason), stop(std::move(s)) {}
};
[[noreturn]] void stop_access(Access access, u32 address, unsigned width, std::string reason,
                              std::optional<u32> value = {}) {
    throw StopAccess({access, address, width, std::move(reason), value});
}
void check_access(Access access, u32 address, unsigned width) {
    if ((width != 1 && width != 2 && width != 4) || address % width)
        stop_access(access, address, width, "invalid width or unaligned access");
}
void check_pixel(unsigned x, unsigned y) {
    if (x >= lcd_width || y >= lcd_height)
        throw Fault("ClassPad pixel outside LCD");
}
void validate_rect(PanelRect p) {
    if (p.width < 2 || p.height < 2)
        throw Fault("digitizer rectangle must be at least 2x2");
}
bool inside(PanelRect p, int x, int y) noexcept {
    return std::int64_t(x) >= p.x && std::int64_t(x) - p.x < p.width && std::int64_t(y) >= p.y &&
           std::int64_t(y) - p.y < p.height;
}
u16 normalize(int v, int origin, int size) noexcept {
    const auto extent = std::int64_t(size) - 1;
    const auto delta = std::clamp(std::int64_t(v) - origin, std::int64_t(0), extent);
    return u16((delta * 65535 + extent / 2) / extent);
}
} // namespace

std::span<const ModelInfo> models() noexcept {
    return catalog;
}
const ModelInfo& model_info(Model model) {
    for (const auto& item : catalog)
        if (item.model == model)
            return item;
    throw Fault("unknown ClassPad model");
}
const ModelInfo& model_info(std::string_view id) {
    for (const auto& item : catalog)
        if (item.id == id)
            return item;
    throw Fault("unknown ClassPad model ID");
}
bool Frame::pixel(unsigned x, unsigned y) const {
    check_pixel(x, y);
    return (bytes[y * lcd_stride + x / 8] & (0x80 >> (x % 8))) != 0;
}
void Frame::set_pixel(unsigned x, unsigned y, bool dark) {
    check_pixel(x, y);
    auto& b = bytes[y * lcd_stride + x / 8];
    const auto mask = u8(0x80 >> (x % 8));
    b = dark ? u8(b | mask) : u8(b & ~mask);
}
Frame Frame::from_rows(std::span<const u8> data, unsigned stride, bool lsb_first, bool invert) {
    if (stride < lcd_stride || u64(stride) * (lcd_height - 1) + lcd_stride > data.size())
        throw Fault("incomplete or invalid ClassPad framebuffer");
    Frame frame;
    for (unsigned y = 0; y < lcd_height; ++y)
        for (unsigned x = 0; x < lcd_width; ++x) {
            const unsigned bit = lsb_first ? x % 8 : 7 - x % 8;
            const bool dark = (data[std::size_t(y) * stride + x / 8] & (1u << bit)) != 0;
            frame.set_pixel(x, y, dark != invert);
        }
    return frame;
}
bool Digitizer::contact(u16 x, u16 y, bool down) noexcept {
    if (!down && !state_.down)
        return false;
    if (state_.x == x && state_.y == y && state_.down == down)
        return false;
    state_.x = x;
    state_.y = y;
    state_.down = down;
    ++state_.generation;
    return true;
}
bool Digitizer::press(PanelRect panel, int x, int y) {
    validate_rect(panel);
    if (state_.down || !inside(panel, x, y))
        return false;
    return contact(normalize(x, panel.x, panel.width), normalize(y, panel.y, panel.height), true);
}
bool Digitizer::move(PanelRect panel, int x, int y) {
    if (!state_.down)
        return false;
    validate_rect(panel);
    return contact(normalize(x, panel.x, panel.width), normalize(y, panel.y, panel.height), true);
}
bool Digitizer::release(PanelRect panel, int x, int y) {
    if (!state_.down)
        return false;
    if (panel.width < 2 || panel.height < 2)
        return cancel();
    return contact(normalize(x, panel.x, panel.width), normalize(y, panel.y, panel.height), false);
}
bool Digitizer::cancel() noexcept {
    return contact(state_.x, state_.y, false);
}
std::optional<u16> Digitizer::sample(bool y_axis, unsigned bits, bool reverse) const {
    if (bits < 1 || bits > 16)
        throw Fault("ADC resolution outside 1..16 bits");
    if (!state_.down)
        return std::nullopt;
    const u32 value = y_axis ? state_.y : state_.x;
    return u16(((reverse ? 65535u - value : value) * u64((1u << bits) - 1) + 32767) / 65535);
}

Probe::Probe(Model model, std::span<const u8> rom, Map map) : model_(model), map_(map) {
    (void)model_info(model_);
    if (map_.sh7305_reset && model_ != Model::cp330_plus)
        throw Fault("SH7305 reset hardware is only available for ClassPad 330 Plus");
    if (map_.sh7291_init && model_ == Model::cp330_plus)
        throw Fault("SH7291 initialization is not available for ClassPad 330 Plus");
    if (map_.sh7291_init) {
        // SH7291 CPU7291.dll register descriptors and SH7705 INTC semantics:
        // 16-bit priorities, power-on value zero; no interrupts generated yet.
        for (u32 address : {0xfffffee2u, 0xfffffee4u, 0xa4000016u, 0xa4000018u, 0xa400001au,
                            0xa4080000u, 0xa4080002u, 0xa4080004u})
            boot_registers_[address] = 0;
        for (u32 address : {0xa4000004u, 0xa4000006u, 0xa4000008u})
            boot_registers_[address] = 0;
    }
    if (map_.sh7724_pfc && !map_.sh7305_reset)
        throw Fault("SH7724 PFC reference requires SH7305 reset mode");
    for (const auto& p : gpio_ports(map_))
        boot_registers_[p.control] = p.reset;
    if (map_.pull_seed) {
        if (!map_.sh7724_pfc)
            throw Fault("pull seed requires explicit PFC reference");
        for (u32 addr = 0xa4050190; addr <= 0xa405019f; ++addr)
            boot_registers_[addr] = *map_.pull_seed;
        for (u32 addr :
             {0xa40501c0u, 0xa40501c1u, 0xa40501c2u, 0xa40501c3u, 0xa40501c5u, 0xa40501c6u})
            boot_registers_[addr] = *map_.pull_seed;
    }
    if (map_.rtc_hz && (!map_.sh7305_reset || *map_.rtc_hz < 128 || *map_.rtc_hz > 1'000'000'000))
        throw Fault("invalid RTC clock hypothesis");
    if (map_.pll_seed) {
        if (!map_.sh7305_reset)
            throw Fault("PLL seed requires SH7305 reset mode");
        boot_registers_[0xa4150024] = *map_.pll_seed;
        boot_registers_[0xa4150060] = 0; // stable before the first transition
    }
    if (map_.sh7305_reset)
        boot_registers_[0xff000024] = 0; // SH4A architectural power-on EXPEVT
    if (map_.frq_seed) {
        if (!map_.pll_seed)
            throw Fault("FRQCR seed requires explicit PLL seed");
        boot_registers_[0xa4150000] = *map_.frq_seed & 0x7fffffffu;
    }
    if (map_.sh7291_init) {
        boot_registers_[0xffffff80] = 0x1003; // CPU7291 FRQCR reset
        for (u32 address : {0xfffffee0u, 0xa4000010u, 0xa4000012u, 0xa4000014u, 0xa4000116u})
            boot_registers_[address] = 0;
    }
    validate_map(rom.size(), map_);
    ram_.resize(map_.ram_size);
    if (map_.ram_load)
        initialize_ram(*map_.ram_load, rom);
    else
        rom_.assign(rom.begin(), rom.end());
    cpu_.pc = map_.entry;
    if (map_.stack)
        cpu_.r[15] = *map_.stack;
}
std::span<u8> Probe::ram_at(u32 address, std::size_t size) {
    const u32 p = physical(address);
    if (!covers(map_.ram_base, ram_.size(), p, size))
        throw Fault("requested span is outside mapped RAM");
    return std::span<u8>(ram_).subspan(p - map_.ram_base, size);
}
std::span<const u8> Probe::ram_at(u32 address, std::size_t size) const {
    const u32 p = physical(address);
    if (!covers(map_.ram_base, ram_.size(), p, size))
        throw Fault("requested span is outside mapped RAM");
    return std::span<const u8>(ram_).subspan(p - map_.ram_base, size);
}
void Probe::attach_boot_rom(u32 base, std::span<const u8> image) {
    if (!map_.ram_load || cpu_.cycles || terminal_ || !rom_.empty())
        throw Fault("Boot ROM can only be attached once before RAM-entry execution");
    if (image.empty() || image.size() > max_image || u64(base) + image.size() > external_end ||
        (u64(base) < u64(map_.ram_base) + map_.ram_size &&
         u64(map_.ram_base) < u64(base) + image.size()))
        throw Fault("invalid or overlapping Boot ROM mapping");
    rom_.assign(image.begin(), image.end());
    map_.rom_base = base;
}
void Probe::initialize_ram(u32 address, std::span<const u8> data) {
    if (cpu_.cycles || terminal_)
        throw Fault("RAM initialization only permitted before execution");
    const auto dest = ram_at(address, data.size());
    std::copy(data.begin(), data.end(), dest.begin());
}
Frame Probe::capture(u32 address, unsigned stride, bool lsb_first, bool invert) const {
    const u64 size = u64(stride) * (lcd_height - 1) + lcd_stride;
    if (stride < lcd_stride || size > ram_.size())
        throw Fault("invalid ClassPad framebuffer stride");
    return Frame::from_rows(ram_at(address, std::size_t(size)), stride, lsb_first, invert);
}
// The BSC/CPG configuration subset is deliberately limited to known
// register addresses and widths. Bus wait cycles and module clocks are not
// simulated; reads of unknown reset values still stop rather than inventing 0.
bool Probe::boot_register(u32 address, unsigned width) const noexcept {
    if (map_.sh7291_init && width == 2) {
        switch (address) {
        case 0xffffff80: // FRQCR
        case 0xfffffee0:
        case 0xa4000010:
        case 0xa4000012:
        case 0xa4000014: // INTC config
        case 0xa4000116: // SCPCR config, no serial function
        case 0xfffffee2:
        case 0xfffffee4: // IPRA/B
        case 0xa4000016:
        case 0xa4000018:
        case 0xa400001a: // IPRC/D/E
        case 0xa4080000:
        case 0xa4080002:
        case 0xa4080004: // IPRF/G/H
            return true;
        default:
            break;
        }
    }
    // SH7291 IRR0..2 are byte-wide interrupt request flags. This initial
    // interrupt-free model has no pending sources; guest writes cannot
    // manufacture an interrupt request. Wider accesses remain strict.
    if (map_.sh7291_init && width == 1 &&
        (address == 0xa4000004 || address == 0xa4000006 || address == 0xa4000008))
        return true;
    if (!map_.sh7305_reset)
        return false;
    // SH7305 PFC configuration registers (not data registers or pin wiring).
    // Names and access widths: SimonLothar's SH7305 register inventory,
    // corroborated by the gint PFC layout. In particular 0xa4050186 is DRVCRA.
    if (width == 2) {
        if ((address >= 0xa4050100 && address <= 0xa405011e) ||
            (address >= 0xa405014c && address <= 0xa405015e) ||
            (address >= 0xa4050180 && address <= 0xa405018a))
            return true;
        switch (address) {
        case 0xa4050140: // PTCR
        case 0xa4050142: // PUCR
        case 0xa4050144: // PVCR
        case 0xa40501c8: // PSELG
        case 0xa40501d6: // PSELH
            return true;
        default:
            return false;
        }
    }
    if (width == 1)
        return (address >= 0xa4050190 && address <= 0xa405019f) ||
               (address >= 0xa40501c0 && address <= 0xa40501c3) || address == 0xa40501c5 ||
               address == 0xa40501c6;
    if (width != 4)
        return false;
    // CMNCR, CS0..6B BCR/WCR, SDCR and SDRAM refresh control.
    if (address >= 0xfec10000 && address <= 0xfec10050 && !(address & 3))
        return true;
    switch (address) {
    case 0xa4150000: // FRQCR
    case 0xa4150024: // PLLCR
    case 0xa4150050: // FLLFRQ
        return map_.pll_seed.has_value();
    case 0xa4150008: // FSICLKCR
    case 0xa4150010: // DDCLKCR
    case 0xa4150014: // USBCLKCR
    case 0xa415003c: // SPUCLKCR
        return map_.pll_seed.has_value();
    case 0xa4150028: // PLL2CR
    case 0xa4150044: // SSCGCR
    case 0xa4150020: // STBCR, observed longword access by the reset code.
    case 0xa4150030: // MSTPCR0
    case 0xa4150034: // MSTPCR1
    case 0xa4150038: // MSTPCR2
    case 0xff000000: // PTEH
    case 0xff000004: // PTEL
    case 0xff000010: // MMUCR
    case 0xff000024: // EXPEVT
    case 0xff000020: // TRA
    case 0xff000028: // INTEVT
    case 0xff000034: // PTEA
    case 0xff00001c: // CCR
        return true;
    default:
        return false;
    }
}
std::span<u8> Probe::mapped_ram(u32 address, unsigned width) {
    const auto p = physical(address);
    if (covers(map_.ram_base, ram_.size(), p, width))
        return ram_at(address, width);
    if (map_.sh7305_reset && covers(0xfd800000, rs_ram_.size(), address, width))
        return std::span<u8>(rs_ram_).subspan(address - 0xfd800000, width);
    return {};
}
std::span<const u8> Probe::mapped_ram(u32 address, unsigned width) const {
    const auto p = physical(address);
    if (covers(map_.ram_base, ram_.size(), p, width))
        return ram_at(address, width);
    if (map_.sh7305_reset && covers(0xfd800000, rs_ram_.size(), address, width))
        return std::span<const u8>(rs_ram_).subspan(address - 0xfd800000, width);
    return {};
}
u32 Probe::register_value(u32 address, unsigned width) const {
    const auto it = boot_registers_.find(address);
    if (it == boot_registers_.end())
        stop_access(Access::read, address, width, "unverified register reset value");
    return it->second;
}
u32 Probe::translate(u32 address, bool write) {
    if (!mmu_.translates(address))
        return address;
    return mmu_.translate(address, write, (cpu_.sr & MD) != 0, register_value(0xff000000),
                          register_value(0xff000010));
}
void Probe::gpio_inputs(char port, u8 mask, u8 levels) {
    const auto selected = gpio_ports(map_);
    if (selected.empty())
        throw Fault("GPIO is not enabled");
    for (unsigned i = 0; i < selected.size(); ++i) {
        if (selected[i].port != port)
            continue;
        if ((mask & ~selected[i].pins) || (levels & ~mask))
            throw Fault("invalid GPIO input mask or value");
        gpio_masks_[i] = mask;
        gpio_levels_[i] = levels;
        return;
    }
    throw Fault("unknown GPIO port");
}
void Probe::connect_pen_detect(char port, unsigned pin, bool active_low) {
    const auto selected = gpio_ports(map_);
    if (selected.empty() || pin >= 8)
        throw Fault("invalid pen-detect wiring");
    for (unsigned i = 0; i < selected.size(); ++i) {
        if (selected[i].port == port && (selected[i].pins & (1u << pin))) {
            pen_wire_ = PenWire{i, pin, active_low};
            return;
        }
    }
    throw Fault("pen-detect pin is unavailable");
}
std::optional<u32> Probe::gpio_read(u32 address, unsigned width) {
    const auto selected = gpio_ports(map_);
    for (unsigned i = 0; i < selected.size(); ++i) {
        const auto& p = selected[i];
        if (address == p.control && width == 2)
            return boot_registers_.at(p.control);
        if (address != p.data || width != 1)
            continue;
        const u32 modes = boot_registers_.at(p.control);
        u8 result = 0;
        for (unsigned pin = 0; pin < 8; ++pin) {
            const u8 bit = u8(1u << pin);
            if (!(p.pins & bit))
                continue;
            const unsigned mode = (modes >> (2 * pin)) & 3;
            // The reference GPIO read handler selects the output latch for
            // mode 0/1, and pin level for input modes 2/3. Alternate function
            // side effects remain unmodeled.
            if (mode < 2) {
                // PLDR is input-only and does not expose an output latch.
                if (!map_.sh7291_init || p.port != 'L')
                    result |= gpio_latches_[i] & bit;
            } else if (pen_wire_ && pen_wire_->port == i && pen_wire_->pin == pin) {
                if (pen_.state().down != pen_wire_->active_low)
                    result |= bit;
            } else if (gpio_masks_[i] & bit) {
                result |= gpio_levels_[i] & bit;
            } else if (mode == 2) {
                // SH7724 mode 2 uses pull-down on E0..5, N5 and Q.
                const bool down = map_.sh7724_pfc && ((p.port == 'E' && pin <= 5) ||
                                                      (p.port == 'N' && pin == 5) || p.port == 'Q');
                if (!down)
                    result |= bit;
            } else {
                stop_access(Access::read, address, width, "floating GPIO input has no board level");
            }
        }
        return result;
    }
    return {};
}
bool Probe::gpio_write(u32 address, unsigned width, u32 value) {
    const auto selected = gpio_ports(map_);
    for (unsigned i = 0; i < selected.size(); ++i) {
        const auto& p = selected[i];
        if (address == p.control && width == 2) {
            boot_registers_[address] = value & p.control_mask;
            return true;
        }
        if (address == p.data && width == 1) {
            // The original PLDR handler masks all write bits to zero.
            gpio_latches_[i] = map_.sh7291_init && p.port == 'L' ? 0 : u8(value) & p.pins;
            return true;
        }
    }
    return false;
}
void Probe::advance_wdt() {
    if (!map_.sh7291_init || !(sh7291_wdt_control_ & 0x80))
        return;
    // CPU7291.dll divisor table at 0x3d71c. Until the peripheral/CPU clock
    // relationship is qualified, one model cycle is one peripheral tick.
    constexpr std::array<u32, 8> div{1, 4, 16, 32, 64, 256, 1024, 4096};
    const auto divisor = div[sh7291_wdt_control_ & 7u];
    const auto ticks = (cpu_.cycles - wdt_tick_) / divisor;
    if (!ticks)
        return;
    wdt_tick_ += ticks * divisor;
    const auto total = u64(sh7291_wdt_counter_) + ticks;
    sh7291_wdt_counter_ = u8(total);
    if (total >= 256) {
        if (sh7291_wdt_control_ & 0x40) {
            sh7291_wdt_control_ |= 0x10;
            throw Fault("SH7291 watchdog reset requested (reset dispatch not qualified)");
        }
        sh7291_wdt_control_ |= 8;
    }
    // IPRA/B state is modeled, but never drop an enabled interval IRQ.
    const u32 priority = (register_value(0xfffffee4, 2) >> 12) & 15u;
    if ((sh7291_wdt_control_ & 8) && !(cpu_.sr & BL) && priority > ((cpu_.sr & IMASK) >> 4))
        throw Fault("SH7291 watchdog interval interrupt pending (IRQ dispatch not qualified)");
}
void Probe::adc_input(unsigned channel, u16 sample) {
    if (!map_.sh7291_init || channel >= 4 || sample > 1023)
        throw Fault("invalid SH7291 analog input");
    adc_inputs_[channel] = sample;
    adc_wires_[channel].reset();
}
void Probe::connect_pen_axis(unsigned channel, bool y_axis, bool reverse, u16 released) {
    if (!map_.sh7291_init || channel >= 4 || released > 1023)
        throw Fault("invalid SH7291 analog pen wiring");
    adc_wires_[channel] = AnalogWire{y_axis, reverse, released};
}
void Probe::start_adc() {
    // CPU7291 reference: ADST bit13, ADF bit15, SCAN bit4,
    // channel bits1:0, clock select bits7:6. Custom mode requires
    // separate trigger routing; reject it rather than faking results.
    if (adc_mode_ & 0x8000)
        throw Fault("SH7291 custom ADC mode not implemented");
    adc_last_ = adc_control_ & 3;
    adc_channel_ = adc_control_ & 0x10 ? 0 : adc_last_;
    constexpr std::array<u32, 4> div{4, 8, 16, 16};
    // Reference conversion is 32 selected peripheral clocks. Same
    // provisional model-cycle/peripheral-tick relationship as WDT.
    adc_deadline_ = cpu_.cycles + 32u * div[(adc_control_ >> 6) & 3];
}
void Probe::advance_adc() {
    if (!adc_deadline_ || cpu_.cycles < *adc_deadline_)
        return;
    const auto ch = adc_channel_;
    auto sample = adc_inputs_[ch];
    if (const auto& wire = adc_wires_[ch])
        sample = pen_.sample(wire->y_axis, 10, wire->reverse).value_or(wire->released);
    if (!sample)
        throw Fault("SH7291 ADC conversion requires a connected analog input");
    adc_results_[ch] = u16(*sample << 6);
    constexpr std::array<u32, 4> div{4, 8, 16, 16};
    if (ch < adc_last_) {
        ++adc_channel_;
        *adc_deadline_ += 32u * div[(adc_control_ >> 6) & 3];
        return;
    }
    adc_control_ |= 0x8000;
    if ((adc_control_ & 0x30) == 0x30) {
        adc_channel_ = 0;
        *adc_deadline_ += 32u * div[(adc_control_ >> 6) & 3];
    } else {
        adc_control_ &= ~0x2000u;
        adc_deadline_.reset();
    }
    if (adc_control_ & 0x4000)
        throw Fault("SH7291 ADC interrupt requested (IRQ dispatch not qualified)");
}
std::optional<u32> Probe::adc_read(u32 address, unsigned width) {
    if (!map_.sh7291_init || width != 2)
        return {};
    if (address >= 0xa4000080 && address <= 0xa4000086)
        return adc_results_[(address - 0xa4000080) / 2];
    switch (address) {
    case 0xa4000088:
        return adc_control_;
    case 0xa400008a:
        return adc_custom_;
    case 0xa400008c:
        return adc_mode_;
    case 0xa400008e:
        return adc_ports_;
    default:
        return {};
    }
}
bool Probe::adc_write(u32 address, unsigned width, u32 value) {
    if (!map_.sh7291_init || width != 2)
        return false;
    if (address >= 0xa4000080 && address <= 0xa4000086)
        return true; // read-only result latches
    switch (address) {
    case 0xa4000088: {
        const auto old = adc_control_;
        const auto next = u16((value & 0x70f3u) | (old & value & 0x8000u));
        if (next & 0x1000)
            stop_access(Access::write, address, width, "external ADC trigger not modeled", value);
        if ((old & 0x2000) && (next & 0x2000) && ((old ^ next) & 0x00f3))
            stop_access(Access::write, address, width, "ADC configuration changed while active",
                        value);
        adc_control_ = next;
        if (!(next & 0x2000))
            adc_deadline_.reset();
        else if (!(old & 0x2000))
            start_adc();
        return true;
    }
    case 0xa400008a:
        if (adc_mode_ || (value & 0x4000))
            stop_access(Access::write, address, width, "custom ADC mode not modeled", value);
        adc_custom_ = u16((value & 0x63ffu) | (adc_custom_ & value & 0x8000u));
        return true;
    case 0xa400008c:
        if (value & 0x8000)
            stop_access(Access::write, address, width, "custom ADC mode not modeled", value);
        adc_mode_ = 0;
        return true;
    case 0xa400008e:
        adc_ports_ = u16(value & 0x1ffu);
        return true;
    default:
        return false;
    }
}
u32 Probe::access_read(Access access, u32 address, unsigned width) {
    check_access(access, address, width);
    address = translate(address, false);
    const auto p = physical(address);
    std::span<const u8> bytes;
    if (covers(map_.rom_base, rom_.size(), p, width))
        bytes = std::span<const u8>(rom_).subspan(p - map_.rom_base, width);
    else if (const auto ram = mapped_ram(address, width); !ram.empty())
        bytes = ram;
    else if (access == Access::read && map_.sh7305_reset && width == 1 && address == 0xa4520000)
        return rwdt_counter_;
    else if (access == Access::read && map_.sh7305_reset && width == 1 && address == 0xa4520004)
        return rwdt_control_;
    else if (access == Access::read) {
        if (const auto value = gpio_read(address, width))
            return *value;
        if (map_.sh7291_init && (width == 1 || width == 2) && address == 0xffffff84)
            return sh7291_wdt_counter_;
        if (map_.sh7291_init && (width == 1 || width == 2) && address == 0xffffff86)
            return sh7291_wdt_control_;
        if (const auto value = adc_read(address, width))
            return *value;
        if (map_.rtc_hz && width == 1 && address == 0xa413fec0)
            return detail::rtc_divider(cpu_.cycles, *map_.rtc_hz);
        if (map_.pll_seed && width == 4 && address == 0xa4150060)
            return cpu_.cycles < clock_busy_until_ ? 1u : 0u;
        if (boot_register(address, width))
            return register_value(address, width);
        stop_access(access, address, width, "unmapped address");
    } else
        stop_access(access, address, width, "unmapped address");
    u32 value = 0;
    for (const auto byte : bytes)
        value = (value << 8) | byte;
    return value;
}
u16 Probe::fetch(u32 address) {
    return u16(access_read(Access::fetch, address, 2));
}
u32 Probe::read(u32 address, unsigned width) {
    return access_read(Access::read, address, width);
}
std::optional<u16> Probe::sdram_mode_address_bits(unsigned area) const {
    if (area != 2 && area != 3)
        throw Fault("invalid SDRAM chip-select area");
    return sdram_mode_bits_[area - 2];
}
void Probe::write(u32 address, unsigned width, u32 value) {
    check_access(Access::write, address, width);
    address = translate(address, true);
    const auto p = physical(address);
    auto bytes = mapped_ram(address, width);
    if (bytes.empty()) {
        if (map_.sh7305_reset && address >= 0xfec14000 && address < 0xfec16000) {
            // BSC SDMR2/3 address-encoded mode command. The write data is
            // ignored; these windows are not RAM or ordinary readback regs.
            const auto offset = address & 0xfffu;
            if (width != 2 ||
                (offset != 0x40 && offset != 0x60 && offset != 0x80 && offset != 0xc0 &&
                 offset != 0x440 && offset != 0x460 && offset != 0x880 && offset != 0x8c0))
                stop_access(Access::write, address, width, "unsupported SDRAM mode command", value);
            sdram_mode_bits_[(address - 0xfec14000) >> 12] = u16(offset);
            return;
        }
        if (map_.sh7305_reset && width == 4 &&
            (address == 0xfec10048 || address == 0xfec1004c || address == 0xfec10050)) {
            // Protected refresh-register writes. The key is not stored.
            // Refresh scheduling and retention effects are not qualified.
            if ((value >> 16) == 0xa55a)
                boot_registers_[address] = value & 0xffu;
            return;
        }
        if (map_.rtc_hz && width == 1 && address == 0xa413fec0)
            return; // R64CNT read-only
        if (gpio_write(address, width, value) || adc_write(address, width, value))
            return;
        if (map_.sh7291_init && width == 2 && address == 0xffffff84) {
            if ((value & 0xff00u) == 0x5a00) {
                sh7291_wdt_counter_ = u8(value);
                wdt_tick_ = cpu_.cycles;
            }
            return;
        }
        if (map_.sh7291_init && width == 2 && address == 0xffffff86) {
            if ((value & 0xff00u) != 0xa500)
                return;
            // Overflow flags are W0C; writes cannot set them.
            const u8 old = sh7291_wdt_control_;
            const u8 next = u8((value & 0xe7u) | (value & old & 0x18u));
            if ((old & next & 0x80u) && ((old ^ next) & 7u))
                stop_access(Access::write, address, width, "WDT divisor changed while active",
                            value);
            sh7291_wdt_control_ = next;
            if ((old ^ next) & 0x87u)
                wdt_tick_ = cpu_.cycles;
            return;
        }
        if (map_.sh7305_reset && width == 4 && (address == 0xa4150044 || address == 0xa4150028)) {
            // SSCGCR, spread spectrum clock control. Only the disabled
            // configuration is modeled; modulation is not a no-op.
            if (value)
                stop_access(Access::write, address, width,
                            "enabled secondary PLL or spread spectrum not modeled", value);
            boot_registers_[address] = 0;
            return;
        }
        if (map_.pll_seed && width == 4 &&
            (address == 0xa4150008 || address == 0xa4150010 || address == 0xa4150014 ||
             address == 0xa415003c)) {
            // Diagnostic module clock configuration. The corresponding
            // devices are still strict, and their timing is not inferred.
            boot_registers_[address] = value;
            return;
        }
        if (map_.pll_seed && width == 4 &&
            (address == 0xa4150024 || address == 0xa4150050 || address == 0xa4150000)) {
            // Diagnostic transition model: status remains busy for a small
            // deterministic interval, never immediately returns ready after
            // a change. Exact oscillator/lock timing still needs hardware.
            boot_registers_[address] = address == 0xa4150000 ? value & 0x7fffffffu : value;
            clock_busy_until_ = cpu_.cycles + 32;
            return;
        }
        if (map_.sh7305_reset && width == 2 && address == 0xa4520000) {
            if ((value & 0xff00) == 0x5a00)
                rwdt_counter_ = u8(value);
            return;
        }
        if (map_.sh7305_reset && width == 2 && address == 0xa4520004) {
            if ((value & 0xff00) != 0xa500)
                return; // protected write with incorrect key
            if (value & 0xf8)
                stop_access(Access::write, address, width,
                            "active RWDT or status operation not modeled", value);
            rwdt_control_ = u8(value & 7u); // disabled clock selection only
            return;
        }
        if (boot_register(address, width)) {
            if (map_.sh7291_init && width == 1 &&
                (address == 0xa4000004 || address == 0xa4000006 || address == 0xa4000008)) {
                // No IRQ sources are attached yet. W0C never sets a flag.
                boot_registers_[address] &= value;
                return;
            }
            // ICI/OCI are invalidate commands rather than persistent bits.
            if (address == 0xff00001c)
                value &= ~0x808u;
            if (address == 0xff000010)
                value = mmu_.write_control(value);
            if (address == 0xff000024 || address == 0xff000028)
                value &= 0x0fffu;
            if (address == 0xff000020)
                value &= 0x03fcu;
            if (map_.sh7291_init) {
                switch (address) {
                case 0xffffff80:
                    value &= 0x1333;
                    break;
                case 0xfffffee0:
                    value = (value & 0x0100) | (register_value(address, width) & 0x8000);
                    break;
                case 0xfffffee4:
                    value &= 0xff00;
                    break;
                case 0xa4000010:
                    value &= 0xefff;
                    break;
                case 0xa4080000:
                    value &= 0x00ff;
                    break;
                case 0xa4080002:
                    value &= 0xff00;
                    break;
                case 0xa4080004:
                    value &= 0xfff0;
                    break;
                case 0xa4000116:
                    value &= 0x0fff;
                    break;
                default:
                    break;
                }
            }
            if (width == 1)
                value &= 0xffu;
            else if (width == 2)
                value &= 0xffffu;
            boot_registers_[address] = value;
            return;
        }
        stop_access(Access::write, address, width,
                    covers(map_.rom_base, rom_.size(), p, width) ? "ROM is read-only"
                                                                 : "unmapped address",
                    value);
    }
    for (unsigned i = 0; i < width; ++i)
        bytes[i] = u8(value >> ((width - i - 1) * 8));
}
void Probe::load_tlb() {
    if (!map_.sh7305_reset)
        throw Fault("ClassPad MMU is not modeled in array-only mode");
    mmu_.load_entry(register_value(0xff000010), register_value(0xff000000),
                    register_value(0xff000004), register_value(0xff000034));
}
void Probe::record_mmu_fault(MmuFault fault) {
    // The probe is not an exception-capable board yet. Stop before dispatch.
    std::ostringstream message;
    message << "unhandled ClassPad MMU exception: VA=0x" << std::hex << fault.va << " code=0x"
            << fault.code << " vector=0x" << fault.vector;
    throw Fault(message.str());
}

RunResult Probe::run(u64 budget) {
    if (terminal_) {
        auto result = *terminal_;
        result.executed = 0;
        return result;
    }
    const auto start = cpu_.cycles;
    Sh4Executor<Probe> executor(cpu_, pipeline_, *this);
    u32 pc = cpu_.pc;
    try {
        while (cpu_.cycles - start < budget && !cpu_.sleeping) {
            pc = cpu_.pc;
            executor.execute_next();
            advance_wdt();
            advance_adc();
        }
    } catch (const StopAccess& failure) {
        terminal_ =
            RunResult{Stop::bus, cpu_.cycles - start, pc, failure.stop, failure.stop.reason};
        return *terminal_;
    } catch (const Fault& failure) {
        terminal_ =
            RunResult{Stop::cpu_fault, cpu_.cycles - start, pc, std::nullopt, failure.what()};
        return *terminal_;
    }
    return {cpu_.sleeping ? Stop::sleep : Stop::budget,
            cpu_.cycles - start,
            cpu_.sleeping ? pc : cpu_.pc,
            std::nullopt,
            {}};
}
} // namespace emu98::classpad_bw
