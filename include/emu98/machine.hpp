#pragma once
#include "emu98/nor.hpp"
#include "emu98/profile.hpp"
#include <algorithm>
#include "emu98/sd.hpp"
#include "emu98/storage.hpp"
#include "emu98/usb.hpp"
#include <initializer_list>
#include <array>
#include <memory>
#include <optional>
#include <cstdint>
#include <deque>
#include <map>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace emu98 {
using u8 = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;
using u64 = std::uint64_t;
inline constexpr u32 T = 1, S = 2, Q = 0x100, M = 0x200, BL = 0x10000000, RB = 0x20000000,
                     MD = 0x40000000, IMASK = 0xf0;
struct CpuState {
    std::array<u32, 16> r{};
    std::array<u32, 8> bank{};
    u32 pc = 0xa0000000, sr = MD | RB | BL | IMASK, pr = 0, gbr = 0, vbr = 0, ssr = 0, spc = 0,
        sgr = 0, dbr = 0, mach = 0, macl = 0, fpul = 0, fpscr = 0;
    u64 cycles = 0, idle = 0, interrupts = 0, exceptions = 0, illegal = 0;
    u32 last_exception = 0;
    bool sleeping = false, reservation = false;
};
struct Fault : std::runtime_error {
    using runtime_error::runtime_error;
};
struct MmuFault {
    u32 va, code, vector;
};
struct Interrupt {
    u32 event, level;
};
struct TlbEntry {
    u32 vpn = 0, asid = 0, data = 0, ptea = 0;
};
class Machine {
  public:
    explicit Machine(std::span<const u8> rom, bool strict_mmio = false,
                     std::optional<NorProfile> nor = std::nullopt,
                     std::string_view profile_id = gii_sh4a.id);
    // Explicit recovery entry for an image with the known intact Bootcode but
    // a potentially corrupt OS. Does not alter the image or bypass guest boot.
    static std::unique_ptr<Machine> open_recovery(std::span<const u8> image,
                                                  bool strict_mmio = false, NorProfile nor = {});
    std::unique_ptr<Machine> cold_restart(std::optional<CutOutcome> cut = std::nullopt);
    std::optional<NorStatus> nor_status() const;
    void attach_sd(std::span<const u8> image);
    static std::vector<u8> stage_files(std::span<const u8> image,
                                       std::span<const StorageFile> files, NorProfile nor = {},
                                       std::size_t max_g1a_size = 128 * 1024);
    const SdController* sd() const {
        return sd_.get();
    }
    void enable_usb();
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
    const UsbController* usb() const {
        return usb_.get();
    }
    Machine(const Machine&) = delete;
    Machine& operator=(const Machine&) = delete;
    const MachineProfile profile;
    CpuState cpu;
    std::array<u8, 1024> lcd{};
    u64 lcd_writes = 0, lcd_generation = 0;
    // All state is per-instance; callers serialize access on a single machine.
    void run(u64 cycles);
    void step();
    void key(std::string_view name, std::string_view action = "tap");
    void key_matrix(unsigned row, unsigned col, bool down);
    u32 read(u32 addr, unsigned bytes);
    void write(u32 addr, unsigned bytes, u32 value);
    u32 peek(u32 addr, unsigned bytes) const; // side-effect-free array reads only
    std::span<const u8> flash_image() const {
        return flash_;
    }
    const std::map<u32, u64>& unknown_mmio() const {
        return unknown_;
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
    bool strict_mmio() const noexcept {
        return strict_;
    }
    bool at_breakpoint() const {
        return has_breakpoint_ &&
               (cpu.pc == breakpoint_ ||
                std::binary_search(extra_breakpoints_.begin(), extra_breakpoints_.end(), cpu.pc));
    }
    // Tests can load synthetic code into guest RAM, never into the host ROM file.
  private:
    friend class SnapshotCodec;
    Machine(std::span<const u8> rom, bool strict, std::optional<NorProfile> nor, bool known_model,
            std::string_view profile_id);
    std::vector<u8> flash_, ram_, ilram_, ocram_, xyram_;
    std::optional<TimedNor> timed_nor_;
    std::unique_ptr<SdController> sd_;
    std::unique_ptr<UsbController> usb_;
    bool gpio_keys_ = false, audit_boot_ = false;
    u64 boot_fetches_ = 0;
    std::optional<u32> boot_outside_;
    void sync_usb_irq();
    std::map<u32, u32> regs_;
    std::map<u32, u64> unknown_;
    bool strict_, in_slot_ = false, slot_exception_ = false, dirty_ = true;
    u32 slot_pc_ = 0, breakpoint_ = 0;
    bool has_breakpoint_ = false;
    std::vector<u32> extra_breakpoints_;
    std::vector<Interrupt> pending_;
    std::array<TlbEntry, 64> tlb_{};
    unsigned last_tlb_ = 0;
    bool mmu_at_ = false;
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
    u32 free_counter_ = 0, rtc1_ = 0, rtc2_ = 0;
    u64 rtc_next_ = 0, timer_next_ = 0;
    struct Timer {
        u32 reload = 0, counter = 0, control = 0;
        u64 origin = 0, deadline = 0;
        bool active = false, configured = false;
        u32 value(u64 now, u64 divisor) const;
        void start(bool enabled, u64 now, u64 divisor);
        void rebase(u32 count, u64 now, u64 divisor);
        bool advance(u64 now, u64 divisor, u32 flag);
    };
    std::array<Timer, 6> etmu_{};
    std::array<Timer, 3> tmu_{};
    u64 timer_divisor(const Timer&, bool extended) const;
    u32 timer_read(u32 addr);
    void timer_write(u32 addr, u32 value);
    void tick_timers();
    u64 next_timer_event() const;
    bool adc_mode_ = false, adc_armed_ = false, adc_sw_ = false;
    u64 adc_done_ = 0, adc_sw_done_ = 0;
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
        buffer_confirm
    };
    Nor nor_ = Nor::idle;
    unsigned erase_reads_ = 0, erase_toggle_ = 0, buffer_left_ = 0;
    u32 erase_sector_ = 0;
    struct FlashWord {
        u32 addr;
        unsigned bytes;
        u32 value;
    };
    std::vector<FlashWord> buffer_;
    u32 read_mmio(u32, unsigned);
    void write_mmio(u32, unsigned, u32);
    void flash_write(u32, unsigned, u32);
    void flash_program(u32, unsigned, u32);
    u32 flash_read(u32, unsigned, bool fetch = false);
    void execute(u16);
    void branch(u32);
    void exception(u32, u32, u32 = 0x100);
    void illegal(u16);
    void set_t(bool on) {
        cpu.sr = (cpu.sr & ~T) | u32(on);
    }
    bool accept_irq();
    int irq_priority(u32, bool&) const;
    int best_irq();
    void request_irq(u32, u32);
    void tick();
    u64 next_event() const;
    u32 key_data(unsigned) const;
    void scan_keys();
    void drive_keys();
    u64 rtc_period() const;
    void load_tlb();
    u32 translate(u32, bool);
    u16 fetch(u32);
    u32 reg(u32 addr, u32 fallback = 0) const;
    u32 call_storage_os(u32 syscall, std::initializer_list<u32> args);
};
} // namespace emu98
