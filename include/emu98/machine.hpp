#pragma once
#include "emu98/cpu.hpp"
#include "emu98/debug_tools.hpp"
#include "emu98/mmu.hpp"
#include "emu98/ml9801a.hpp"
#include "emu98/nor.hpp"
#include "emu98/memory_bus.hpp"
#include "emu98/profile.hpp"
#include <algorithm>
#include "emu98/sd.hpp"
#include "emu98/scif.hpp"
#include "emu98/storage.hpp"
#include "emu98/usb.hpp"
#include <array>
#include <initializer_list>
#include <functional>
#include <memory>
#include <optional>
#include <cstdint>
#include <deque>
#include <map>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace emu98 {
struct Interrupt {
    u32 event, level;
};
// CPU virtual-address data breakpoints; configuration is debugger state, not guest state.
enum class WatchAccess : u8 { read = 1, write = 2, access = 3 };
struct Watchpoint {
    u32 address, size;
    WatchAccess access;
    bool operator==(const Watchpoint&) const = default;
};
struct WatchpointHit {
    u32 pc, address, width, value;
    WatchAccess access;
    bool operator==(const WatchpointHit&) const = default;
};
struct Battery {
    static constexpr u8 manual = 0, alkaline = 1, nimh = 2;
    u8 kind = manual;
    u32 charge_ppm = 1000000;
    u16 capacity_mah = 1200, load_ma = 10;
    bool valid() const {
        return kind <= nimh && charge_ppm <= 1000000 && capacity_mah && capacity_mah <= 10000 &&
               load_ma && load_ma <= 1000;
    }
    bool operator==(const Battery&) const = default;
    u16 millivolts() const;
    u16 adc_code(u16 reference) const {
        return u16(std::min(1023u, (u32(millivolts()) * reference + 750) / 1500));
    }
};
class Machine final {
  public:
    explicit Machine(std::span<const u8> rom, bool strict_mmio = false,
                     std::optional<NorProfile> nor = std::nullopt,
                     std::string_view profile_id = gii_sh4a.id);
    // Explicit recovery entry for an image with the known intact Bootcode but
    // a potentially corrupt OS. Does not alter the image or bypass guest boot.
    static std::unique_ptr<Machine> open_recovery(std::span<const u8> image,
                                                  bool strict_mmio = false, NorProfile nor = {});
    std::unique_ptr<Machine> cold_restart(std::optional<CutOutcome> cut = std::nullopt);
    const NorProfile* nor_profile() const noexcept {
        return timed_nor_ ? &timed_nor_->profile() : nullptr;
    }
    std::optional<NorStatus> nor_status() const;
    void attach_sd(std::span<const u8> image, bool writable = false);
    void configure_sd(std::span<const u8> image, bool writable);
    void attach_sparse_sd(SparseSdImage image, bool writable = false);
    void configure_sparse_sd(SparseSdImage image, bool writable);
    void configure_file_sd(std::shared_ptr<FileSdImage> image);
    void mark_sd_saved();
    void reinsert_sd();
    static std::vector<u8> stage_files(std::span<const u8> image,
                                       std::span<const StorageFile> files,
                                       const NorProfile& nor = {},
                                       std::size_t max_g1a_size = native_storage_capacity,
                                       std::string_view directory = {});
    // Experimental offline staging only; not used by live sessions or Qt.
    static std::vector<u8> stage_files_bfile(std::span<const u8> image,
                                             std::span<const StorageFile> files,
                                             const NorProfile& nor = {},
                                             std::size_t max_g1a_size = native_storage_capacity);
    const SdController* sd() const {
        return sd_.get();
    }
    void enable_usb();
    bool storage_transfer_idle() const noexcept;
    bool can_settle_usb_capture() const noexcept;
    bool sh3_storage_idle() const;
    static std::unique_ptr<Machine> open_image(std::span<const u8> image, bool strict_mmio = false,
                                               std::optional<NorProfile> nor = std::nullopt,
                                               std::string_view profile_id = {});
    // Optional GIII board matching and calibration for validated images.
    // Missing flash tail is erased in a private copy, never written to the input.
    enum class GiiiResearchBoard : u8 { graph35e2 = 1, fx9750giii = 2, fx9860giii = 3 };
    enum class NorSpeed : u8 { accelerated, datasheet };
    static std::unique_ptr<Machine> open_giii_research(std::span<const u8> image,
                                                       std::optional<GiiiResearchBoard> model = {},
                                                       std::optional<u8> port_q = {},
                                                       NorSpeed speed = NorSpeed::accelerated);
    // Timing is optional: the legacy model clock counts dispatches.
    // bus_hz=0 disables stalls, without disabling guest caches.
    struct BusTiming {
        // On the sampled SH7305 board a P1 stack write is visible in P2
        // with CCR=105h. Disable for generic CCR.CB behavior.
        bool coherent_p1_ram = true;
        u32 bus_hz = 0;
        u16 ram_first = 3, ram_next = 1, itlb_refill = 2;
    };
    struct BusStats {
        u64 instruction_misses = 0, data_misses = 0, writebacks = 0, beats = 0, stalls = 0,
            itlb_fills = 0;
    };
    void configure_bus(BusTiming timing);
    const BusStats& bus_stats() const {
        return bus_stats_;
    }
    // Both setters describe the ADC pin after the board divider.
    u16 adc_input(unsigned channel) const;
    Battery battery() const;
    void set_battery(Battery pack);
    void set_adc_input(unsigned channel, u16 code);
    void set_adc_voltage(unsigned channel, u32 millivolts, u32 reference_mv);
    static std::vector<u8> create_giii_image(std::span<const u8> prefix);
    static std::unique_ptr<Machine> open_graph35e2_research(std::span<const u8> image);
    void enable_serial(); // Legacy name: attach the external byte transport.
    bool serial_attached() const noexcept {
        return serial_->connected();
    }
    void serial_inject(std::span<const u8> bytes);
    void serial_inject_frames(std::span<const SerialFrame> frames);
    std::vector<u8> serial_drain();
    std::vector<SerialFrame> serial_drain_frames();
    void serial_disconnect() noexcept;
    const Scif* serial() const noexcept {
        return serial_.get();
    }
    void enable_gpio_keys() {
        gpio_keys_ = true;
    }
    // Optional fetch provenance counter for boot-code regression.
    void audit_boot_fetches() {
        audit_boot_ = true;
        boot_fetches_ = 0;
        boot_outside_.reset();
    }
    void usb_connect(bool on);
    UsbHost usb_host();
    bool uses_usb_mass_storage() const noexcept {
        return profile.id == giii_sh4a_research.id || board == BoardVariant::fd10_pro;
    }
    UsbMassStorageHost usb_mass_storage_host();
    const UsbController* usb() const {
        return usb_.get();
    }
    Machine(const Machine&) = delete;
    Machine& operator=(const Machine&) = delete;
    const MachineProfile profile;
    const BoardVariant board;
    CpuState cpu;
    // Controller RAM, including pixels retained when display output is disabled.
    std::array<u8, 1024> lcd{};
    int lcd_contrast_offset() const noexcept;
    bool lcd_display_enabled() const noexcept;
    // Native OFF path, distinct from ordinary interruptible CPU idle.
    bool deep_standby() const noexcept;
    // Slim's LED driver is connected to PD5, active high when configured as output.
    bool slim_backlight() const {
        return profile.id == fx_sh3_slim_boot.id && ((reg(0xa4000106) >> 10) & 3u) == 1 &&
               (reg(0xa4000126) & 0x20u);
    }
    const std::array<u8, 1024>& visible_lcd() const noexcept;
    u64 lcd_writes = 0, lcd_generation = 0;
    // Visible envelope of the native exam LED clock pulse (0 = off).
    bool examination_mode() const noexcept;
    u8 exam_led_level() const noexcept;
    // All state is per-instance; callers serialize access on a single machine.
    void run(u64 cycles);
    void step();
    void key(std::string_view name, std::string_view action = "tap");
    std::size_t keypad_taps_pending() const noexcept {
        return tap_queue_.size() + (tap_active_ != 0 ? 1u : 0u);
    }
    void key_matrix(unsigned row, unsigned col, bool down);
    u32 read(u32 addr, unsigned bytes);
    void write(u32 addr, unsigned bytes, u32 value);
    u32 peek(u32 addr, unsigned bytes) const; // side-effect-free array reads only
    u64 flash_change_count() const noexcept {
        return flash_change_count_;
    }
    std::span<const u8> flash_image() const {
        return memory_.flash_image();
    }
    const std::map<u32, u64>& unknown_mmio() const {
        return unknown_;
    }
    // Diagnostic access counts for generic register shadows. These do not
    // imply that a register is either unimplemented or fully modeled.
    const std::map<u32, std::array<u64, 2>>& shadow_mmio() const noexcept {
        return shadow_mmio_;
    }
    std::string status_json() const;
    void raise_irq(u32 event, u32 level);
    void set_sr(u32);
    // Legacy set/clear replace the complete breakpoint set.
    void set_breakpoint(u32 addr);
    void add_breakpoint(u32 addr);
    void remove_breakpoint(u32 addr);
    void clear_breakpoint() noexcept;
    std::vector<u32> breakpoints() const;
    std::optional<u32> breakpoint_address() const {
        return has_breakpoint_ ? std::optional<u32>(breakpoint_) : std::nullopt;
    }
    // Separate from legacy snapshot-persisted instruction breakpoints.
    void add_conditional_breakpoint(u32 address, std::string_view expression);
    void remove_conditional_breakpoint(u32 address);
    void clear_conditional_breakpoints() noexcept {
        conditional_breakpoints_.clear();
    }
    const std::vector<ConditionalBreakpoint>& conditional_breakpoints() const noexcept {
        return conditional_breakpoints_;
    }
    void debug_set_freeze(std::string_view target, u32 value);
    void debug_remove_freeze(std::size_t index);
    void debug_clear_freezes() noexcept {
        freezes_.clear();
    }
    const std::vector<DebugFreeze>& debug_freezes() const noexcept {
        return freezes_;
    }
    // Explicit catalog of modeled writable registers, with side-effect-free values.
    std::vector<EditablePort> debug_editable_ports() const;
    void debug_write_port(u32 address, unsigned width, u32 value);
    // Read-only native program catalog; no guessed addresses or firmware patches.
    std::vector<BasicProgram> debug_basic_programs() const;
    // Snapshot of validated native objects. Programs and ALPHAMEM use
    // the same single-object archive layout as the OS USB projection.
    std::vector<StorageFile> main_memory_files() const;
    BasicDebugInspection debug_basic_inspection() const;
    const std::optional<BasicCompletion>& debug_basic_completion() const noexcept {
        return basic_completion_;
    }
    bool debug_basic_step_pending() const noexcept {
        return basic_step_ != BasicStep::resume;
    }
    std::optional<BasicLocation> debug_basic_pending_statement() const;
    std::vector<BasicString> debug_basic_strings() const;
    void debug_basic_string_edit(u32 number, std::string_view expected_hex, std::string_view value);
    std::vector<BasicArrayInfo> debug_basic_arrays() const;
    BasicArray debug_basic_array(std::string_view id) const;
    // 1-based indices; preserve object dimensions and existing element type.
    void debug_basic_array_edit(std::string_view id, u32 row, u32 column, std::string_view real,
                                std::optional<std::string_view> imaginary = std::nullopt);
    void debug_basic_enable();
    void debug_basic_disable() noexcept;
    void debug_basic_break(std::string_view program, u32 offset, SourceCondition condition = {});
    void debug_basic_remove(std::string_view program, u32 offset);
    void debug_basic_clear() noexcept;
    // Arm the next native entry or resume past the current entry. Execution
    // is still performed by the ordinary scheduler and honors CPU watchpoints.
    void debug_basic_resume(bool next);
    void debug_basic_step(BasicStep step);
    void debug_python_enable(std::string_view file = {}, std::string_view source = {});
    bool supports_python() const;
    void debug_python_disable() noexcept;
    void debug_python_module(std::string_view file, std::string_view source);
    void debug_python_break(u32 line, std::string_view file = {}, SourceCondition condition = {});
    void debug_python_remove(u32 line, std::string_view file = {});
    void debug_python_step(BasicStep step);
    void debug_python_assign(bool local, std::string_view name, std::int32_t value);
    // Frame 0 is the current instruction; larger indices inspect its callers.
    PythonDebugInspection debug_python_inspection(std::size_t depth = 0) const;
    HardwareInspection inspect_hardware() const;
    // Uses normal timer register semantics, including write-zero-to-clear flags.
    void debug_edit_timer(bool extended, unsigned index, u32 reload, u32 counter, u32 control,
                          bool enabled);
    void debug_write_array(u32 address, std::span<const u8> bytes);
    DebugTrace inspect_trace() const;
    void configure_trace(bool instructions, bool ports);
    void clear_trace() noexcept;
    void clear_instruction_trace() noexcept;
    void clear_port_trace() noexcept;
    void configure_call_stack(bool enabled);
    void clear_call_stack() noexcept;
    CallStackInspection inspect_call_stack() const;
    bool strict_mmio() const noexcept {
        return strict_;
    }
    void add_watchpoint(Watchpoint point);
    void remove_watchpoint(std::size_t index);
    void clear_watchpoints() noexcept;
    void clear_watchpoint_hit() noexcept {
        watch_hit_.reset();
    }
    const std::vector<Watchpoint>& watchpoints() const noexcept {
        return watchpoints_;
    }
    const std::optional<WatchpointHit>& watchpoint_hit() const noexcept {
        return watch_hit_;
    }
    bool has_debug_stops() const noexcept {
        return has_breakpoint_ || debug_stop_.has_value() || !watchpoints_.empty() ||
               !conditional_breakpoints_.empty() || !freezes_.empty() ||
               basic_binding_.has_value() || python_.has_value();
    }
    bool at_breakpoint() const {
        if (wait_cycles_)
            return false;
        return watch_hit_.has_value() ||
               ((debug_stop_ && cpu.pc == *debug_stop_) && !instruction_refill_pending()) ||
               (!suppress_instruction_breakpoints_ &&
                ((has_breakpoint_ && (cpu.pc == breakpoint_ ||
                                      std::binary_search(extra_breakpoints_.begin(),
                                                         extra_breakpoints_.end(), cpu.pc))) ||
                 (!conditional_breakpoints_.empty() && conditional_breakpoint_hit()) ||
                 (basic_binding_ && basic_breakpoint_hit()) ||
                 (python_ && python_->state.stopped && cpu.pc == python_->stop_pc)) &&
                !instruction_refill_pending());
    }
    // Tests can load synthetic code into guest RAM, never into the host ROM file.
  private:
    friend class SnapshotCodec;
    friend class Session;
    friend class SessionRuntime;
    friend class Sh3Storage;
    friend class Sh4Executor<Machine>;
    static std::pair<GiiiResearchBoard, MachineProfile>
    giii_research_model(std::span<const u8> image);
    static bool valid_giii_q(GiiiResearchBoard board, u8 value) noexcept {
        return board == GiiiResearchBoard::fx9860giii && (value & ~6u) == 0;
    }
    Machine(std::span<const u8> rom, bool strict, std::optional<NorProfile> nor, bool known_model,
            std::string_view profile_id);
    Machine(std::span<const u8> rom, bool strict, std::optional<NorProfile> nor, bool known_model,
            const MachineProfile& model);
    struct CacheLine {
        std::array<u8, 32> bytes{};
        u32 base = 0;
        u8 rank = 0;
        bool valid = false, dirty = false;
    };
    struct CacheBank {
        std::vector<CacheLine> lines;
        u32 sets = 0;
        unsigned size = 0;
        void configure(u32 count, unsigned length);
        CacheLine* find(u32 va, u32 pa, bool allocate);
        void touch(u32 va, CacheLine& line);
        void invalidate(u32 va, CacheLine& line);
    };
    CacheBank icache_, dcache_;
    u32 ccr_ = 0;
    BusTiming bus_{};
    BusStats bus_stats_{};
    bool issuing_ = false;
    u64 wait_cycles_ = 0;
    u64 bus_cost(u32 p, unsigned bytes) const;
    u64 dma_next_ = 0;
    unsigned dma_channel_ = 0;
    void transfer_bus(u32 p, unsigned bytes);
    bool cacheable(u32 va, u32 pa, bool instruction) const;
    void set_ccr(u32 value);
    CacheBank& cache_bank(bool instruction);
    void write_back(CacheBank& bank, CacheLine& line);
    CacheLine& fill(CacheBank& bank, u32 va, u32 p, bool allocate_only = false);
    u32 cached_read(u32 va, u32 p, unsigned width, bool instruction);
    bool copy_back_enabled(u32 va, u32 p) const;
    bool cached_write(u32 va, u32 p, unsigned width, u32 value);
    void cache_op(u8 operation, u32 va);
    bool cache_array(u32 a, unsigned n, u32& value, bool write);
    u32 data_read(u32 va, unsigned width, bool instruction);
    u32 sh3_ptel_ = 0;
    MemoryBus memory_;
    std::optional<TimedNor> timed_nor_;
    std::unique_ptr<SdController> sd_;
    std::unique_ptr<UsbController> usb_;
    std::unique_ptr<Scif> serial_;
    bool gpio_keys_ = false, audit_boot_ = false;
    u64 boot_fetches_ = 0;
    std::optional<u32> boot_outside_;
    void replace_sd(std::unique_ptr<SdController> next);
    void sync_usb_irq();
    void sync_serial_irq();
    u64 exam_led_until_ = 0;
    std::map<u32, u32> regs_;
    std::map<u32, u64> unknown_;
    std::map<u32, std::array<u64, 2>> shadow_mmio_; // read/write; not guest snapshot state
    bool strict_, dirty_ = true;
    u64 flash_change_count_ = 0;
    CpuPipeline pipeline_;
    u32 breakpoint_ = 0;
    bool has_breakpoint_ = false;
    std::vector<u32> extra_breakpoints_;
    std::optional<u32> debug_stop_;
    std::vector<ConditionalBreakpoint> conditional_breakpoints_;
    bool suppress_instruction_breakpoints_ = false;
    bool conditional_breakpoint_hit() const;
    struct PythonBinding {
        struct Name {
            std::string text, owner;
            PythonScope scope;
        };
        struct Invocation {
            u32 sp, context, function, code, start, fast, pool, globals, last_ip;
            std::vector<std::pair<u32, u32>> lines;
            std::map<u32, Name> locals;
            u32 stores = 0;
            std::size_t document = 0;
        };
        u32 dispatch = 0, stop_pc = 0, return_pc = 0, caller_sp = 0;
        std::size_t step_depth = 0;
        std::vector<Invocation> calls;
        std::map<u32, Name> cells;
        PythonDebugInspection state;
        bool attach = false;
    };
    friend struct SourceCondition;
    std::optional<PythonBinding> python_;
    void observe_python_execution();
    std::vector<PythonVariable> python_variables(std::vector<u32>* addresses = nullptr,
                                                 std::size_t depth = 0) const;
    struct BasicBinding {
        u32 pc, return_pc;
        std::size_t directory;
        // Zero when a validated native PRGM exit path is unavailable.
        u32 application_return, application_error;
    };
    std::optional<BasicBinding> basic_binding_;
    std::vector<BasicBreakpoint> basic_breakpoints_;
    BasicStep basic_step_ = BasicStep::resume;
    std::size_t basic_step_depth_ = 0;
    std::optional<u64> basic_skip_cycle_;
    struct BasicExecution {
        u32 caller_sp;
        std::string program;
        std::optional<BasicLocation> last;
        bool explicit_stop = false, awaiting_error = false;
    };
    std::optional<BasicExecution> basic_execution_;
    std::optional<BasicCompletion> basic_completion_;
    std::optional<u64> basic_completion_stop_;
    void observe_basic_execution();
    void finish_basic_execution(BasicEndReason reason, u32 return_code,
                                std::optional<u32> error_code = std::nullopt);
    bool basic_breakpoint_hit() const;
    std::optional<BasicLocation> basic_location() const;
    std::vector<BasicFrame> basic_frames(const BasicLocation& location) const;
    std::vector<DebugFreeze> freezes_;
    void apply_memory_freezes();
    void apply_debug_freezes();
    std::vector<Watchpoint> watchpoints_;
    std::optional<WatchpointHit> watch_hit_;
    bool trace_instructions_ = false, trace_ports_ = false;
    u64 trace_instructions_dropped_ = 0, trace_ports_dropped_ = 0;
    u64 trace_exceptions_dropped_ = 0;
    std::deque<ExceptionTrace> exception_trace_;
    void finish_instruction_trace(unsigned fetched, const std::optional<ExceptionTrace>& fault);
    std::deque<InstructionTrace> instruction_trace_;
    std::deque<PortTrace> port_trace_;
    std::optional<u32> trace_pc_;
    bool trace_calls_ = false;
    std::optional<u64> calls_paused_at_;
    u64 call_discontinuities_ = 0, call_dropped_ = 0;
    std::deque<DebugCallFrame> call_frames_;
    void push_call_frame(DebugCallFrame frame);
    void record_call_transition(u32 at, u32 sp, std::optional<u16> opcode, u64 exceptions);
    void record_instruction(u32 pc, u16 opcode);
    void record_port(u32 address, unsigned width, u32 value, bool write);
    struct WatchPort;
    void observe_access(u32 pc, u32 address, unsigned width, u32 value, WatchAccess access);
    std::vector<Interrupt> pending_;
    Sh4Mmu mmu_;
    std::array<u16, 6> keys_{};
    u32 key_ctrl_ = 0, key_mode_ = 0, key_ie_ = 0, key_flags_ = 0;
    u64 scan_next_ = 0, tap_next_ = 0, tap_release_ = 0;
    unsigned scan_left_ = 0;
    bool was_held_ = false;
    std::deque<u8> tap_queue_;
    u8 tap_active_ = 0;
    std::map<u8, u64> key_down_at_, key_release_at_;
    std::array<u16, 12> ipr_{};
    std::array<u8, 13> imr_{};
    u8 lcd_reg_ = 0, lcd_row_ = 0, lcd_col_ = 0, lcd_counter_ = 1;
    // T6K11 pages 16..19 and the flag row do not drive the 128x64 glass.
    std::array<u8, 64 * 4 + 20> lcd_extra_{};
    mutable std::array<u8, 1024> lcd_scanout_{};
    u8& lcd_cell();
    void advance_lcd();
    std::optional<Ml9801a> ml_lcd_; // Only the separate GIII research board.
    u32 free_counter_ = 0, rtc1_ = 0, rtc2_ = 9;
    u64 rtc_next_ = 0, timer_next_ = 0;
    // Anchor of the emulated oscillator phase and calendar. R64CNT keeps
    // running with START clear; RTCEN stops the oscillator itself.
    struct RtcClock {
        u64 origin = 0, phase = 0;
        std::array<u16, 7> calendar{0, 0, 0, 5, 1, 1, 0x2010};
    } rtc_clock_;
    bool rtc_configured_ = false;
    RtcClock rtc_at() const;
    u64 alarm_next_ = 0;
    void schedule_alarm();
    void advance_alarm();
    static void rtc_add_seconds(RtcClock&, u64 seconds);
    static bool rtc_valid_calendar(const RtcClock&);
    u32 rtc_read(u32 offset) const;
    void rtc_write(u32 offset, u32 value);
    void rtc_latch_periodic();
    struct TimerClock {
        // Rational model-cycle period. The RTC oscillator must not accumulate
        // the error from rounding a 32768-Hz tick to an integer cycle count.
        u64 cycles, ticks;
        u64 tick_at(u64 now) const;
        u64 cycle_at(u64 tick) const;
        bool operator==(const TimerClock&) const = default;
    };
    struct Timer {
        u32 reload = 0, counter = 0, control = 0;
        u64 origin = 0, deadline = 0;
        bool active = false, configured = false;
        u32 value(u64 now, TimerClock clock) const;
        void start(bool enabled, u64 now, TimerClock clock);
        void rebase(u32 count, u64 now, TimerClock clock);
        bool advance(u64 now, TimerClock clock, u32 flag);
    };
    std::array<Timer, 6> etmu_{};
    std::array<Timer, 3> tmu_{};
    TimerClock timer_clock(const Timer&, bool extended) const;
    // FRQCR configuration is staged until KICK. Keep the model's CPU pacing
    // fixed; the peripheral divider changes the virtual peripheral rate.
    u32 applied_frqcr_ = 0x0f011112;
    u64 nominal_peripheral_hz() const;
    void sync_serial_clock();
    bool tmu_clock_enabled() const;
    void write_clock_control(u32 address, u32 value);
    u32 timer_read(u32 addr);
    void timer_write(u32 addr, u32 value);
    void tick_timers();
    u64 next_timer_event() const;
    u64 delay_origin_ = 0;
    bool delay_running() const;
    TimerClock delay_clock() const;
    u64 delay_deadline() const;
    void advance_delay();
    u32 delay_read(u32 address);
    void delay_write(u32 address, u32 value);
    bool adc_clock_enabled() const;
    void write_adc_clock_gate(u32 value);
    void advance_adc();
    void begin_adc(u32 control);
    void complete_adc();
    std::array<u16, 4> analog_{};
    u16 adc_sample_ = 0;
    u8 adc_channel_ = 0;
    bool custom_adc_ = false;
    Battery battery_;
    u64 battery_start_ = 0, battery_elapsed_ = 0;
    u64 battery_age() const;
    bool adc_mode_ = false, adc_armed_ = false, adc_sw_ = false;
    u64 adc_idle_left_ = 0, adc_sw_done_ = 0;
    void stop_idle_adc();
    enum class Nor : std::uint8_t {
        idle,
        unlock1,
        unlock2,
        program,
        erase1,
        erase2,
        erase3,
        buffer_count,
        buffer_data,
        buffer_confirm,
        bypass,
        bypass_program,
        bypass_exit
    };
    Nor nor_ = Nor::idle;
    void finish_erase();
    u64 erase_end_ = 0;
    unsigned legacy_polls_ = 0, erase_toggle_ = 0, buffer_left_ = 0;
    u32 nor_sector_ = 0;
    struct FlashWord {
        u32 addr;
        unsigned bytes;
        u32 value;
    };
    std::vector<FlashWord> buffer_;
    u32 read_mmio(u32, unsigned);
    void write_mmio(u32, unsigned, u32);
    void update_sh3_wdt();
    bool simple_msc_memory(std::size_t count) const;
    u32 sh3_port_a() const;
    void update_sh3_key_irq();
    void service_sh3_sd_dma();
    void sync_sh3_dma_irq();
    void service_sh4a_dma();
    void sync_sh4a_dma_irq();
    std::optional<u32> read_sh3_boot_mmio(u32, unsigned);
    bool write_sh3_boot_mmio(u32, unsigned, u32);
    void flash_write(u32, unsigned, u32);
    void flash_program(u32, unsigned, u32);
    u32 flash_read(u32, unsigned, bool fetch = false);
    bool translation_enabled() const noexcept {
        return mmu_.enabled();
    }
    void record_mmu_fault(const MmuFault&);
    bool accept_irq();
    int irq_priority(u32, bool&) const;
    int best_irq();
    bool standby_wake_event(u32 event) const noexcept;
    void request_irq(u32, u32);
    void step_cpu();
    void sleep_cycles(u64 cycles);
    void tick();
    void sync_irq_source(u32 event, bool asserted);
    u64 next_event() const;
    u32 key_data(unsigned) const;
    void scan_keys();
    void drive_keys();
    unsigned rtc_events_per_two_seconds() const;
    u64 rtc_periodic_edge() const;
    u64 rtc_carry_edge() const;
    void load_tlb();
    bool instruction_refill_pending() const;
    u32 sh3_lookup(u32, bool, u32& replacement, u32* ptel = nullptr) const;
    u32 sh3_translate(u32, bool);
    u32 sh3_tlb_array_address(u32) const;
    void sh3_mmu_control(u32);
    u32 call_storage_os(u32 entry, u32 syscall, std::initializer_list<u32> args,
                        const std::function<bool()>& cancelled = {});
    u32 translate(u32, bool, bool instruction = false);
    u16 fetch(u32);
    u32 port_q_data() const;
    u32 reg(u32 addr, u32 fallback = 0) const;
};
} // namespace emu98
