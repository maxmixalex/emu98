#pragma once
#include "emu98/cpu.hpp"
#include "emu98/classpad_color.hpp"
#include "emu98/detail/sh_timer.hpp"
#include "emu98/mmu.hpp"
#include "emu98/scif.hpp"
#include "emu98/usb.hpp"

#include <array>
#include <optional>
#include <map>
#include <span>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace emu98::classpad_bw {
// Research identities, not admitted fx-series MachineProfiles.
enum class Model : u8 { cp300, cp300_plus, cp330, cp330_plus, cp400, cg500, cp400e };
constexpr bool color_model(Model m) {
    return m == Model::cp400 || m == Model::cg500 || m == Model::cp400e;
}
enum class CpuFamily : u8 { sh3_candidate, sh4a_candidate };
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
    // SH7291 initialization. Set rtc_hz to enable the two RTC interrupt sources.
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
    // Opt into the SH7305 reset-path peripheral assumptions (P-clock in Hz).
    std::optional<u32> pclk_hz = {};
    bool follow_sleep = false; // run the SH7305 event clock through SLEEP
    bool paired_pen = false;   // complementary custom ADC scan, normal ADC unchanged
    bool s29gl256p = false;    // explicit reference geometry, not an observed board ID
    bool s29gl512p = false;
    bool gl_series() const {
        return s29gl256p || s29gl512p;
    }
    bool nor_x16 = false;                     // diagnostic AMD-style read-array mode
    std::optional<u32> nor_buffer_start = {}; // first writable byte of the volatile tail
    std::optional<u32> entry_sr = {};         // explicit SH7291 RAM handoff, never a reset default
};
enum class Access : u8 { fetch, read, write };
struct BusStop {
    Access access;
    u32 address;
    unsigned width;
    std::string reason;
    std::optional<u32> value; // original value on a failed guest write
};
enum class Stop : u8 { budget, sleep, bus, cpu_fault };
struct RunResult {
    Stop stop;
    u64 executed;
    u32 instruction_pc;
    std::optional<BusStop> bus;
    std::string detail;
};

// Strict bring-up port sharing Emu98's SuperH executor. Explicit MMIO and
// board hypotheses. No OS-specific bypasses. A fault is terminal.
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
    RunResult run(u64 budget, const std::set<u32>& stops = {});
    std::span<const u8> flash_image() const noexcept {
        return rom_;
    }
    std::span<const u8> inspect(u32 address, std::size_t size) const;
    u64 nor_erases() const noexcept {
        return nor_erases_;
    }
    u64 nor_programs() const noexcept {
        return nor_programs_;
    }
    u64 nor_idle_writes() const noexcept {
        return nor_idle_writes_;
    }
    // External address bits latched by the write-only BSC SDMR2/3 command.
    std::optional<u16> sdram_mode_address_bits(unsigned area) const;
    void initialize_ram(u32 address, std::span<const u8> data);
    // Independent, caller-supplied Boot ROM for a RAM-entry PVOS session.
    // No firmware service shims or inferred ROM contents.
    // Raw 512+16 byte pages on a reference Toshiba 0x9873 NAND, read-only.
    void attach_nand_9873(std::vector<u8> pages);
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
    // Raw SH7305 scanner coordinates. No ClassPad key-name mapping assumed.
    void key_matrix(unsigned row, unsigned column, bool down);
    // Virtual cable only. No access to the host's USB bus.
    void usb_connect(bool attached);
    bool usb_attached() const {
        return usb_ && usb_->attached();
    }
    bool usb_ready() const {
        return usb_ && usb_->ready();
    }
    // Raw panel window written by the SH7305 guest, independent of CPU RAM.
    Frame panel_frame() const;
    const ColorPanel& color_panel() const {
        if (!color_)
            throw Fault("Expected a ClassPad II display");
        return *color_;
    }
    u64 panel_writes() const noexcept {
        return color_ ? color_->writes() : panel_writes_;
    }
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
    std::optional<ColorPanel> color_;
    std::array<u32, 4> lcd_dma_{};
    void service_lcd_dma();
    ColorIic iic_;
    u64 erase_until_ = 0;
    u32 erase_base_ = 0;
    u16 pin_select_ = 0;
    Map map_;
    std::vector<u8> rom_, ram_;
    struct {
        std::vector<u8> pages;
        std::array<u32, 12> regs{};
        unsigned cursor = 0, left = 0, spare_cursor = 0, spare_left = 0;
    } nand_;
    struct {
        u64 origin = 0;
        u16 count = 0, compare = 0xffff, status = 0;
        bool running = false;
    } cmt_;
    std::array<u8, 8> lcd_control_{};
    void sync_cmt();
    void nand_transfer();
    std::optional<u32> sh7291_read(u32 address, unsigned width);
    bool sh7291_write(u32 address, unsigned width, u32 value);
    CpuState cpu_{};
    CpuPipeline pipeline_{};
    Digitizer pen_{};
    std::array<u8, 0x4000> rs_ram_{};
    std::map<u32, u32> boot_registers_;
    Sh4Mmu mmu_{};
    // Per-instance DSP memory allocated only in the peripheral experiment.
    std::vector<u8> dsp_ram_;
    struct {
        u64 origin = 0;
        u32 count = 0, compare = 0xffffffff;
        bool enabled = false, matched = false, configured = false;
    } delay_;
    std::optional<Scif> scif_;
    friend class ClassPadSession;
    std::optional<UsbController> usb_;
    bool usb_poll_ = false;
    std::array<detail::Timer, 6> etmu_{};
    std::array<detail::Timer, 3> tmu_{};
    u8 tstr_ = 0;
    u64 timer_due_ = ~u64{0};
    bool timer_irq_ = false;
    detail::TimerClock timer_clock(const detail::Timer& t, bool extended) const;
    void sync_timers();
    std::array<u16, 6> keys_{}, scanned_keys_{};
    std::optional<u64> scan_due_;
    std::array<u16, 7> calendar_{0, 0, 0, 5, 1, 1, 0x2010};
    u64 rtc_second_ = 0, rtc_origin_ = 0;
    u8 rtc_status_ = 0;
    void advance_calendar();
    u8 rtc_control_ = 9; // running oscillator and calendar
    std::optional<u64> periodic_due_;
    u64 periodic_period_ = 0;
    void update_interrupts();
    void enter_interrupt(u32 event);
    bool key_irq_ = false, pen_irq_ = false, pen_down_ = false;
    void advance_scanner();
    void service_dma();
    void advance_timers();
    std::optional<u32> timer_read(u32 address, unsigned width);
    bool timer_write(u32 address, unsigned width, u32 value);
    u8 rwdt_counter_ = 0, rwdt_control_ = 0;
    std::array<u8, 20> gpio_latches_{}, gpio_masks_{}, gpio_levels_{};
    std::array<u8, 30 * 320 * 2 + 10> display_ram_{};
    std::array<std::optional<u8>, 4> display_control_{};
    unsigned panel_cursor_ = 0;
    std::optional<u8> panel_low_;
    bool panel_dummy_ = false, panel_addressed_ = false;
    u64 panel_writes_ = 0;
    bool panel_data() const;
    u8 panel_read();
    void panel_write(u8 value);
    u64 nor_idle_writes_ = 0, nor_programs_ = 0, nor_erases_ = 0;
    enum class NorStep : u8 {
        idle,
        unlock,
        command,
        count,
        words,
        confirm,
        autoselect,
        cfi,
        program,
        bypass,
        bypass_program,
        bypass_exit,
        erase_aa,
        erase_55,
        erase_sector
    };
    NorStep nor_step_ = NorStep::idle;
    std::array<u16, 32> nor_buffer_{};
    u32 nor_target_ = 0, nor_count_ = 0, nor_used_ = 0;
    void nor_write(u32 address, u32 offset, unsigned width, u32 value);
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
    bool adc_custom_active_ = false;
    bool adc_irq_ = false;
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
