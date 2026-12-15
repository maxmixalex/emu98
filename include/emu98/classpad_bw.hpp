#pragma once
#include "emu98/cpu.hpp"
#include "emu98/mmu.hpp"

#include <array>
#include <optional>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace emu98::classpad_bw {
// Research identities, not admitted fx-series MachineProfiles.
enum class Model { cp300, cp300_plus, cp330, cp330_plus };
enum class CpuFamily { sh3_candidate, sh4a_candidate };
struct ModelInfo {
    Model model;
    std::string_view id, name;
    CpuFamily cpu;
    std::string_view soc_candidate;
};
std::span<const ModelInfo> models() noexcept;
const ModelInfo& model_info(Model model);
const ModelInfo& model_info(std::string_view id);

inline constexpr unsigned lcd_width = 160, lcd_height = 240;
inline constexpr unsigned lcd_stride = lcd_width / 8;
inline constexpr unsigned lcd_bytes = lcd_stride * lcd_height;

// Canonical output, MSB-first, one = dark. Not an assumed LCD register layout.
struct Frame {
    std::array<u8, lcd_bytes> bytes{};
    bool pixel(unsigned x, unsigned y) const;
    void set_pixel(unsigned x, unsigned y, bool dark);
    static Frame from_rows(std::span<const u8> data, unsigned stride, bool lsb_first = false,
                           bool invert = false);
};

// Entire active digitizer, including the printed icon strip, not just LCD.
// Physical geometry must be measured and provided by the frontend.
struct PanelRect {
    int x, y, width, height;
};
struct PenState {
    u16 x = 0, y = 0; // inclusive 0..65535 full-panel coordinates
    bool down = false;
    u64 generation = 0;
};
class Digitizer {
  public:
    const PenState& state() const noexcept {
        return state_;
    }
    bool press(PanelRect panel, int x, int y);
    bool move(PanelRect panel, int x, int y);
    bool release(PanelRect panel, int x, int y);
    bool cancel() noexcept;
    bool contact(u16 x, u16 y, bool down) noexcept;
    // Generic ratiometric sample; no guessed ADC channels or wiring.
    std::optional<u16> sample(bool y_axis, unsigned bits, bool reverse = false) const;

  private:
    PenState state_{};
};

struct Map {
    // Explicit physical external memory mappings with P1/P2 aliases.
    // No ClassPad address, size, entry point, or stack is guessed.
    u32 rom_base, entry, ram_base, ram_size;
    std::optional<u32> stack;
    // Explicit research mode for the observed SH7305 reset path.
    bool sh7305_reset = false;
    // Optional initial RAM image: no ROM mapping or cold-boot assumptions.
    std::optional<u32> ram_load;
    // SH7291 interrupt-priority register initialization, not IRQ delivery.
    bool sh7291_init = false;
    // Explicit diagnostic seed for the SH7305 clock registers. Not a
    // board-qualified reset configuration; no clock frequency claimed.
    std::optional<u32> pll_seed = {};
    std::optional<u32> frq_seed = {};
    // Explicit neighboring-SH7724 reset hypothesis. Not ClassPad board data.
    bool sh7724_pfc = false;
    // SH7305-specific pull-control latches: explicit reset hypothesis only.
    std::optional<u8> pull_seed = {};
    // Model cycles/second for an explicitly running 32.768kHz RTC divider.
    std::optional<u32> rtc_hz = {};
};
enum class Access { fetch, read, write };
struct BusStop {
    Access access;
    u32 address;
    unsigned width;
    std::string reason;
    std::optional<u32> value; // original value on a failed guest write
};
enum class Stop { budget, sleep, bus, cpu_fault };
struct RunResult {
    Stop stop;
    u64 executed;
    u32 instruction_pc;
    std::optional<BusStop> bus;
    std::string detail;
};

// Strict bring-up port sharing Emu98's SuperH executor. No fabricated MMIO,
// flash commands, IRQs, or OS-specific bypasses. A fault is terminal.
class Probe {
  public:
    Probe(Model model, std::span<const u8> rom, Map map);
    const ModelInfo& info() const {
        return model_info(model_);
    }
    const CpuState& cpu() const noexcept {
        return cpu_;
    }
    Digitizer& digitizer() noexcept {
        return pen_;
    }
    const Digitizer& digitizer() const noexcept {
        return pen_;
    }
    RunResult run(u64 budget);
    // External address bits latched by the write-only BSC SDMR2/3 command.
    std::optional<u16> sdram_mode_address_bits(unsigned area) const;
    void initialize_ram(u32 address, std::span<const u8> data);
    // Independent, caller-supplied Boot ROM for a RAM-entry PVOS session.
    // No firmware service shims or inferred ROM contents.
    void attach_boot_rom(u32 physical_base, std::span<const u8> image);
    // External logic levels for the explicitly enabled GPIO model.
    // mask identifies pins driven by the external board, not output latches.
    void gpio_inputs(char port, u8 mask, u8 levels);
    // Explicit board diagnostic wiring. No ClassPad pen-detect pin is assumed.
    void connect_pen_detect(char port, unsigned pin, bool active_low);
    // Diagnostic analog wiring: input voltage expressed as a 10-bit ratio.
    // No fixed ClassPad channel assignment or open-circuit voltage assumed.
    void adc_input(unsigned channel, u16 sample);
    void connect_pen_axis(unsigned channel, bool y_axis, bool reverse, u16 released);
    Frame capture(u32 address, unsigned stride = lcd_stride, bool lsb_first = false,
                  bool invert = false) const;

    // Compile-time CPU port contract.
    u16 fetch(u32 address);
    u32 read(u32 address, unsigned width);
    void write(u32 address, unsigned width, u32 value);
    void load_tlb();
    bool translation_enabled() const noexcept {
        return mmu_.enabled();
    }
    void record_mmu_fault(MmuFault fault);

  private:
    Model model_;
    Map map_;
    std::vector<u8> rom_, ram_;
    CpuState cpu_{};
    CpuPipeline pipeline_{};
    Digitizer pen_{};
    std::array<u8, 0x4000> rs_ram_{};
    std::map<u32, u32> boot_registers_;
    Sh4Mmu mmu_{};
    u8 rwdt_counter_ = 0, rwdt_control_ = 0;
    std::array<u8, 20> gpio_latches_{}, gpio_masks_{}, gpio_levels_{};
    u64 clock_busy_until_ = 0;
    std::array<std::optional<u16>, 2> sdram_mode_bits_{};
    u8 sh7291_wdt_counter_ = 0, sh7291_wdt_control_ = 0;
    u64 wdt_tick_ = 0;
    void advance_wdt();
    struct AnalogWire {
        bool y_axis, reverse;
        u16 released;
    };
    std::array<std::optional<u16>, 4> adc_inputs_{};
    std::array<std::optional<AnalogWire>, 4> adc_wires_{};
    std::array<u16, 4> adc_results_{};
    u16 adc_control_ = 0x40, adc_custom_ = 0x20aa, adc_mode_ = 0, adc_ports_ = 0;
    unsigned adc_channel_ = 0, adc_last_ = 0;
    std::optional<u64> adc_deadline_;
    void advance_adc();
    void start_adc();
    std::optional<u32> adc_read(u32 address, unsigned width);
    bool adc_write(u32 address, unsigned width, u32 value);
    struct PenWire {
        unsigned port, pin;
        bool active_low;
    };
    std::optional<PenWire> pen_wire_;
    std::optional<u32> gpio_read(u32 address, unsigned width);
    bool gpio_write(u32 address, unsigned width, u32 value);
    u32 register_value(u32 address, unsigned width = 4) const;
    u32 translate(u32 address, bool write);
    bool boot_register(u32 address, unsigned width) const noexcept;
    std::span<u8> mapped_ram(u32 address, unsigned width);
    std::span<const u8> mapped_ram(u32 address, unsigned width) const;
    std::optional<RunResult> terminal_;
    u32 access_read(Access access, u32 address, unsigned width);
    std::span<u8> ram_at(u32 address, std::size_t size);
    std::span<const u8> ram_at(u32 address, std::size_t size) const;
};
} // namespace emu98::classpad_bw
