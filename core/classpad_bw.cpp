#include "emu98/detail/sh3_mmu.hpp"
#include "emu98/classpad_bw.hpp"
#include "emu98/detail/rtc_divider.hpp"
#include "emu98/detail/rtc_calendar.hpp"
#include "emu98/detail/sh4_irq.hpp"
#include "emu98/detail/sh_bcd.hpp"

#include <algorithm>
#include <numeric>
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
    ModelInfo{Model::cp400, "fx-cp400", "ClassPad II fx-CP400", CpuFamily::sh4a_candidate,
              "SH7305"},
    ModelInfo{Model::cg500, "fx-cg500", "fx-CG500", CpuFamily::sh4a_candidate, "SH7305"},
    ModelInfo{Model::cp400e, "fx-cp400+e", "ClassPad II fx-CP400+E", CpuFamily::sh4a_candidate,
              "SH7305"},
};
// The six regions cleared by the 330 Plus boot code are disjoint.
// Keep the holes unmapped and pack only the observed ranges in host memory.
constexpr unsigned dsp_bytes = 0x28000 + 0x2a000 + 0xc000;
std::optional<unsigned> dsp_offset(u32 address) {
    for (auto [base, offset, size] : {std::array<u32, 3>{0xe5007000, 0, 0x2000},
                                      {0xe5017000, 0x2000, 0x2000},
                                      {0xe5200000, 0x4000, 0x1000}})
        if (address >= base && address < base + size)
            return 2 * dsp_bytes + offset + (address - base);
    if (address < 0xfe200000 || address >= 0xfe400000)
        return {};
    const unsigned bank = address >= 0xfe300000 ? dsp_bytes : 0;
    const auto offset = address & 0xfffff;
    if (offset < 0x28000)
        return bank + offset;
    if (offset >= 0x40000 && offset < 0x6a000)
        return bank + 0x28000 + offset - 0x40000;
    if (offset >= 0x80000 && offset < 0x8c000)
        return bank + 0x52000 + offset - 0x80000;
    return {};
}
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
    {'S', 0xa4000116, 0xa4000136, 0x0000, 0x0fff, 0x3f}, // SCPCR/SCPDR
    {'M', 0xa4000118, 0xa4000138, 0x20aa, 0x33ff, 0x5f},
    {'N', 0xa400011a, 0xa400013a, 0xaaaa, 0xffff, 0xff},
};
static_assert(std::size(ports) == 14);

// Secondary pin selection and external interrupt enable, separate from the
// two-bit GPIO direction fields. Pin alternate functions are not driven here.
constexpr std::array<std::pair<u32, u8>, 7> sh7291_pin_fields{{{0xa4050146, u8{0xc0}},
                                                               {0xa4050148, u8{0xf1}},
                                                               {0xa405014a, u8{0x0f}},
                                                               {0xa405014e, u8{0x40}},
                                                               {0xa405015a, u8{0x7f}},
                                                               {0xa405015c, u8{0x03}},
                                                               {0xa405015e, u8{0xff}}}};
// SH7291 configuration fields from the CPU7291 reference device. The wait
// register layout depends on the memory type selected in its paired BCR.
constexpr u32 sh7291_bsc = 0xa4fd0000;
constexpr std::array<std::array<u32, 8>, 8> wait_fields{{
    {0x1fc3, 0x307c0, 0, 0, 0, 0, 0, 0},
    {0x7c0, 0, 0, 0, 0x180, 0, 0, 0},
    {0x7c0, 0, 0, 0, 0x6d8b, 0, 0, 0},
    {0x71fc3, 0x31fc3, 0, 0x71fc3, 0, 0, 0, 0},
    {0x71fc3, 0, 0, 0, 0, 0, 0, 0},
    {0x71fc3, 0, 0x171fc3, 0x71fc3, 0, 0, 0, 0},
    {0x1fc3, 0, 0, 0, 0, 0, 0, 0},
    {0x1fc3, 0, 0, 0, 0, 0, 0, 0},
}};
constexpr bool sh7291_bus_register(u32 address, unsigned width) {
    return width == 4 && !(address & 3) && address >= sh7291_bsc && address <= sh7291_bsc + 0x44;
}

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
    const bool sh4 = model_info(model_).cpu == CpuFamily::sh4a_candidate;
    if (map_.sh7305_reset && !sh4)
        throw Fault("Expected SH7305 profile");
    if (map_.sh7291_init && sh4)
        throw Fault("Expected SH7291 profile");
    if (color_model(model_))
        color_.emplace();
    if (map_.sh7291_init) {
        for (u32 address : {0xffffff82u, 0xffffff88u, 0xa40a0000u, 0xa40a0004u})
            boot_registers_[address] = 0;
        for (const auto& pin : sh7291_pin_fields)
            boot_registers_[pin.first] = 0;
        boot_registers_[0xa40a0008] = 0xe0;
        boot_registers_[0xa40a000c] = 0x43;
        boot_registers_[sh7291_bsc] = 0x10;
        boot_registers_[sh7291_bsc + 0x44] = 0;
        for (unsigned i = 0; i < wait_fields.size(); ++i) {
            boot_registers_[sh7291_bsc + 4 + i * 4] = 0x36db0600;
            boot_registers_[sh7291_bsc + 0x24 + i * 4] = 0x500;
        }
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
    if (map_.rtc_hz && ((!map_.sh7305_reset && !map_.sh7291_init) || *map_.rtc_hz < 128 ||
                        *map_.rtc_hz > 1'000'000'000))
        throw Fault("invalid RTC clock hypothesis");
    if (map_.nor_x16 && (!map_.sh7305_reset || map_.ram_load || (map_.rom_base & 1)))
        throw Fault("x16 read-array mode requires an aligned SH7305 ROM");
    if ((map_.follow_sleep || map_.paired_pen) && !map_.pclk_hz)
        throw Fault("sleep scheduling and paired pen require SH7305 boot mode");
    if (map_.paired_pen)
        connect_pen_detect(color_ ? 'R' : 'L', color_ ? 5 : 0, true);
    if (map_.s29gl256p && map_.s29gl512p)
        throw Fault("Choose one NOR geometry");
    if (map_.gl_series() && (!map_.nor_buffer_start || map_.rom_base ||
                             rom.size() != (map_.s29gl512p ? 0x4000000u : 0x2000000u)))
        throw Fault("GL-P geometry requires the matching array at zero with a volatile tail");
    if (map_.nor_buffer_start &&
        (!map_.nor_x16 || !*map_.nor_buffer_start || (*map_.nor_buffer_start & 1) ||
         *map_.nor_buffer_start >= rom.size()))
        throw Fault("invalid volatile NOR tail");
    if (map_.pclk_hz) {
        if (!map_.sh7305_reset || !map_.rtc_hz || !*map_.pclk_hz || *map_.pclk_hz > 1'000'000'000)
            throw Fault("peripheral clock requires a running RTC and a valid P-clock");
        // Bound the rational timer arithmetic at the slowest TMU divisor.
        if (u64(*map_.rtc_hz) * 256 > (~u64{0} / *map_.pclk_hz))
            throw Fault("clock product exceeds timer range");
        for (auto& t : etmu_)
            t.counter = t.reload = 0xffffffff;
        for (auto& t : tmu_)
            t.counter = t.reload = 0xffffffff;
        usb_.emplace();
        scif_.emplace(*map_.rtc_hz);
        scif_->configure_clock(*map_.pclk_hz, true, 0);
        adc_custom_ = 0; // No SH7305 custom conversion is running at reset.
        dsp_ram_.resize(2 * dsp_bytes + 0x5000);
        for (u32 addr :
             {0xfe008060u, 0xfe008070u, 0xfe008074u, 0xfe008078u, 0xfe00807cu, 0xfe00808cu})
            boot_registers_[addr] = 0;
        for (u32 addr = 0xa44b000c; addr <= 0xa44b001c; addr += 2)
            boot_registers_[addr] = 0;
        boot_registers_[0xa44b001a] = 0xfff;
        boot_registers_[0xa44b001c] = 0xff;
        // Diagnostic initial states, not measured reset values.
        for (u32 addr = 0xa413fed0; addr <= 0xa413feda; addr += 2)
            boot_registers_[addr] = 0;
        boot_registers_[0xa413fee0] = 0;
        boot_registers_[0xa413fee4] = 0;
        for (u32 addr :
             {0xa4050154u, 0xa44c0004u, 0xa4050150u, 0xa40501d6u, 0xa4150014u, 0xa405014eu,
              0xa4050158u, 0xa4050180u, 0xfe2ffd1cu, 0xfe3ffd1cu, 0xfe2ffc24u})
            boot_registers_[addr] = 0;
        for (unsigned i = 0; i < 12; ++i)
            boot_registers_[0xa4080000 + 4 * i] = 0;
        for (unsigned i = 0; i < 13; ++i)
            boot_registers_[0xa4080080 + 4 * i] = 0xff;
        boot_registers_[0xa4cb0000] = 0; // BCD carry
        boot_registers_[0xa4140010] = 0;
        boot_registers_[0xa414001c] = 0;
        boot_registers_[0xa4140044] = 0xff;
        boot_registers_[0xa4140024] = 0;
        // CS4, CS5A/B and CS6A/B have no memory mapped in this model.
        // Give their bus/wait latches a deterministic initial value so the
        // guest can save and restore them along with the active chip selects.
        for (u32 offset = 0x10; offset <= 0x20; offset += 4) {
            boot_registers_[0xfec10000 + offset] = 0;
            boot_registers_[0xfec10020 + offset] = 0;
        }
        // SH-4A section 7.2. The OS saves these registers before standby.
        // Choose zero for undefined power-on fields on this virtual board.
        for (u32 offset : {0u, 4u, 8u, 12u, 16u, 0x34u, 0x70u, 0x78u})
            boot_registers_[0xff000000 + offset] = 0;
    }
    if (map_.pll_seed) {
        if (!map_.sh7305_reset)
            throw Fault("PLL seed requires SH7305 reset mode");
        boot_registers_[0xa4150024] = *map_.pll_seed;
        boot_registers_[0xa4150060] = 0; // stable before the first transition
    }
    if (map_.sh7305_reset) {
        boot_registers_[0xff2f0004] = 0x1f; // EXPMASK, SH7724 reference section 5
        boot_registers_[0xff000024] = 0;    // SH4A architectural power-on EXPEVT
    }
    if (map_.frq_seed) {
        if (!map_.pll_seed)
            throw Fault("FRQCR seed requires explicit PLL seed");
        boot_registers_[0xa4150000] = *map_.frq_seed & 0x7fffffffu;
    }
    if (map_.sh7291_init) {
        if (map_.rtc_hz) {
            boot_registers_[0xa4000000] = 0; // INTEVT2
            boot_registers_[0xffffffd8] = 0; // INTEVT
            scif_.emplace(*map_.rtc_hz, true);
            scif_->configure_clock(*map_.rtc_hz, true, 0);
            for (auto& timer : tmu_)
                timer.counter = timer.reload = 0xffffffff;
            etmu_[0].counter = etmu_[0].reload = 0xffffffff;
        }
        boot_registers_[0xffffff80] = 0x1003; // CPU7291 FRQCR reset
        for (u32 address : {0xfffffee0u, 0xa4000010u, 0xa4000012u, 0xa4000014u})
            boot_registers_[address] = 0;
    }
    validate_map(rom.size(), map_);
    ram_.resize(map_.ram_size);
    if (map_.ram_load)
        initialize_ram(*map_.ram_load, rom);
    else
        rom_.assign(rom.begin(), rom.end());
    if (map_.entry_sr) {
        if (!map_.ram_load || !map_.sh7291_init)
            throw Fault("Entry SR requires an SH7291 RAM entry");
        sh4_set_sr(cpu_, *map_.entry_sr);
    }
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
std::span<const u8> Probe::inspect(u32 address, std::size_t size) const {
    const auto p = physical(address);
    if (covers(map_.rom_base, rom_.size(), p, size))
        return std::span<const u8>(rom_).subspan(p - map_.rom_base, size);
    return ram_at(address, size);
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
// CP330+ 03.10.7000 uses PR4 to select two little-endian address
// bytes or sequential display data. Its pixel routine issues a dummy read
// after setting the address. Do not infer the panel layout from fx-series.
bool Probe::panel_data() const {
    for (unsigned i = 0; i < std::size(sh7305_ports); ++i)
        if (sh7305_ports[i].port == 'R') {
            if (((boot_registers_.at(sh7305_ports[i].control) >> 8) & 3) != 1)
                throw Fault("LCD select is not configured as an output");
            return gpio_latches_[i] & 0x10;
        }
    throw Fault("LCD select port unavailable");
}
void Probe::panel_write(u8 value) {
    if (!panel_data()) {
        if (!panel_low_) {
            panel_low_ = value;
            panel_addressed_ = false;
        } else {
            panel_cursor_ = *panel_low_ | (unsigned(value) << 8);
            panel_low_.reset();
            panel_addressed_ = panel_dummy_ = true;
        }
        return;
    }
    if (!panel_addressed_ || panel_cursor_ >= display_ram_.size())
        stop_access(Access::write, 0xb4008000, 1, "invalid LCD data cursor", value);
    display_ram_[panel_cursor_++] = value;
    panel_dummy_ = false;
    ++panel_writes_;
}
u8 Probe::panel_read() {
    if (!panel_data() || !panel_addressed_ || panel_cursor_ >= display_ram_.size())
        stop_access(Access::read, 0xb4008000, 1, "invalid LCD read");
    if (panel_dummy_) {
        panel_dummy_ = false;
        return 0;
    }
    return display_ram_[panel_cursor_++];
}
Frame Probe::panel_frame() const {
    if (color_)
        throw Fault("Use RGB output for ClassPad II");
    if (map_.sh7291_init)
        return Frame::from_rows(display_ram_, lcd_stride);
    if (!map_.pclk_hz || !map_.sh7724_pfc)
        throw Fault("panel capture requires SH7305 boot and PFC reference");
    return Frame::from_rows(std::span<const u8>(display_ram_).subspan(10), 30);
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
    if (map_.sh7291_init && sh7291_bus_register(address, width))
        return true;
    if (map_.sh7291_init && width == 1)
        for (const auto& pin : sh7291_pin_fields)
            if (address == pin.first)
                return true;
    if (map_.sh7291_init && width == 1 &&
        (address == 0xffffff82 || address == 0xffffff88 || address == 0xa40a0000 ||
         address == 0xa40a0004 || address == 0xa40a0008 || address == 0xa40a000c))
        return true;
    if (map_.sh7291_init && width == 2) {
        switch (address) {
        case 0xffffff80: // FRQCR
        case 0xfffffee0:
        case 0xa4000010:
        case 0xa4000012:
        case 0xa4000014: // INTC config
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
    if (map_.pclk_hz) {
        if ((width == 1 && ((address >= 0xa413fed0 && address <= 0xa413feda && !(address & 1)) ||
                            address == 0xa413fee4)) ||
            (width == 2 && address == 0xa413fee0))
            return true;
        if (width == 2 &&
            (address == 0xa40501d4 || address == 0xa44c0004 || address == 0xfe008060 ||
             (address >= 0xa44b000c && address <= 0xa44b001c && address != 0xa44b0012)))
            return true;
        if (width == 1 && ((address >= 0xa4080080 && address <= 0xa40800b0 && !(address & 3)) ||
                           address == 0xa4140044 || address == 0xa4140024 ||
                           address == 0xa44c0020 || address == 0xa44c0006))
            return true;
        if (width == 2 && ((address >= 0xa4080000 && address <= 0xa408002c && !(address & 3)) ||
                           address == 0xa414001c))
            return true;
        if (width == 4) {
            switch (address) {
            case 0xfe008070:
            case 0xfe008074:
            case 0xfe008078:
            case 0xfe00808c: // CHCR5, sampled and disabled during USB setup
            case 0xfe00807c:
            case 0xa4150040: // BAR
            case 0xa4140010: // external IRQ priorities
            case 0xfe2ffc00:
            case 0xfe2ffc04: // SPU P bank control
            case 0xfe2ffc10:
            case 0xfe2ffc14: // SPU X bank control
            case 0xfe2ffc24: // SPUSRST
            case 0xfe2ffd00:
            case 0xfe3ffd00: // DSPRST
            case 0xfe2ffd04:
            case 0xfe3ffd04: // DSPCORERST
            case 0xfe2ffd1c:
            case 0xfe3ffd1c: // IMASKC
            case 0xfe3c0210:
            case 0xfe3c0214: // FSI clock/software reset
            case 0xfe3c0000:
            case 0xfe3c000c:
            case 0xfe3c0018: // FSI A format and clock
                return true;
            }
        }
    }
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
    case 0xff2f0004: // EXPMASK
    case 0xff000000: // PTEH
    case 0xff000004: // PTEL
    case 0xff000008: // TTB
    case 0xff000070: // PASCR
    case 0xff000078: // IRMCR
    case 0xff00000c: // TEA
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
    if (map_.pclk_hz)
        if (auto offset = dsp_offset(address))
            return std::span<u8>(dsp_ram_).subspan(*offset, width);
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
    if (map_.sh7291_init)
        return detail::sh3::translate(boot_registers_, address, write, (cpu_.sr & MD) != 0);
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
                    result |= u8(gpio_latches_[i] & bit);
            } else if (pen_wire_ && pen_wire_->port == i && pen_wire_->pin == pin) {
                if (pen_.state().down != pen_wire_->active_low)
                    result |= bit;
            } else if (gpio_masks_[i] & bit) {
                result |= u8(gpio_levels_[i] & bit);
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
    if ((!map_.sh7291_init && !map_.pclk_hz) || channel >= 4 || sample > 1023)
        throw Fault("invalid analog input");
    adc_inputs_[channel] = sample;
    adc_wires_[channel].reset();
}
void Probe::connect_pen_axis(unsigned channel, bool y_axis, bool reverse, u16 released) {
    if ((!map_.sh7291_init && !map_.pclk_hz) || channel >= 4 || released > 1023)
        throw Fault("invalid analog pen wiring");
    adc_wires_[channel] = AnalogWire{y_axis, reverse, released};
}
void Probe::start_adc() {
    // CPU7291 reference: ADST bit13, ADF bit15, SCAN bit4,
    // channel bits1:0, clock select bits7:6. ADCUST scans use ADCCSR instead.
    if (adc_mode_ & 0x8000)
        throw Fault("Normal ADC start with ADCUST enabled");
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
    // Firmware reads 2/3 as Y, 0/1 as X. Each pair should sum to
    // 1023. Normal channel 2 conversions sense supply, even during a tap.
    if (map_.paired_pen && adc_custom_active_)
        sample = pen_.sample(ch >= 2, 10, (ch & 1) == 0).value_or(0);
    if (!sample)
        throw Fault("ADC conversion requires a connected analog input on channel " +
                    std::to_string(ch));
    adc_results_[ch] = u16(*sample << 6);
    constexpr std::array<u32, 4> div{4, 8, 16, 16};
    if (ch < adc_last_) {
        ++adc_channel_;
        *adc_deadline_ += 32u * div[(adc_control_ >> 6) & 3];
        return;
    }
    if (adc_custom_active_) {
        adc_custom_active_ = false;
        adc_custom_ = u16((adc_custom_ & 0xdfff) | 0x8000);
        adc_irq_ = (adc_custom_ & 0x4000) != 0;
        adc_deadline_.reset();
        return;
    }
    adc_control_ |= 0x8000;
    if ((adc_control_ & 0x30) == 0x30) {
        adc_channel_ = 0;
        *adc_deadline_ += 32u * div[(adc_control_ >> 6) & 3];
    } else {
        adc_control_ &= 0xdfff;
        adc_deadline_.reset();
    }
    if (map_.pclk_hz)
        adc_irq_ = adc_control_ & 0x4000;
    else if (adc_control_ & 0x4000)
        throw Fault("SH7291 ADC interrupt requested (IRQ dispatch not qualified)");
}
std::optional<u32> Probe::adc_read(u32 address, unsigned width) {
    if (width != 2)
        return {};
    if (map_.pclk_hz && address >= 0xa4610080 && address <= 0xa461008e)
        address -= 0x610000;
    else if (!map_.sh7291_init)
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
    const u32 bus_address = address;
    if (width != 2)
        return false;
    if (map_.pclk_hz && address >= 0xa4610080 && address <= 0xa461008e)
        address -= 0x610000;
    else if (!map_.sh7291_init || address < 0xa4000080 || address > 0xa400008e)
        return false;
    if (address == 0xa400008a || address == 0xa400008c) {
        // Both PVOS and CP330+ start normal conversions through ADCSR and scan all
        // four result words via ADCCSR with ADCUST bit 15 set.
        if (address == 0xa400008c) {
            if ((value & 0x7fff) || adc_deadline_)
                stop_access(Access::write, bus_address, width, "unsupported ADC mode change",
                            value);
            adc_mode_ = u16(value);
            return true;
        }
        if (address == 0xa400008a) {
            const auto next = u16((value & 0x63ff) | (value & adc_custom_ & 0x8000));
            if ((next & 0x2000) && !(adc_custom_ & 0x2000)) {
                if (!adc_mode_ || adc_deadline_ || (next & 0x3ff) != 0x1cf)
                    stop_access(Access::write, bus_address, width, "unsupported ClassPad ADC scan",
                                value);
                adc_custom_active_ = true;
                adc_channel_ = 0;
                adc_last_ = 3;
                adc_deadline_ = cpu_.cycles + 256;
            } else if (!(next & 0x2000) && adc_custom_active_) {
                adc_custom_active_ = false;
                adc_deadline_.reset();
            }
            adc_custom_ = next;
            adc_irq_ = (adc_custom_ & 0xc000) == 0xc000 || (adc_control_ & 0xc000) == 0xc000;
            return true;
        }
    }
    if (address == 0xa4000088 && adc_custom_active_)
        stop_access(Access::write, bus_address, width, "ADC scan in progress", value);
    if (address >= 0xa4000080 && address <= 0xa4000086)
        return true; // read-only result latches
    switch (address) {
    case 0xa4000088: {
        const auto old = adc_control_;
        const auto next = u16((value & 0x70f3u) | (old & value & 0x8000u));
        if (next & 0x1000)
            stop_access(Access::write, bus_address, width, "external ADC trigger not modeled",
                        value);
        if ((old & 0x2000) && (next & 0x2000) && ((old ^ next) & 0x00f3))
            stop_access(Access::write, bus_address, width, "ADC configuration changed while active",
                        value);
        adc_control_ = next;
        if (map_.pclk_hz)
            adc_irq_ = (adc_custom_ & 0xc000) == 0xc000 || (adc_control_ & 0xc000) == 0xc000;
        if (!(next & 0x2000))
            adc_deadline_.reset();
        else if (!(old & 0x2000))
            start_adc();
        return true;
    }
    case 0xa400008e:
        adc_ports_ = u16(value & (map_.pclk_hz ? 0xffffu : 0x1ffu));
        return true;
    default:
        return false;
    }
}
namespace {
struct TimerField {
    bool ext;
    unsigned index, field;
};
std::optional<TimerField> timer_field(u32 address, unsigned width, bool sh7291) {
    if (sh7291) {
        if (address >= 0xfffffe94 && address < 0xfffffeb8) {
            const auto offset = address - 0xfffffe94, field = offset % 12 + 4;
            if ((width == 2 && field == 12) || (width == 4 && (field == 4 || field == 8)))
                return TimerField{false, offset / 12, field};
        }
        const auto field = address - 0xa44c0030;
        if ((width == 1 && (field == 0 || field == 12)) ||
            (width == 4 && (field == 4 || field == 8)))
            return TimerField{true, 0, field};
        return {};
    }
    if (address >= 0xa44d0030 && address < 0xa44d00f0) {
        const auto offset = address - 0xa44d0030, field = offset % 32;
        if ((width == 1 && (field == 0 || field == 12)) ||
            (width == 4 && (field == 4 || field == 8)))
            return TimerField{true, offset / 32, field};
    }
    if (address >= 0xa4490008 && address < 0xa449002c) {
        const auto offset = address - 0xa4490008, field = offset % 12 + 4;
        if ((width == 2 && field == 12) || (width == 4 && (field == 4 || field == 8)))
            return TimerField{false, offset / 12, field};
    }
    return {};
}
bool delay_register(u32 address, unsigned width) {
    return (width == 2 && (address == 0xa44a0000 || address == 0xa44a0060)) ||
           (width == 4 && (address == 0xa44a0064 || address == 0xa44a0068));
}
} // namespace
detail::TimerClock Probe::timer_clock(const detail::Timer& t, bool extended) const {
    if (extended)
        return {*map_.rtc_hz, 32768};
    if (map_.sh7291_init)
        return {4ull << (2 * (t.control & 3)), 1};
    const auto cycles = u64(*map_.rtc_hz) << (2 + 2 * (t.control & 3));
    const auto common = std::gcd(cycles, *map_.pclk_hz);
    return {cycles / common, *map_.pclk_hz / common};
}
void Probe::sync_timers() {
    timer_irq_ = false;
    timer_due_ = ~u64{0};
    auto sync = [&](detail::Timer& t, bool ext) {
        const auto flag = ext ? 2u : 0x100u;
        if (t.active) {
            t.advance(cpu_.cycles, timer_clock(t, ext), flag);
            timer_due_ = std::min(timer_due_, t.deadline);
        }
        const auto mask = flag | (ext ? 1u : 0x20u);
        timer_irq_ |= (t.control & mask) == mask;
    };
    for (auto& t : etmu_)
        sync(t, true);
    for (auto& t : tmu_)
        sync(t, false);
}
void Probe::advance_timers() {
    const u64 hz = *map_.rtc_hz;
    if (delay_.enabled && !delay_.matched) {
        const auto now = detail::TimerClock{hz * 32, *map_.pclk_hz}.tick_at(cpu_.cycles);
        const auto delta = now - delay_.origin;
        const auto remaining = delay_.compare > delay_.count ? delay_.compare - delay_.count : 1u;
        if (delta >= remaining) {
            delay_.matched = true;
            delay_.count = delay_.compare;
        } else
            delay_.count += u32(delta);
        delay_.origin = now;
    }
}
std::optional<u32> Probe::timer_read(u32 address, unsigned width) {
    if (address == (map_.sh7291_init ? 0xfffffe92u : 0xa4490004u) && width == 1)
        return tstr_;
    if (auto reg = timer_field(address, width, map_.sh7291_init)) {
        auto [ext, index, field] = *reg;
        auto& t = ext ? etmu_[index] : tmu_[index];
        sync_timers();
        switch (field) {
        case 0:
            return t.active;
        case 4:
            return t.reload;
        case 8:
            return t.value(cpu_.cycles, timer_clock(t, ext));
        default:
            return t.control;
        }
    }
    if (!delay_register(address, width))
        return {};
    advance_timers();
    switch (address) {
    case 0xa44a0000:
        return delay_.enabled ? 0x20u : 0u;
    case 0xa44a0060:
        return (delay_.matched ? 0x8000u : 0u) |
               (delay_.enabled && !delay_.matched ? 0x2000u : 0u) | (delay_.configured ? 5u : 0u);
    case 0xa44a0064:
        return delay_.count;
    default:
        return delay_.compare;
    }
}
bool Probe::timer_write(u32 address, unsigned width, u32 value) {
    if (address == (map_.sh7291_init ? 0xfffffe92u : 0xa4490004u) && width == 1) {
        sync_timers();
        tstr_ = value & 7;
        for (unsigned i = 0; i < tmu_.size(); ++i)
            tmu_[i].start(tstr_ & (1u << i), cpu_.cycles, timer_clock(tmu_[i], false));
        sync_timers();
        return true;
    }
    if (auto reg = timer_field(address, width, map_.sh7291_init)) {
        auto [ext, index, field] = *reg;
        auto& t = ext ? etmu_[index] : tmu_[index];
        sync_timers();
        const auto clock = timer_clock(t, ext);
        const auto count = t.value(cpu_.cycles, clock);
        switch (field) {
        case 0:
            t.start(value & 1, cpu_.cycles, clock);
            break;
        case 4:
            t.reload = value;
            if (t.active)
                t.rebase(count, cpu_.cycles, clock);
            break;
        case 8:
            t.rebase(value, cpu_.cycles, clock);
            break;
        default: {
            const auto flag = ext ? 2u : 0x100u;
            if ((ext && (value & 0xfc)) || (!ext && (value & 7) > 3))
                stop_access(Access::write, address, width, "unmodeled timer control", value);
            t.control = ((value & ~flag) | (value & t.control & flag)) & (ext ? 255u : 65535u);
            const auto next = timer_clock(t, ext);
            if (t.active && clock != next)
                t.rebase(count, cpu_.cycles, next);
        }
        }
        sync_timers();
        return true;
    }
    if (!delay_register(address, width))
        return false;
    advance_timers();
    const auto origin =
        detail::TimerClock{u64(*map_.rtc_hz) * 32, *map_.pclk_hz}.tick_at(cpu_.cycles);
    switch (address) {
    case 0xa44a0000:
        if ((value & 0xffffu) != 0 &&
            ((value & 0xffffu) != 0x20 || !delay_.configured ||
             !boot_registers_.contains(0xa4150030) || (boot_registers_.at(0xa4150030) & 0x4000)))
            stop_access(Access::write, address, width, "unsupported timer start or gated clock",
                        value);
        delay_.enabled = value & 0x20;
        delay_.origin = origin;
        break;
    case 0xa44a0060:
        if ((value & 0x5fff) != 5 && (value & 0x5fff) != 0)
            stop_access(Access::write, address, width, "unsupported compare timer mode", value);
        if (delay_.enabled && !(value & 5))
            stop_access(Access::write, address, width, "cannot reconfigure active timer", value);
        delay_.configured = (value & 5) == 5;
        delay_.matched = delay_.matched && (value & 0x8000);
        delay_.origin = origin;
        break;
    case 0xa44a0064:
        delay_.count = value;
        delay_.origin = origin;
        break;
    case 0xa44a0068:
        delay_.compare = value;
        break;
    }
    return true;
}
void Probe::key_matrix(unsigned row, unsigned col, bool down) {
    if (!map_.pclk_hz || row >= 8 || col >= 12)
        throw Fault("invalid SH7305 key matrix input");
    advance_scanner();
    auto& word = keys_[col / 2];
    const u16 bit = u16(1u << (row + 8 * (col % 2)));
    word = down ? u16(word | bit) : u16(word & ~bit);
    if (!scan_due_ && (boot_registers_.at(0xa44b000c) & 0x8000) &&
        (boot_registers_.at(0xa44b0010) & 0x200))
        scan_due_ = cpu_.cycles + std::max(1u, *map_.rtc_hz / 1000u);
}
void Probe::advance_calendar() {
    const u64 seconds = (cpu_.cycles - rtc_origin_) / *map_.rtc_hz;
    if ((rtc_control_ & 1) && seconds != rtc_second_) {
        detail::rtc::add_seconds(calendar_, seconds - rtc_second_);
        rtc_status_ |= 0x80;
    }
    rtc_second_ = seconds;
}
void Probe::usb_connect(bool attached) {
    if (!usb_)
        throw Fault("ClassPad USB controller not enabled");
    if (attached == usb_->attached())
        return;
    usb_->connect(attached);
    usb_poll_ = true;
    const auto mode = (boot_registers_[0xa414001c] >> 12) & 3;
    if (mode == unsigned(attached))
        boot_registers_.at(0xa4140024) |= 0x40;
}
// The two parts have distinct vector IDs, interrupt masks and priority
// registers. Both save the interrupted context and switch banks on entry.
void Probe::update_interrupts() {
    if (periodic_due_ && cpu_.cycles >= *periodic_due_) {
        rtc_control_ |= 0x80;
        *periodic_due_ += periodic_period_;
    }
    if (map_.sh7291_init) {
        // The 3.06 interrupt table routes PRI to the periodic scheduler
        // and 0xf00 to the handler clearing RTCCR.UNF. Both use INTEVT2.
        if (cpu_.cycles >= timer_due_)
            sync_timers();
        if (cpu_.sr & BL)
            return;
        const auto pri =
            periodic_due_ && (rtc_control_ & 0x80) ? boot_registers_.at(0xfffffee2) & 15 : 0u;
        const auto ext = (etmu_[0].control & 3) == 3 ? boot_registers_.at(0xa4080000) & 15 : 0u;
        auto best = std::max(pri, ext);
        u32 vector = pri >= ext ? 0x4a0 : 0xf00;
        for (unsigned i = 0; i < 3; ++i) {
            u32 level = (boot_registers_.at(0xfffffee2) >> (12 - i * 4)) & 15;
            if ((tmu_[i].control & 0x120) == 0x120 && level > best) {
                best = level;
                vector = 0x400 + 32 * i;
            }
        }
        if (best > ((cpu_.sr & IMASK) >> 4))
            enter_interrupt(vector);
        return;
    }
    if (scan_due_ && cpu_.cycles >= *scan_due_)
        advance_scanner();
    if (cpu_.cycles >= timer_due_)
        sync_timers();
    if ((cpu_.sr & BL) && !cpu_.sleeping)
        return;
    u32 level = cpu_.sleeping ? 0 : (cpu_.sr & IMASK) >> 4;
    u32 event = 0;
    const auto consider = [&](u32 id) {
        for (const auto& irq : detail::irqmap) {
            if (irq.event != id)
                continue;
            const auto priority = (boot_registers_.at(0xa4080000 + irq.pri * 4) >> irq.shift) & 15;
            if ((priority > level || (event && priority == level && id > event)) &&
                !(boot_registers_.at(0xa4080080 + irq.maskidx * 4) & irq.bit)) {
                event = id;
                level = priority;
            }
            break;
        }
    };
    // IIC0: IPRH low nibble, IMR7 high nibble (SH7724 INTC).
    iic_.advance(cpu_.cycles);
    if (const auto pending = iic_.pending()) {
        const auto priority = boot_registers_.at(0xa408001c) & 15;
        const auto masked = boot_registers_.at(0xa408009c);
        // DTE, WAIT, TACK, AL in descending vector order.
        for (unsigned i = 0; i < 4; ++i) {
            if ((pending & (1u << i)) && !(masked & (0x80u >> i)) && priority > level) {
                event = 0xe60u - 32 * i;
                level = priority;
            }
        }
    }
    if (usb_poll_) {
        // IRQ1 cable detection is independent of the USB function IRQ.
        const auto mode = (boot_registers_.at(0xa414001c) >> 12) & 3;
        auto& flags = boot_registers_.at(0xa4140024);
        if (mode >= 2)
            flags = (flags & ~0x40u) | (usb_->attached() == (mode == 3) ? 0x40u : 0u);
        const auto priority = (boot_registers_.at(0xa4140010) >> 24) & 15;
        if ((flags & 0x40) && !(boot_registers_.at(0xa4140044) & 0x40) && priority > level) {
            level = priority;
            event = 0x620;
        }
        if (usb_->irq())
            consider(0xa20);
        else if (!usb_->attached() && !(flags & 0x40) && mode != 2)
            usb_poll_ = false;
    }
    if (color_ && pen_irq_ && !(boot_registers_.at(0xa408008c) & 0x10)) {
        const auto priority = (boot_registers_.at(0xa4080004) >> 4) & 15;
        if (priority > level) {
            level = priority;
            event = 0x700;
        }
    }
    if (!color_ && pen_irq_ && !(boot_registers_.at(0xa4140044) & 0x80)) {
        const auto priority = boot_registers_.at(0xa4140010) >> 28;
        if (priority > level) {
            level = priority;
            event = 0x600;
        }
    }
    if (scif_->deadline() <= cpu_.cycles)
        scif_->advance(cpu_.cycles);
    if (scif_->irq())
        consider(Scif::event);
    if (adc_irq_)
        consider(0x560);
    if (key_irq_)
        consider(0xbe0);
    if (periodic_due_ && (rtc_control_ & 128))
        consider(0xaa0);
    if (timer_irq_) {
        constexpr u32 events[] = {0x9e0, 0xc20, 0xc40, 0x900, 0xd00, 0xfa0};
        for (unsigned i = 0; i < etmu_.size(); ++i)
            if ((etmu_[i].control & 3) == 3)
                consider(events[i]);
        for (unsigned i = 0; i < tmu_.size(); ++i)
            if ((tmu_[i].control & 0x120) == 0x120)
                consider(0x400 + i * 32);
    }
    if (!event)
        return;
    // SLEEP resumes on an enabled request. With BL set the guest must
    // execute its own SR restore before we can enter the interrupt vector.
    if (cpu_.sleeping) {
        cpu_.sleeping = false;
        if ((cpu_.sr & BL) || level <= ((cpu_.sr & IMASK) >> 4))
            return;
    }
    enter_interrupt(event);
}
void Probe::enter_interrupt(u32 event) {
    cpu_.ssr = cpu_.sr;
    cpu_.spc = cpu_.pc;
    cpu_.sgr = cpu_.r[15];
    cpu_.reservation = false;
    if (map_.sh7291_init) {
        boot_registers_.at(0xa4000000) = event;
        if (event <= 0x4c0)
            boot_registers_.at(0xffffffd8) = event;
    } else
        boot_registers_[0xff000028] = event;
    sh4_set_sr(cpu_, cpu_.sr | MD | RB | BL);
    cpu_.pc = cpu_.vbr + 0x600;
    ++cpu_.interrupts;
}
void Probe::advance_scanner() {
    if (!scan_due_ || cpu_.cycles < *scan_due_)
        return;
    const bool held = std::ranges::any_of(scanned_keys_, [](u16 bits) { return bits != 0; });
    const auto cols = boot_registers_.at(0xa44b001a);
    const auto rows = boot_registers_.at(0xa44b001c) & 255;
    for (unsigned i = 0; i < 6; ++i) {
        const auto pair = cols >> (2 * i);
        const auto mask = ((pair & 1) ? rows : 0) | ((pair & 2) ? rows << 8 : 0);
        scanned_keys_[i] = u16(keys_[i] & mask);
    }
    auto& irq = boot_registers_.at(0xa44b0014);
    irq |= 2;
    if (!held && (boot_registers_.at(0xa44b0010) & 0x200) &&
        std::ranges::any_of(scanned_keys_, [](u16 bits) { return bits != 0; }))
        irq |= 8;
    key_irq_ = (irq & (irq >> 8) & 10) != 0;
    scan_due_.reset();
}
// SH4A channel 4, fixed source to incrementing RAM in 32-byte units.
// As in Machine, the copy is synchronous. Validate the entire transfer first.
void Probe::service_lcd_dma() {
    auto& [src, dst, count, ctrl] = lcd_dma_;
    auto& operation = boot_registers_.at(0xfe008060);
    if ((ctrl & 3) != 1 || (operation & 7) != 1)
        return;
    if ((ctrl != 0x100401 && ctrl != 0x101401) || dst != 0x14000000 || !count ||
        count > ram_.size() / 32 || !color_->memory_write())
        throw Fault("Unsupported ClassPad II display DMA");
    const bool advance = (ctrl & 0x1000) != 0;
    const unsigned length = advance ? count * 32 : 32;
    const auto bytes = mapped_ram(src, length);
    if ((src & 31) || bytes.size() != length) {
        operation |= 4;
        return;
    }
    for (unsigned i = 0; i < count * 32; i += 2) {
        const unsigned at = advance ? i : i % 32;
        color_->write(true, u16((bytes[at] << 8) | bytes[at + 1]));
    }
    if (advance)
        src += length;
    count = 0;
    ctrl |= 2;
}
void Probe::service_dma() {
    if (color_)
        service_lcd_dma();
    auto& control = boot_registers_.at(0xfe00807c);
    if ((boot_registers_.at(0xfe008060) & 7) != 1 || (control & 3) != 1)
        return;
    const auto source = boot_registers_.at(0xfe008070);
    auto& dest = boot_registers_.at(0xfe008074);
    auto& count = boot_registers_.at(0xfe008078);
    if (control != 0x104421 || !count || count > (color_ ? ram_.size() / 32 : 0x20000u))
        throw Fault("unsupported SH7305 DMA mode or count");
    if ((source | dest) & 31) {
        boot_registers_.at(0xfe008060) |= 4;
        return;
    }
    auto data = mapped_ram(source, 32);
    if (data.size() != 32 || !covers(map_.ram_base, ram_.size(), dest, count * 32))
        throw Fault("SH7305 DMA outside mapped RAM");
    auto out = ram_at(dest, count * 32);
    std::array<u8, 32> unit{};
    std::copy(data.begin(), data.end(), unit.begin());
    for (unsigned i = 0; i < count; ++i)
        std::copy(unit.begin(), unit.end(), out.begin() + i * 32);
    dest += count * 32;
    count = 0;
    control |= 2;
}
u32 Probe::access_read(Access access, u32 address, unsigned width) {
    check_access(access, address, width);
    address = translate(address, false);
    const auto p = physical(address);
    std::span<const u8> bytes;
    // No peripheral drives the unused CS2 window below ClassPad II RAM.
    // Model an undriven longword data read as zero. In particular the OS
    // inspects a word below the first scan buffer on leaving initial setup.
    if (color_ && map_.s29gl512p && map_.ram_base == 0x0c000000 && access == Access::read &&
        width == 4 && p >= 0x08000000 && p < 0x0c000000)
        return 0;
    // The ClassPad II driver first checks DQ7 low and DQ3 high, then polls
    // DQ7 for completion. Expose status only in the busy sector.
    if (map_.s29gl512p && cpu_.cycles < erase_until_ && (p & ~0x1ffffu) == erase_base_ &&
        access == Access::read && width == 2)
        return 8;
    // S29GL-P x16 autoselect and CFI geometry words. Only answer
    // documented addresses. Instruction fetches in query mode are invalid.
    if ((nor_step_ == NorStep::autoselect || nor_step_ == NorStep::cfi) && p < rom_.size()) {
        if (access == Access::read && width == 2) {
            if (nor_step_ == NorStep::autoselect) {
                switch (p / 2) {
                case 0:
                    return 0x0001;
                case 1:
                    return 0x227e;
                case 14:
                    return map_.s29gl512p ? 0x2223u : 0x2222u;
                case 15:
                    return 0x2201;
                }
            } else {
                const u16 geometry[] = {u16(map_.s29gl512p ? 26 : 25), 2, 0, 6, 0, 1, 0xff,
                                        u16(map_.s29gl512p),           0, 2};
                if (p / 2 >= 0x27 && p / 2 < 0x27 + std::size(geometry))
                    return geometry[p / 2 - 0x27];
            }
        }
        stop_access(access, address, width, "unsupported NOR identification read");
    }
    if (covers(map_.rom_base, rom_.size(), p, width))
        bytes = std::span<const u8>(rom_).subspan(p - map_.rom_base, width);
    else if (const auto ram = mapped_ram(address, width); !ram.empty())
        bytes = ram;
    else if (access == Access::read && map_.sh7305_reset && width == 1 && address == 0xa4520000)
        return rwdt_counter_;
    else if (access == Access::read && map_.sh7305_reset && width == 1 && address == 0xa4520004)
        return rwdt_control_;
    else if (access == Access::read) {
        if (map_.pclk_hz) {
            if (address >= 0xa4cb0000 && address < 0xa4cb0020) {
                const auto off = address & 15;
                if (off == 12 && width == 4)
                    return register_value(0xa4cb000c);
                if (off == 0 && (width == 2 || width == 4)) {
                    auto status = detail::bcd_status(register_value(0xa4cb0000));
                    return width == 2 ? status >> 16 : status;
                }
            }
            if (address >= UsbController::base && address < UsbController::base + 0x100)
                return usb_->read(address - UsbController::base, width);
            if (address >= Scif::base && address < Scif::base + 0x100)
                return scif_->read(address - Scif::base, width, cpu_.cycles);
            if (map_.sh7724_pfc && width == 1 && address == 0xb4008000)
                return panel_read();
            if (map_.sh7724_pfc && width == 1 && address >= 0xb7000000 && address <= 0xb7000003) {
                if (auto v = display_control_[address & 3])
                    return *v;
                stop_access(Access::read, address, width, "unknown LCD control reset");
            }
            if (width == 1 && ((address >= 0xa40800c0 && address <= 0xa40800f0 && !(address & 3)) ||
                               address == 0xa4140064))
                return 0; // IMCR is a clear command, not a mirror of IMR
            if (auto value = timer_read(address, width))
                return *value;
            if (width == 2 && address >= 0xa44b0000 && address <= 0xa44b001c) {
                advance_scanner();
                if (address == 0xa44b0012) {
                    // In automatic mode the IRQ handler and standby task poll
                    // bit 0 for release even when the edge has been acknowledged.
                    const bool automatic = (boot_registers_.at(0xa44b0010) & 0x200) != 0;
                    const bool released =
                        std::ranges::none_of(scanned_keys_, [](u16 bits) { return bits != 0; });
                    return scan_due_ || (automatic && released) ? 1u : 2u;
                }
                if (address < 0xa44b000c)
                    return scanned_keys_[(address - 0xa44b0000) / 2];
            }
        }
        if (map_.sh7291_init) {
            if (auto data = sh7291_read(address, width))
                return *data;
        }
        if (map_.sh7291_init && map_.rtc_hz) {
            if ((address == 0xa4000000 || address == 0xffffffd8) && width == 4)
                return boot_registers_.at(address);
            if (((address >= 0xa44c0030 && address <= 0xa44c003c) ||
                 (address >= 0xfffffe92 && address < 0xfffffeb8))) {
                if (auto value = timer_read(address, width))
                    return *value;
            }
        }
        if (map_.pclk_hz || (map_.sh7291_init && map_.rtc_hz)) {
            const u32 base = map_.sh7291_init ? 0xfffffe00 : 0xa413fe00;
            if (address >= base + 0xc2 && address <= base + 0xce && !(address & 1) &&
                width == (address == base + 0xce ? 2u : 1u)) {
                advance_calendar();
                return calendar_[(address - (base + 0xc2)) / 2];
            }
            if (address == base + 0xdc && width == 1) {
                advance_calendar();
                return rtc_status_;
            }
            if (address == base + 0xde && width == 1)
                return rtc_control_;
        }
        if (color_ && map_.pclk_hz) {
            if (width == 2 && address == 0xb4000000 && panel_data())
                return color_->read();
            if (width == 4 && address >= 0xfe008020 && address <= 0xfe00802c)
                return lcd_dma_[(address - 0xfe008020) / 4];
            if (width == 2 && address == 0xa40501dc)
                return pin_select_;
            if (width == 1 && address >= 0xa4470000 && address <= 0xa4470014 && !(address & 3))
                return iic_.read((address - 0xa4470000) / 4, cpu_.cycles);
        }
        if (const auto value = gpio_read(address, width))
            return *value;
        if (map_.sh7291_init && (width == 1 || width == 2) && address == 0xffffff84)
            return sh7291_wdt_counter_;
        if (map_.sh7291_init && (width == 1 || width == 2) && address == 0xffffff86)
            return sh7291_wdt_control_;
        if (const auto value = adc_read(address, width))
            return *value;
        if (map_.rtc_hz && width == 1 && address == (map_.sh7291_init ? 0xfffffec0u : 0xa413fec0u))
            return detail::rtc_divider(cpu_.cycles - rtc_origin_, *map_.rtc_hz);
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
// CP330+ uses a 16-word buffered program command. Keep the source region
// immutable. Accept only the observed 128 KiB sector addressing hypothesis,
// stage a contiguous line, and publish it atomically on confirmation.
// The named reference profile also enables word programming and sector
// erase on this tail. There is no persistence or busy timing.
void Probe::nor_write(u32 address, u32 offset, unsigned width, u32 value) {
    const auto fail = [&](const char* reason) {
        nor_step_ = NorStep::idle;
        stop_access(Access::write, address, width, reason, value);
    };
    const auto word = u16(value);
    const u32 line_bytes = map_.gl_series() ? 64 : 32;
    if (nor_step_ == NorStep::idle) {
        if (map_.gl_series() && offset == 0xaa && width == 2 && word == 0x98) {
            nor_step_ = NorStep::cfi;
            return;
        }
        for (unsigned i = 0; i < width; i += 2) {
            const auto off = (offset + i) & 0xfff;
            const auto cmd = u8(value >> ((width - 2 - i) * 8));
            if ((off & 0xff) == 0xaa && cmd == 0x98)
                return fail("NOR query requires device identification");
            if (off == 0xaaa && cmd == 0xaa) {
                if (!map_.nor_buffer_start || width != 2 || offset != 0xaaa || word != 0xaa)
                    return fail("unsupported NOR unlock");
                nor_step_ = NorStep::unlock;
                return;
            }
        }
        ++nor_idle_writes_;
        return;
    }
    if (width != 2)
        return fail("expected x16 command");
    const u32 sector = nor_target_ & ~0x1ffffu;
    switch (nor_step_) {
    case NorStep::unlock:
        if (offset != 0x554 || word != 0x55)
            return fail("expected NOR unlock 55");
        nor_step_ = NorStep::command;
        return;
    case NorStep::autoselect:
    case NorStep::cfi:
        if (word != 0xf0)
            return fail("expected NOR query reset");
        nor_step_ = NorStep::idle;
        return;
    case NorStep::bypass:
        if (word == 0x90)
            nor_step_ = NorStep::bypass_exit;
        else if (word == 0xa0)
            nor_step_ = NorStep::bypass_program;
        else
            return fail("expected NOR bypass command");
        return;
    case NorStep::bypass_exit:
        if (word != 0)
            return fail("expected NOR bypass exit");
        nor_step_ = NorStep::idle;
        return;
    case NorStep::program:
    case NorStep::bypass_program:
        if (offset < *map_.nor_buffer_start)
            return fail("program outside volatile tail");
        rom_[offset] &= u8(word >> 8);
        rom_[offset + 1] &= u8(word);
        ++nor_programs_;
        nor_step_ = nor_step_ == NorStep::program ? NorStep::idle : NorStep::bypass;
        return;
    case NorStep::erase_aa:
        if (offset != 0xaaa || word != 0xaa)
            return fail("expected NOR erase AA");
        nor_step_ = NorStep::erase_55;
        return;
    case NorStep::erase_55:
        if (offset != 0x554 || word != 0x55)
            return fail("expected NOR erase 55");
        nor_step_ = NorStep::erase_sector;
        return;
    case NorStep::erase_sector: {
        const auto start = offset & ~0x1ffffu;
        if (word != 0x30 || start < *map_.nor_buffer_start || u64(start) + 0x20000 > rom_.size())
            return fail("expected sector erase in volatile tail");
        std::fill_n(rom_.begin() + start, 0x20000, u8{0xff});
        if (map_.s29gl512p) {
            erase_base_ = start;
            // A bounded functional erase interval in model cycles.
            erase_until_ = cpu_.cycles + 100000;
        }
        ++nor_erases_;
        nor_step_ = NorStep::idle;
        return;
    }
    case NorStep::command:
        if (map_.gl_series() && offset == 0xaaa) {
            switch (word) {
            case 0xf0:
                nor_step_ = NorStep::idle;
                return;
            case 0xa0:
                nor_step_ = NorStep::program;
                return;
            case 0x20:
                nor_step_ = NorStep::bypass;
                return;
            case 0x80:
                nor_step_ = NorStep::erase_aa;
                return;
            }
        }
        if (word == 0x90 && offset == 0xaaa) {
            if (!map_.gl_series())
                return fail("NOR autoselect requires explicit identification");
            nor_step_ = NorStep::autoselect;
            return;
        }
        if (word != 0x25 || offset < *map_.nor_buffer_start)
            return fail("expected buffer load in volatile tail");
        nor_target_ = offset;
        nor_step_ = NorStep::count;
        return;
    case NorStep::count:
        if (offset != sector || word >= nor_buffer_.size() ||
            (nor_target_ % line_bytes) + 2u * (word + 1) > line_bytes ||
            u64(nor_target_) + 2u * (word + 1) > rom_.size())
            return fail("invalid NOR buffer count or boundary");
        nor_count_ = word + 1;
        nor_used_ = 0;
        nor_step_ = NorStep::words;
        return;
    case NorStep::words:
        if (offset != nor_target_ + 2 * nor_used_)
            return fail("non-contiguous NOR buffer");
        nor_buffer_[nor_used_++] = word;
        if (nor_used_ == nor_count_)
            nor_step_ = NorStep::confirm;
        return;
    case NorStep::confirm:
        if (offset != sector || word != 0x29)
            return fail("expected NOR buffer confirm");
        for (u32 i = 0; i < nor_count_; ++i) {
            rom_[nor_target_ + 2 * i] &= u8(nor_buffer_[i] >> 8);
            rom_[nor_target_ + 2 * i + 1] &= u8(nor_buffer_[i]);
        }
        ++nor_programs_;
        nor_step_ = NorStep::idle;
        return;
    case NorStep::idle:
        break;
    }
    return fail("invalid NOR command state");
}

void Probe::write(u32 address, unsigned width, u32 value) {
    check_access(Access::write, address, width);
    address = translate(address, true);
    const auto p = physical(address);
    auto bytes = mapped_ram(address, width);
    if (bytes.empty()) {
        if (map_.pclk_hz) {
            // The 330 Plus math routines use the second register window
            // (0x8059bb48). Both windows share packed-decimal state.
            if (address >= 0xa4cb0000 && address < 0xa4cb0020) {
                const auto off = address & 15;
                if (width == 4 && (off == 4 || off == 8)) {
                    boot_registers_[0xa4cb0000 + off] = value;
                    return;
                }
                if (width == 2 && off == 0 && !(value & 0xfff8)) {
                    const auto result =
                        detail::packed_bcd(register_value(0xa4cb0004), register_value(0xa4cb0008),
                                           value, register_value(0xa4cb0000));
                    boot_registers_[0xa4cb000c] = result.value;
                    boot_registers_[0xa4cb0000] = result.carry;
                    return;
                }
            }
            if (address >= UsbController::base && address < UsbController::base + 0x100) {
                usb_->write(address - UsbController::base, width, value);
                usb_poll_ |= usb_->irq();
                return;
            }
            if (address >= Scif::base && address < Scif::base + 0x100) {
                scif_->write(address - Scif::base, width, value, cpu_.cycles);
                return;
            }
            if (map_.sh7724_pfc && width == 1 && address == 0xb4008000) {
                panel_write(u8(value));
                return;
            }
            if (map_.sh7724_pfc && width == 1 && address >= 0xb7000000 && address <= 0xb7000003) {
                display_control_[address & 3] = u8(value);
                return;
            }
            if (timer_write(address, width, value))
                return;
            if (width == 1 && ((address >= 0xa40800c0 && address <= 0xa40800f0 && !(address & 3)) ||
                               address == 0xa4140064)) {
                boot_registers_.at(address - (address == 0xa4140064 ? 0x20 : 0x40)) &= ~u8(value);
                return;
            }
        }
        if (color_ && map_.pclk_hz) {
            if (width == 2 && address == 0xb4000000) {
                color_->write(panel_data(), u16(value));
                return;
            }
            if (width == 4 && address >= 0xfe008020 && address <= 0xfe00802c) {
                auto& reg = lcd_dma_[(address - 0xfe008020) / 4];
                if (address == 0xfe008028)
                    value &= 0xffffff;
                if (address == 0xfe00802c)
                    value = (value & ~2u) | (reg & value & 2u);
                reg = value;
                service_lcd_dma();
                return;
            }
            if (width == 2 && address == 0xa40501dc) {
                pin_select_ = u16(value);
                return;
            }
            if (width == 1 && address >= 0xa4470000 && address <= 0xa4470014 && !(address & 3)) {
                if (address == 0xa4470000 && u8(value) == 0x84) {
                    const auto& point = pen_.state();
                    iic_.contact(point.x, point.y);
                }
                iic_.write((address - 0xa4470000) / 4, u8(value), cpu_.cycles);
                return;
            }
        }
        if (map_.sh7291_init && sh7291_write(address, width, value))
            return;
        if (map_.sh7291_init && map_.rtc_hz &&
            ((address >= 0xa44c0030 && address <= 0xa44c003c) ||
             (address >= 0xfffffe92 && address < 0xfffffeb8)) &&
            timer_write(address, width, value))
            return;
        if (map_.pclk_hz || (map_.sh7291_init && map_.rtc_hz)) {
            const u32 base = map_.sh7291_init ? 0xfffffe00 : 0xa413fe00;
            if (width == 1 && address == base + 0xde) {
                if (!(value & 8) || (value & 4))
                    stop_access(Access::write, address, width,
                                "RTC oscillator stop or adjustment not modeled", value);
                advance_calendar();
                if (value & 2) {
                    rtc_second_ = 0;
                    rtc_origin_ = cpu_.cycles;
                }
                constexpr unsigned rates[]{0, 256, 64, 16, 4, 2, 1, 0};
                const auto select = (value >> 4) & 7;
                const auto period = select == 7 ? 2ull * *map_.rtc_hz
                                    : select    ? std::max(1u, *map_.rtc_hz / rates[select])
                                                : 0;
                if (period != periodic_period_ || (value & 2)) {
                    periodic_period_ = period;
                    periodic_due_.reset();
                    if (period)
                        periodic_due_ = cpu_.cycles + period - (cpu_.cycles - rtc_origin_) % period;
                }
                if (map_.sh7291_init)
                    value &= 0x7fu | (rtc_control_ & 0x80u); // PEF is write-zero-to-clear
                rtc_control_ = u8(value & 0xf9);
                return;
            }
            if (address >= base + 0xc2 && address <= base + 0xce && !(address & 1) &&
                width == (address == base + 0xce ? 2u : 1u)) {
                const auto i = (address - (base + 0xc2)) / 2;
                if (!(rtc_control_ & 1) && detail::rtc::valid_field(i, value))
                    calendar_[i] = u16(value);
                return;
            }
            if (width == 1 && address == base + 0xdc) {
                if (!map_.sh7291_init && (value & 0x18))
                    stop_access(Access::write, address, width, "RTC interrupt routing unavailable",
                                value);
                advance_calendar();
                rtc_status_ &= u8(value & 0x81);
                if (map_.sh7291_init)
                    rtc_status_ |= u8(value & 0x18);
                return;
            }
        }
        if (map_.sh7291_init && (address == 0xa40a0008 || address == 0xa40a000c)) {
            // UCLKCR/FCLKCR have byte readback and keyed word writes.
            if (width != 2)
                stop_access(Access::write, address, width, "clock register requires keyed word",
                            value);
            if ((value >> 8) == (address == 0xa40a0008 ? 0xa5u : 0x5au))
                boot_registers_.at(address) = u8(value);
            return;
        }
        if (map_.sh7291_init && width == 4 && address == 0xa4fd5440) {
            // PVOS uses MOV.L to issue the area 3 SDRAM mode command.
            sdram_mode_bits_[1] = u16(address & 0xfff);
            return;
        }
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
        if (map_.rtc_hz && width == 1 && address == (map_.sh7291_init ? 0xfffffec0u : 0xa413fec0u))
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
            if (color_ && ((address == 0xa4150044 && value == 0x80000000) ||
                           (address == 0xa4150028 && (value & ~0x87000000u) == 0))) {
                boot_registers_[address] = value;
                return;
            }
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
            if (map_.sh7291_init && width == 1)
                for (const auto& pin : sh7291_pin_fields)
                    if (address == pin.first)
                        value &= pin.second;
            if (map_.sh7291_init && sh7291_bus_register(address, width)) {
                const auto offset = address - sh7291_bsc;
                if (!offset)
                    value = (value & 0x7b) | 0x10;
                else if (offset <= 0x20)
                    value &= 0x36db7600;
                else if (offset == 0x44)
                    value &= 0x91d09;
                else {
                    const u32 type = (boot_registers_.at(address - 0x20) >> 12) & 7;
                    value &= wait_fields[(offset - 0x24) / 4][type];
                }
                boot_registers_.at(address) = value;
                return;
            }
            if (map_.sh7291_init && width == 1 &&
                (address == 0xa4000004 || address == 0xa4000006 || address == 0xa4000008)) {
                // No IRQ sources are attached yet. W0C never sets a flag.
                boot_registers_[address] &= value;
                return;
            }
            if (address == 0xff2f0004)
                value &= 0x1f;
            if (map_.pclk_hz) {
                if (address == 0xfe00808c && (value & 1))
                    throw Fault("SH7305 DMA channel 5 transfer unavailable");
                if (address >= 0xfe008060 && address <= 0xfe00807c) {
                    if (address == 0xfe008060) {
                        if (value & 0xfff8)
                            stop_access(Access::write, address, width, "unsupported DMA operation",
                                        value);
                        value = (value & 1) | (boot_registers_.at(address) & value & 6);
                    }
                    if (address == 0xfe008078)
                        value &= 0xffffff;
                    if (address == 0xfe00807c)
                        value = (value & ~2u) | (boot_registers_.at(address) & value & 2u);
                    boot_registers_[address] = value;
                    service_dma();
                    return;
                }
                if (address >= 0xa44b000c && address <= 0xa44b001c) {
                    advance_scanner();
                    if (address == 0xa44b0014)
                        value = (value & 0xff00) | (boot_registers_.at(address) & ~value & 255);
                    if (address == 0xa44b0014)
                        key_irq_ = (value & (value >> 8) & 10) != 0 &&
                                   (boot_registers_.at(0xa44b000c) & 0x8000);
                    if (address == 0xa44b000c || address == 0xa44b0010) {
                        boot_registers_[address] = u16(value);
                        key_irq_ = (boot_registers_.at(0xa44b0014) &
                                    (boot_registers_.at(0xa44b0014) >> 8) & 10) != 0 &&
                                   (boot_registers_.at(0xa44b000c) & 0x8000);
                        scan_due_.reset();
                        if ((boot_registers_.at(0xa44b000c) & 0x8000) &&
                            (boot_registers_.at(0xa44b0010) & 0x800))
                            scan_due_ = cpu_.cycles + std::max(1u, *map_.rtc_hz / 1000u);
                        return;
                    }
                }
                if ((address >= 0xa4080080 && address <= 0xa40800b0) || address == 0xa4140044)
                    value |= boot_registers_.at(address);
                if (address == 0xa4140024) {
                    value &= boot_registers_.at(address);
                    if (!color_)
                        pen_irq_ = value & 0x80;
                }
                if (address == 0xa4150030 && delay_.enabled && (value & 0x4000))
                    stop_access(Access::write, address, width, "cannot gate active delay timer",
                                value);
                if (address == 0xa40501d4 && !(value & 0x600))
                    usb_->power_off();
                if (address == 0xa4150030)
                    scif_->configure_clock(*map_.pclk_hz, !(value & 0x80), cpu_.cycles);
                if (address >= 0xfe3c0000 && address <= 0xfe3c0214)
                    value &= 0xffffff;
                if ((address == 0xfe2ffd04 || address == 0xfe3ffd04) && value != 1)
                    stop_access(Access::write, address, width, "DSP execution is not modeled",
                                value);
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
        if (map_.nor_x16 && width >= 2 && covers(map_.rom_base, rom_.size(), p, width))
            return nor_write(address, p - map_.rom_base, width, value);
        stop_access(Access::write, address, width,
                    covers(map_.rom_base, rom_.size(), p, width) ? "ROM is read-only"
                                                                 : "unmapped address",
                    value);
    }
    for (unsigned i = 0; i < width; ++i)
        bytes[i] = u8(value >> ((width - i - 1) * 8));
}
void Probe::load_tlb() {
    if (map_.sh7291_init) {
        detail::sh3::load(boot_registers_);
        return;
    }
    if (!map_.sh7305_reset)
        throw Fault("ClassPad MMU is not modeled in array-only mode");
    mmu_.load_entry(register_value(0xff000010), register_value(0xff000000),
                    register_value(0xff000004), register_value(0xff000034));
}
void Probe::record_mmu_fault(MmuFault fault) {
    // Keep the failing address in the error when dispatch would itself
    // require an unmodelled reset. Otherwise let Sh4Executor enter the vector.
    if (!(cpu_.sr & BL)) {
        if (map_.sh7291_init) {
            boot_registers_[0xfffffffc] = fault.va;
            boot_registers_[0xfffffff0] =
                (boot_registers_[0xfffffff0] & 255u) | (fault.va & 0xfffffc00u);
            return;
        }
        boot_registers_[0xff00000c] = fault.va;
        boot_registers_[0xff000000] =
            (register_value(0xff000000) & 255u) | (fault.va & 0xfffffc00u);
        return;
    }
    std::ostringstream message;
    message << "unhandled ClassPad MMU exception: VA=0x" << std::hex << fault.va << " code=0x"
            << fault.code << " vector=0x" << fault.vector;
    throw Fault(message.str());
}

RunResult Probe::run(u64 budget, const std::set<u32>& stops) {
    if (terminal_) {
        auto result = *terminal_;
        result.executed = 0;
        return result;
    }
    const auto start = cpu_.cycles;
    Sh4Executor<Probe> executor(cpu_, pipeline_, *this);
    u32 pc = cpu_.pc;
    try {
        if (map_.paired_pen && pen_down_ != pen_.state().down) {
            pen_down_ = pen_.state().down;
            if (color_) {
                pen_irq_ = pen_down_;
            } else if (pen_down_) {
                boot_registers_.at(0xa4140024) |= 0x80;
                pen_irq_ = true;
            }
        }
        while (cpu_.cycles - start < budget) {
            if (!stops.empty() && stops.contains(cpu_.pc))
                break;
            if (cpu_.sleeping) {
                if (!map_.follow_sleep)
                    break;
                update_interrupts();
                if (cpu_.sleeping) {
                    constexpr auto never = ~u64{0};
                    const auto next =
                        std::min({timer_due_, iic_.deadline(), periodic_due_.value_or(never),
                                  scan_due_.value_or(never), adc_deadline_.value_or(never),
                                  scif_->deadline()});
                    if (next <= cpu_.cycles)
                        throw Fault("stalled sleep clock");
                    const auto delay = std::min(next - cpu_.cycles, budget - (cpu_.cycles - start));
                    cpu_.cycles += delay;
                    cpu_.idle += delay;
                    advance_adc();
                    continue;
                }
            }
            if (map_.sh7291_init && (periodic_due_ || timer_irq_ || cpu_.cycles >= timer_due_))
                update_interrupts();
            if (map_.pclk_hz &&
                (periodic_due_ || scan_due_ || usb_poll_ || pen_irq_ || key_irq_ ||
                 iic_.pending() || cpu_.cycles >= iic_.deadline() || adc_irq_ || timer_irq_ ||
                 cpu_.cycles >= timer_due_ || scif_->irq() || scif_->deadline() <= cpu_.cycles))
                update_interrupts();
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
