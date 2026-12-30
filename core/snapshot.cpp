#include "emu98/snapshot.hpp"

#include <algorithm>
#include <limits>
#include <type_traits>

namespace emu98 {
namespace {
constexpr std::array<u8, 8> magic{'E', '9', '8', 'S', 'T', 'A', 'T', 'E'};
constexpr u32 legacy_version = 2, peripheral_version = 3, serial_version = 4,
              writable_sd_version = 5, sized_sd_version = 6, exam_led_version = 7,
              sparse_sd_version = 8, file_sd_version = 9, rtc_version = 10,
              legacy_clock_version = 11, clock_version = 12, nor_buffer_version = 13,
              giii_lcd_version = 14, giii_q_version = 15, hardware_version = 16,
              battery_version = 17, sd_status_version = 18, lcd_pages_version = 19;
constexpr u32 page_size = 4096;
constexpr std::size_t digest_size = 64;
constexpr std::size_t header_size = magic.size() + 8 + digest_size;
static_assert(sizeof(unsigned) == 4);

void require(bool ok, const char* message) {
    if (!ok)
        throw Fault(message);
}

class Writer {
  public:
    static constexpr bool reading = false;
    std::vector<u8> data;

    template <class T> void scalar(const T& value) {
        if constexpr (std::is_enum_v<T>) {
            scalar(static_cast<std::underlying_type_t<T>>(value));
        } else if constexpr (std::is_same_v<T, bool>) {
            data.push_back(value ? u8{1} : u8{0});
        } else {
            static_assert(std::is_unsigned_v<T> && sizeof(T) <= 8);
            for (std::size_t i = 0; i < sizeof(T); ++i)
                data.push_back(u8(u64(value) >> (8 * i)));
        }
    }

    template <class... T> void operator()(const T&... values) {
        (scalar(values), ...);
    }

    void bytes(std::span<const u8> values) {
        data.insert(data.end(), values.begin(), values.end());
    }

    void text(std::string_view value, u32 maximum) {
        require(value.size() <= maximum, "Snapshot string too long");
        scalar(u32(value.size()));
        bytes({reinterpret_cast<const u8*>(value.data()), value.size()});
    }

    void count(std::size_t size, u32 maximum) {
        require(size <= maximum, "Snapshot collection exceeds limit");
        scalar(u32(size));
    }
};

class Reader {
  public:
    static constexpr bool reading = true;
    explicit Reader(std::span<const u8> bytes) : remaining_(bytes) {}

    std::span<const u8> take(std::size_t size) {
        require(size <= remaining_.size(), "Truncated snapshot");
        const auto result = remaining_.first(size);
        remaining_ = remaining_.subspan(size);
        return result;
    }

    template <class T> void scalar(T& value) {
        if constexpr (std::is_enum_v<T>) {
            std::underlying_type_t<T> raw{};
            scalar(raw);
            value = static_cast<T>(raw);
        } else if constexpr (std::is_same_v<T, bool>) {
            const auto raw = take(1).front();
            require(raw <= 1, "Invalid snapshot boolean");
            value = raw != 0;
        } else {
            static_assert(std::is_unsigned_v<T> && sizeof(T) <= 8);
            u64 result = 0;
            const auto raw = take(sizeof(T));
            for (std::size_t i = 0; i < raw.size(); ++i)
                result |= u64(raw[i]) << (8 * i);
            value = static_cast<T>(result);
        }
    }

    template <class... T> void operator()(T&... values) {
        (scalar(values), ...);
    }

    void bytes(std::span<u8> values) {
        const auto input = take(values.size());
        std::copy(input.begin(), input.end(), values.begin());
    }

    std::string text(u32 maximum) {
        const auto raw = take(count(maximum));
        return {reinterpret_cast<const char*>(raw.data()), raw.size()};
    }

    u32 count(u32 maximum) {
        u32 size{};
        scalar(size);
        require(size <= maximum, "Snapshot collection exceeds limit");
        return size;
    }

    bool empty() const {
        return remaining_.empty();
    }

  private:
    std::span<const u8> remaining_;
};

template <class Archive, class Values> void array(Archive& a, Values& values) {
    for (auto& value : values)
        a(value);
}

template <class Archive, class Values, class Fn>
void sequence(Archive& a, Values& values, u32 maximum, Fn transfer) {
    if constexpr (Archive::reading)
        values.resize(a.count(maximum));
    else
        a.count(values.size(), maximum);
    for (auto& value : values)
        transfer(a, value);
}

template <class Archive, class Values> void sequence(Archive& a, Values& values, u32 maximum) {
    sequence(a, values, maximum, [](auto& ar, auto& value) { ar(value); });
}

template <class Archive, class Map> void map(Archive& a, Map& values, u32 maximum) {
    if constexpr (Archive::reading) {
        values.clear();
        const auto count = a.count(maximum);
        for (u32 i = 0; i < count; ++i) {
            typename Map::key_type key{};
            typename Map::mapped_type value{};
            a(key, value);
            require(values.emplace(key, value).second, "Duplicate snapshot map key");
        }
    } else {
        a.count(values.size(), maximum);
        for (const auto& [key, value] : values)
            a(key, value);
    }
}

template <class Archive, class Optional, class Fn>
void optional(Archive& a, Optional& value, Fn transfer) {
    bool present = value.has_value();
    a(present);
    if constexpr (Archive::reading) {
        if (present)
            value.emplace();
        else
            value.reset();
    }
    if (present)
        transfer(a, *value);
}

bool valid_key(u8 value) {
    return (value & 15u) < 8 && (value >> 4) < 12;
}

void save_delta(Writer& a, std::span<const u8> baseline, std::span<const u8> flash) {
    const auto pages = u32(baseline.size() / page_size);
    std::vector<u32> changed;
    changed.reserve(pages);
    for (u32 i = 0; i < pages; ++i) {
        const auto base = baseline.subspan(i * page_size, page_size);
        const auto current = flash.subspan(i * page_size, page_size);
        if (!std::equal(base.begin(), base.end(), current.begin()))
            changed.push_back(i);
    }
    a.count(changed.size(), pages);
    for (u32 i : changed) {
        a(i);
        a.bytes(flash.subspan(i * page_size, page_size));
    }
}

void load_delta(Reader& a, std::span<u8> flash) {
    const auto pages = u32(flash.size() / page_size);
    const auto count = a.count(pages);
    u32 previous = 0;
    for (u32 i = 0; i < count; ++i) {
        u32 index{};
        a(index);
        require(index < pages && (i == 0 || index > previous), "Invalid snapshot flash page");
        a.bytes(flash.subspan(index * page_size, page_size));
        previous = index;
    }
}

std::string text64(std::span<const u8> bytes) {
    return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
}
} // namespace

template <class Archive, class Profile>
void SnapshotCodec::transfer_profile(Archive& a, Profile& p) {
    a(p.program_cycles, p.erase_cycles);
    optional(a, p.identification, [](auto& ar, auto& id) {
        if constexpr (Archive::reading)
            id.source = ar.text(512);
        else
            ar.text(id.source, 512);
        sequence(ar, id.cfi, 1024);
        map(ar, id.autoselect, 256);
        sequence(ar, id.protected_sectors, 1024);
    });
}

template <class Archive, class Nor> void SnapshotCodec::transfer_nor(Archive& a, Nor& n) {
    a(n.phase_, n.mode_, n.toggle_, n.programs_, n.erases_, n.rejected_);
    optional(a, n.op_,
             [](auto& ar, auto& op) { ar(op.erase, op.address, op.size, op.value, op.end); });
}

template <class Archive, class Controller>
void SnapshotCodec::transfer_usb(Archive& a, Controller& u) {
    array(a, u.regs_);
    a(u.attached_, u.active_, u.control_complete_, u.flags_, u.state_, u.stage_, u.speed_,
      u.config_, u.control_bytes_);
    for (auto& pipe : u.pipes_) {
        a(pipe.cfg, pipe.buf, pipe.maxp, pipe.peri, pipe.ctr, pipe.valid);
        sequence(a, pipe.tx, 2048);
        sequence(a, pipe.rx, 2047);
    }
}

template <class Archive, class Controller>
void SnapshotCodec::transfer_sd(Archive& a, Controller& s, bool wide) {
    array(a, s.regs_);
    array(a, s.response_);
    a(s.source_);
    if (wide) {
        a(s.fifo_offset_);
    } else {
        u32 offset = u32(s.fifo_offset_);
        a(offset);
        if constexpr (Archive::reading)
            s.fifo_offset_ = offset;
    }
    a(s.fifo_size_, s.pos_, s.block_size_, s.info1_, s.info2_, s.app_, s.ready_, s.selected_,
      s.sectors_read_);
    sequence(a, s.trace_, 1024, [](auto& ar, auto& cmd) { ar(cmd.word, cmd.arg, cmd.app); });
}

void SnapshotCodec::validate_devices(const Machine& m) {
    if (m.usb_) {
        const auto& u = *m.usb_;
        require((u.state_ == 0 || u.state_ == 0x10 || u.state_ == 0x20 || u.state_ == 0x30) &&
                    (u.stage_ <= 3 || u.stage_ == 5) && (u.speed_ == 0 || u.speed_ == 2) &&
                    u.config_ <= 255 && (!u.active_ || u.attached_) && (u.flags_ & ~0x9808u) == 0,
                "Invalid USB controller state");
        for (const auto& pipe : u.pipes_)
            require((pipe.ctr & ~0x43u) == 0 && pipe.tx.size() <= 2048 && pipe.rx.size() <= 2047,
                    "Invalid USB pipe state");
        if (u.byte_controller_) {
            // Fixed endpoints have smaller buffers than the common pipe model.
            const auto& p = u.pipes_;
            require(p[0].tx.size() <= 8 && p[0].rx.size() <= 8 && p[5].rx.size() <= 8 &&
                        p[3].tx.size() <= 64 && p[6].tx.size() <= 64 && p[8].tx.size() <= 8 &&
                        p[4].rx.size() <= p[4].buf && p[4].buf <= 64 &&
                        p[7].rx.size() <= p[7].buf && p[7].buf <= 64 &&
                        (!p[6].valid || p[3].valid) && (!p[7].valid || p[4].valid),
                    "Invalid byte USB FIFO state");
        }
    }
    if (m.sd_) {
        const auto& s = *m.sd_;
        require(!s.writable_ || s.file_ || s.sparse_ ||
                    SdController::supported_size(s.image_.size()),
                "Invalid writable SD image");
        require(s.writable_ || (!s.modified_ && !s.sectors_written_), "Invalid read-only SD state");
        require(s.trace_.size() <= 1024 && s.written_blocks_ <= 128 &&
                    s.written_blocks_ <= s.sectors_written_ &&
                    (s.block_size_ == 4 || s.block_size_ == 8 || s.block_size_ == 64 ||
                     s.block_size_ == 512),
                "Invalid SD controller state");
        switch (s.source_) {
        case SdController::TransferSource::none:
            require(s.fifo_offset_ == 0 && s.fifo_size_ == 0 && s.pos_ == 0,
                    "Invalid empty SD transfer");
            break;
        case SdController::TransferSource::scr:
        case SdController::TransferSource::status:
        case SdController::TransferSource::written: {
            using Source = SdController::TransferSource;
            const auto size = s.source_ == Source::status    ? 64u
                              : s.source_ == Source::written ? 4u
                                                             : 8u;
            require(s.present() && s.fifo_offset_ == 0 && s.fifo_size_ == size &&
                        s.block_size_ == size && s.pos_ < size && (s.pos_ & 1u) == 0,
                    "Invalid SD metadata transfer");
            break;
        }
        case SdController::TransferSource::media_write:
            require(s.writable_ && s.written_blocks_ == s.pos_ / 512,
                    "Invalid writable SD transfer");
            [[fallthrough]];
        case SdController::TransferSource::media:
            require(s.block_size_ == 512 && s.fifo_offset_ % 512 == 0 && s.fifo_size_ != 0 &&
                        s.fifo_size_ % 512 == 0 && s.fifo_size_ <= 128 * 512 &&
                        s.fifo_offset_ <= s.capacity() &&
                        s.fifo_size_ <= s.capacity() - s.fifo_offset_ && s.pos_ < s.fifo_size_ &&
                        (s.pos_ & 1u) == 0,
                    "Invalid SD media transfer");
            break;
        default:
            throw Fault("Invalid SD transfer source");
        }
    }
}

template <class Archive, class Model> void SnapshotCodec::transfer(Archive& a, Model& m) {
    auto& c = m.cpu;
    array(a, c.r);
    array(a, c.bank);
    a(c.pc, c.sr, c.pr, c.gbr, c.vbr, c.ssr, c.spc, c.sgr, c.dbr, c.mach, c.macl, c.legacy_fpul,
      c.dsr, c.cycles, c.idle, c.interrupts, c.exceptions, c.illegal, c.last_exception, c.sleeping,
      c.reservation);
    a.bytes(m.memory_.ram_);
    a.bytes(m.memory_.ilram_);
    a.bytes(m.memory_.ocram_);
    a.bytes(m.memory_.xyram_);
    a.bytes(m.lcd);
    a(m.lcd_writes, m.lcd_generation, m.gpio_keys_, m.audit_boot_, m.boot_fetches_);
    optional(a, m.boot_outside_, [](auto& ar, auto& value) { ar(value); });
    map(a, m.regs_, 65536);
    map(a, m.unknown_, 65536);
    a(m.strict_, m.pipeline_.in_slot, m.pipeline_.slot_exception, m.dirty_, m.pipeline_.slot_pc,
      m.breakpoint_, m.has_breakpoint_);
    sequence(a, m.pending_, 4096, [](auto& ar, auto& p) { ar(p.event, p.level); });
    for (auto& t : m.mmu_.entries_)
        a(t.vpn, t.asid, t.data, t.ptea);
    a(m.mmu_.last_, m.mmu_.enabled_);
    if constexpr (Archive::reading)
        m.mmu_.hits_ = {};
    array(a, m.keys_);
    a(m.key_ctrl_, m.key_mode_, m.key_ie_, m.key_flags_, m.scan_next_, m.tap_next_, m.tap_release_,
      m.scan_left_, m.was_held_, m.tap_active_);
    sequence(a, m.tap_queue_, 65536);
    map(a, m.key_down_at_, 256);
    map(a, m.key_release_at_, 256);
    array(a, m.ipr_);
    a.bytes(m.imr_);
    a(m.lcd_reg_, m.lcd_row_, m.lcd_col_, m.lcd_counter_, m.free_counter_, m.rtc1_, m.rtc2_,
      m.rtc_next_, m.timer_next_);
    auto timer = [&](auto& t) {
        a(t.reload, t.counter, t.control, t.origin, t.deadline, t.active, t.configured);
    };
    for (auto& t : m.etmu_)
        timer(t);
    for (auto& t : m.tmu_)
        timer(t);
    // Preserve the v16 wire format: absolute CPU deadline when clocked,
    // remaining ticks when gated. Decode after reading the extensions.
    u64 idle_time = m.adc_idle_left_;
    if constexpr (!Archive::reading) {
        if (m.adc_armed_ && m.adc_clock_enabled()) {
            require(idle_time <= std::numeric_limits<u64>::max() - c.cycles, "ADC time overflow");
            idle_time += c.cycles;
        }
    }
    a(m.adc_mode_, m.adc_armed_, m.adc_sw_, idle_time, m.adc_sw_done_, m.nor_, m.legacy_polls_,
      m.erase_toggle_, m.buffer_left_, m.nor_sector_);
    if constexpr (Archive::reading)
        m.adc_idle_left_ = idle_time;
    sequence(a, m.buffer_, 65536, [](auto& ar, auto& w) { ar(w.addr, w.bytes, w.value); });
    if (m.timed_nor_)
        transfer_nor(a, *m.timed_nor_);
}

template <class Archive, class Controller>
void SnapshotCodec::transfer_scif(Archive& a, Controller& s, u64 now) {
    a(s.mode_, s.control_, s.status_, s.read_flags_, s.fifo_control_, s.line_status_, s.rate_);
    if constexpr (Archive::reading)
        a(s.tx_deadline_, s.idle_deadline_);
    else
        a(s.snapshot_deadline(s.tx_deadline_, now), s.snapshot_deadline(s.idle_deadline_, now));
    sequence(a, s.rx_, u32(s.capacity()));
    sequence(a, s.tx_, u32(s.capacity()));
}

void SnapshotCodec::validate(const Machine& m) {
    validate_devices(m);
    if (m.ml_lcd_) {
        const auto& display = *m.ml_lcd_;
        require(m.profile.id == giii_sh4a_research.id && m.timed_nor_.has_value() && m.strict_,
                "Invalid GIII research hardware state");
        for (unsigned row = 0; row < Ml9801a::visible_rows; ++row)
            for (unsigned col = 0; col < Ml9801a::visible_columns; ++col)
                require(m.lcd[row * Ml9801a::visible_columns + col] ==
                            display.ram_[row * Ml9801a::columns + Ml9801a::first_visible + col],
                        "Inconsistent ML9801A visible window");
    }
    const auto valid_timer = [&](const Machine::Timer& timer, bool ext) {
        if (!timer.active)
            return true;
        const auto clock = m.timer_clock(timer, ext);
        return timer.origin <= m.cpu.cycles && timer.deadline > timer.origin &&
               timer.deadline ==
                   clock.cycle_at(clock.tick_at(timer.origin) + u64(timer.counter) + 1);
    };
    require(std::ranges::all_of(m.tmu_, [&](const auto& t) { return valid_timer(t, false); }) &&
                std::ranges::all_of(m.etmu_, [&](const auto& t) { return valid_timer(t, true); }) &&
                (m.tmu_clock_enabled() ||
                 std::ranges::none_of(m.tmu_, [](const auto& t) { return t.active; })),
            "Invalid timer clock state");
    require(m.rtc_clock_.origin <= m.cpu.cycles && m.rtc_clock_.phase < 2 * m.profile.model_ips &&
                Machine::rtc_valid_calendar(m.rtc_clock_),
            "Invalid RTC calendar or oscillator phase");
    const auto& s = *m.serial_;
    const auto deadline_valid = [&](u64 deadline) {
        const auto current = s.snapshot_deadline(deadline, m.cpu.cycles);
        const u64 maximum_frame =
            (s.ips_ * 32 * 64 * 256 * 12 + s.peripheral_hz_ - 1) / s.peripheral_hz_;
        // An older snapshot can have a pending frame at the former fixed rate.
        const auto limit = std::max<u64>(4'000'000'000ull, 4 * maximum_frame);
        return current == Scif::never ||
               (current >= m.cpu.cycles && current - m.cpu.cycles <= limit);
    };
    require(!(s.mode_ & ~0x7bu) && !(s.control_ & ~s.valid_control()) &&
                !(s.status_ & ~s.valid_status()) && !(s.read_flags_ & ~s.valid_status()) &&
                !(s.fifo_control_ & ~0x7f7u) && !(s.line_status_ & ~1u) &&
                s.rx_.size() <= s.capacity() && s.tx_.size() <= s.capacity() &&
                deadline_valid(s.tx_deadline_) && deadline_valid(s.idle_deadline_) &&
                (s.tx_deadline_ != Scif::never) == (s.transmitting() && !s.tx_.empty()) &&
                (s.idle_deadline_ == Scif::never || (s.receiving() && !s.rx_.empty())),
            "Invalid snapshot SCIF state");
    require((!m.has_breakpoint_ || !(m.breakpoint_ & 1u)) &&
                (m.has_breakpoint_ || m.extra_breakpoints_.empty()) &&
                m.extra_breakpoints_.size() <= 255 &&
                std::ranges::is_sorted(m.extra_breakpoints_) &&
                std::adjacent_find(m.extra_breakpoints_.begin(), m.extra_breakpoints_.end()) ==
                    m.extra_breakpoints_.end() &&
                std::ranges::none_of(
                    m.extra_breakpoints_,
                    [&](u32 address) { return (address & 1u) || address == m.breakpoint_; }),
            "Invalid snapshot breakpoint set");
    require(!m.pipeline_.in_slot && !m.pipeline_.slot_exception,
            "Snapshot requires a complete instruction boundary");
    require(m.mmu_.last_ < m.mmu_.entries_.size() && m.lcd_counter_ <= 3 && m.scan_left_ <= 2 &&
                m.cpu.idle <= m.cpu.cycles && m.cpu.cycles < std::numeric_limits<u64>::max() / 2,
            "Invalid snapshot CPU or controller state");
    if (m.profile.architecture == CpuArchitecture::sh3) {
        require(m.mmu_.enabled() == bool(m.reg(0xffffffe0) & 1u),
                "Invalid SH3 snapshot MMU enable state");
        for (const auto& [address, value] : m.regs_) {
            const auto bank = address & 0xff000000u;
            if (bank == 0xf2000000u || bank == 0xf3000000u)
                require(!(address & 0x00fe0cffu) &&
                            !(value & ~(bank == 0xf2000000u ? 0xfffe0dffu : 0x1ffffc7eu)),
                        "Invalid SH3 snapshot TLB array");
        }
    }
    require(u8(m.nor_) <= u8(Machine::Nor::bypass_exit) && m.buffer_left_ <= 65536 &&
                m.legacy_polls_ <= 4 &&
                (!m.legacy_polls_ || m.nor_sector_ < m.memory_.flash_.size()) &&
                (m.nor_ != Machine::Nor::buffer_data || m.buffer_left_ != 0),
            "Invalid compatibility NOR state");
    for (const auto& w : m.buffer_)
        require(w.bytes == 1 || w.bytes == 2 || w.bytes == 4, "Invalid snapshot NOR write width");
    for (const auto& p : m.pending_)
        require(p.level <= 15, "Invalid snapshot interrupt level");
    require(valid_key(m.tap_active_) &&
                std::all_of(m.tap_queue_.begin(), m.tap_queue_.end(), valid_key),
            "Invalid snapshot key queue");
    for (const auto& [key, time] : m.key_down_at_)
        require(valid_key(key) && time <= m.cpu.cycles, "Invalid snapshot held key");
    for (const auto& [key, time] : m.key_release_at_)
        require(valid_key(key) && time < std::numeric_limits<u64>::max() / 2,
                "Invalid snapshot release event");
    require(!m.exam_led_until_ || (m.board != BoardVariant::generic_gii &&
                                   m.exam_led_until_ <= m.cpu.cycles + m.profile.model_ips / 10),
            "Invalid exam LED pulse deadline");
    if (!m.timed_nor_)
        return;
    const auto& n = *m.timed_nor_;
    require(u8(n.phase_) <= u8(TimedNor::Phase::buffer_confirm) &&
                u8(n.mode_) <= u8(TimedNor::Mode::autoselect),
            "Invalid timed NOR state");
    require(n.mode_ == TimedNor::Mode::array || n.profile_.identification.has_value(),
            "NOR query state requires identification");
    const bool buffered = n.buffer_loading() || !n.buffer_words_.empty();
    if (buffered) {
        const auto bytes = n.buffer_bytes();
        require(bytes != 0 && n.mode_ == TimedNor::Mode::array &&
                    n.buffer_sector_ < m.memory_.flash_.size() &&
                    n.sector(n.buffer_sector_).first == n.buffer_sector_ &&
                    !n.protected_at(n.buffer_sector_) &&
                    u64(n.buffer_words_.size()) + n.buffer_remaining_ <= bytes / 2,
                "Invalid pending NOR buffer");
        require(
            (n.phase_ == TimedNor::Phase::buffer_count && !n.op_ && n.buffer_remaining_ == 0 &&
             n.buffer_words_.empty()) ||
                (n.phase_ == TimedNor::Phase::buffer_load && !n.op_ && n.buffer_remaining_ > 0) ||
                (n.phase_ == TimedNor::Phase::buffer_confirm && !n.op_ &&
                 n.buffer_remaining_ == 0 && !n.buffer_words_.empty()) ||
                (n.phase_ == TimedNor::Phase::idle && n.op_ && !n.op_->erase &&
                 n.buffer_remaining_ == 0 && !n.buffer_words_.empty()),
            "Invalid NOR buffer phase");
        std::vector<u32> seen;
        for (const auto& word : n.buffer_words_) {
            require(!(word.address & 1u) && u64(word.address) + 2 <= m.memory_.flash_.size() &&
                        n.sector(word.address).first == n.buffer_sector_ &&
                        word.address / bytes == n.buffer_words_.front().address / bytes &&
                        std::ranges::find(seen, word.address) == seen.end(),
                    "Invalid NOR buffer address");
            if (n.op_)
                require((((u32(m.memory_.flash_[word.address]) << 8) |
                          m.memory_.flash_[word.address + 1]) &
                         word.value) == word.value,
                        "Invalid pending NOR buffer value");
            seen.push_back(word.address);
        }
        if (n.op_)
            require(n.op_->address == n.buffer_words_.back().address &&
                        n.op_->value == n.buffer_words_.back().value,
                    "Invalid NOR buffer polling word");
    } else {
        require(n.buffer_sector_ == 0 && n.buffer_remaining_ == 0, "Unexpected NOR buffer fields");
    }
    if (n.op_) {
        const auto& op = *n.op_;
        require(
            (n.phase_ == TimedNor::Phase::idle ||
             (n.phase_ == TimedNor::Phase::bypass && !op.erase)) &&
                n.mode_ == TimedNor::Mode::array && op.size != 0 &&
                u64(op.address) + op.size <= m.memory_.flash_.size() && op.end >= m.cpu.cycles &&
                op.end - m.cpu.cycles <=
                    (op.erase
                         ? n.profile_.erase_time(op.size)
                         : n.profile_.write_time(std::max<std::size_t>(1, n.buffer_words_.size()))),
            "Invalid pending NOR operation");
        const auto [base, size] = n.sector(op.address);
        require(!n.protected_at(base), "Snapshot operation targets a protected sector");
        if (op.erase)
            require(op.address == base && op.size == size, "Invalid pending NOR erase geometry");
        else
            require(
                op.size == 2 && !(op.address & 1) && op.value <= 0xffff &&
                    (((u32(m.memory_.flash_[op.address]) << 8) | m.memory_.flash_[op.address + 1]) &
                     op.value) == op.value,
                "Invalid pending NOR program geometry or value");
    }
}

std::vector<u8> SnapshotCodec::save(const Machine& m, std::span<const u8> baseline) {
    require(baseline.size() == m.profile.flash_bytes, "Wrong snapshot flash baseline size");
    std::optional<Machine::GiiiResearchBoard> research_board;
    const auto port_q = m.profile.port_q_inputs;
    bool calibrated = false;
    if (m.ml_lcd_) {
        const auto [board, expected] = Machine::giii_research_model(baseline);
        calibrated = port_q != expected.port_q_inputs;
        require((!calibrated || Machine::valid_giii_q(board, port_q)) &&
                    m.profile.model_ips == expected.model_ips && m.timed_nor_.has_value(),
                "GIII snapshot requires its matching research board and timed NOR");
        research_board = board;
    }
    validate(m);
    Writer payload;
    payload.data.reserve(10 * 1024 * 1024);
    payload.text(m.profile.id, 128);
    payload.text(sha256(baseline), digest_size);
    payload(m.timed_nor_.has_value());
    const u32 gl_hz = m.timed_nor_ ? m.timed_nor_->profile().gl064s_hz : 0;
    const bool hardware = m.erase_end_ || !m.bus_.coherent_p1_ram || gl_hz != 0 || m.custom_adc_ ||
                          m.adc_sw_ || m.adc_armed_ || m.icache_.sets || m.dcache_.sets ||
                          m.bus_.bus_hz || m.wait_cycles_ || m.alarm_next_ ||
                          m.cpu.dsp != DspState{} ||
                          std::ranges::any_of(m.mmu_.instruction_, [](auto i) { return i != 64; });
    if (hardware)
        payload(gl_hz);
    if (m.timed_nor_)
        transfer_profile(payload, m.timed_nor_->profile());
    save_delta(payload, baseline, m.memory_.flash_);
    transfer(payload, m);
    if (hardware) {
        payload(m.cpu.dsp.mod, m.cpu.dsp.rs, m.cpu.dsp.re);
        array(payload, m.cpu.dsp.reg);
        payload(m.alarm_next_);
        payload(m.custom_adc_, m.adc_channel_, m.adc_sample_);
        array(payload, m.analog_);
        payload(m.erase_end_, m.bus_.coherent_p1_ram, m.dma_next_, m.dma_channel_);
        array(payload, m.mmu_.instruction_);
        payload(m.bus_.bus_hz, m.bus_.ram_first, m.bus_.ram_next, m.bus_.itlb_refill,
                m.wait_cycles_);
        for (const auto* bank : {&m.icache_, &m.dcache_}) {
            payload(bank->sets);
            for (const auto& line : bank->lines) {
                payload(line.base, line.rank, line.valid, line.dirty);
                payload.bytes(std::span(line.bytes).first(bank->size));
            }
        }
    }
    sequence(payload, m.extra_breakpoints_, 255);
    const bool serial = m.serial_->has_guest_state();
    const bool writable_sd = m.sd_ && m.sd_->writable();
    const bool sparse = m.sd_ && m.sd_->sparse_image();
    const bool file = m.sd_ && m.sd_->file_backed();
    const bool sized_sd = writable_sd && m.sd_->capacity() != SdController::image_size;
    const bool peripherals = m.usb_ || m.sd_ || serial;
    const u32 base_schema =
        writable_sd
            ? (sized_sd ? sized_sd_version : writable_sd_version)
            : (serial ? serial_version : (peripherals ? peripheral_version : legacy_version));
    const bool led_extension = m.exam_led_until_ != 0;
    if (file) {
        payload(bool(m.usb_));
        if (m.usb_)
            transfer_usb(payload, *m.usb_);
        payload(m.sd_->capacity(), writable_sd);
        payload.text(m.sd_->media_digest(), digest_size);
        if (writable_sd) {
            payload(m.sd_->modified_, m.sd_->sectors_written_);
            array(payload, m.sd_->write_block_);
        }
        transfer_sd(payload, *m.sd_, true);
        payload(serial);
        if (serial)
            transfer_scif(payload, *m.serial_, m.cpu.cycles);
        payload(m.exam_led_until_);
    } else if (sparse) {
        payload(bool(m.usb_));
        if (m.usb_)
            transfer_usb(payload, *m.usb_);
        const auto& media = *m.sd_->sparse_image();
        payload(media.size(), writable_sd);
        if (writable_sd) {
            payload.count(media.pages().size(), u32(SparseSdImage::max_pages));
            for (const auto& [index, page] : media.pages()) {
                payload(index);
                payload.bytes(*page);
            }
            payload(m.sd_->modified_, m.sd_->sectors_written_);
            array(payload, m.sd_->write_block_);
        } else {
            payload.text(media.digest(), digest_size);
        }
        transfer_sd(payload, *m.sd_, true);
        payload(serial);
        if (serial)
            transfer_scif(payload, *m.serial_, m.cpu.cycles);
        payload(m.exam_led_until_);
    } else {
        if (led_extension)
            payload(base_schema);
        if (peripherals) {
            payload(bool(m.usb_));
            if (m.usb_)
                transfer_usb(payload, *m.usb_);
            payload(bool(m.sd_));
            if (m.sd_) {
                const auto image = m.sd_->image();
                payload(!image.empty());
                if (writable_sd) {
                    if (sized_sd)
                        payload(u32(image.size()));
                    payload.bytes(image);
                    payload(m.sd_->modified_, m.sd_->sectors_written_);
                    array(payload, m.sd_->write_block_);
                } else if (!image.empty()) {
                    payload.text(sha256(image), digest_size);
                }
                transfer_sd(payload, *m.sd_);
            }
        }
        if (writable_sd)
            payload(serial);
        if (serial)
            transfer_scif(payload, *m.serial_, m.cpu.cycles);
        if (led_extension)
            payload(m.exam_led_until_);
    }
    u32 schema = file            ? file_sd_version
                 : sparse        ? sparse_sd_version
                 : led_extension ? exam_led_version
                                 : base_schema;
    if (m.rtc_configured_) {
        Writer extended;
        extended(schema, m.rtc_clock_.origin, m.rtc_clock_.phase);
        array(extended, m.rtc_clock_.calendar);
        extended.bytes(payload.data);
        payload = std::move(extended);
        schema = rtc_version;
    }
    const auto timer_configured = [](const auto& timer) {
        return timer.configured || timer.active;
    };
    if (m.applied_frqcr_ != 0x0f011112u || m.applied_frqcr_ != (m.reg(0xa4150000) & 0x7fffffffu) ||
        std::ranges::any_of(m.tmu_, timer_configured) ||
        std::ranges::any_of(m.etmu_, timer_configured) || !m.adc_clock_enabled() ||
        m.regs_.contains(0xa44a0060) || m.regs_.contains(0xa44a0000)) {
        Writer extended;
        extended(schema, m.applied_frqcr_, m.delay_origin_);
        extended.bytes(payload.data);
        payload = std::move(extended);
        schema = clock_version;
    }
    if (m.timed_nor_ && (m.timed_nor_->buffer_loading() || !m.timed_nor_->buffer_words_.empty())) {
        Writer extended;
        const auto& n = *m.timed_nor_;
        extended(schema, n.buffer_sector_, n.buffer_remaining_);
        sequence(extended, n.buffer_words_, 128,
                 [](auto& ar, auto& word) { ar(word.address, word.value); });
        extended.bytes(payload.data);
        payload = std::move(extended);
        schema = nor_buffer_version;
    }
    if (research_board) {
        Writer extended;
        const auto& display = *m.ml_lcd_;
        extended(schema, *research_board, display.selected_, display.row_, display.column_);
        array(extended, display.controls_);
        array(extended, display.ram_);
        if (calibrated)
            extended(port_q);
        extended.bytes(payload.data);
        payload = std::move(extended);
        schema = calibrated ? giii_q_version : giii_lcd_version;
    }
    if (hardware) {
        Writer extended;
        extended(schema);
        extended.bytes(payload.data);
        payload = std::move(extended);
        schema = hardware_version;
    }
    if (m.battery_.kind != Battery::manual) {
        const auto& b = m.battery_;
        Writer extended;
        extended(schema, b.kind, b.charge_ppm, b.capacity_mah, b.load_ma, m.battery_start_,
                 m.battery_elapsed_);
        extended.bytes(payload.data);
        payload = std::move(extended);
        schema = battery_version;
    }
    if (m.sd_ && (m.sd_->four_bit_ || m.sd_->written_blocks_ ||
                  m.sd_->source_ == SdController::TransferSource::status ||
                  m.sd_->source_ == SdController::TransferSource::written)) {
        Writer extended;
        extended(schema, m.sd_->four_bit_, m.sd_->written_blocks_);
        extended.bytes(payload.data);
        payload = std::move(extended);
        schema = sd_status_version;
    }
    if (std::ranges::any_of(m.lcd_extra_, [](u8 value) { return value != 0; })) {
        Writer extended;
        extended(schema);
        extended.bytes(m.lcd_extra_);
        extended.bytes(payload.data);
        payload = std::move(extended);
        schema = lcd_pages_version;
    }
    require(payload.data.size() <= max_bytes - header_size, "Snapshot exceeds maximum size");
    Writer header;
    header.bytes(magic);
    header(schema, u32(payload.data.size()));
    const auto digest = sha256(payload.data);
    header.bytes({reinterpret_cast<const u8*>(digest.data()), digest.size()});
    header.data.reserve(header_size + payload.data.size());
    header.bytes(payload.data);
    return std::move(header.data);
}

std::unique_ptr<Machine> SnapshotCodec::load(std::span<const u8> bytes,
                                             std::span<const u8> baseline,
                                             std::span<const u8> sd_image,
                                             const SparseSdImage* sparse_image,
                                             const SdController* external_card) {
    require(bytes.size() >= header_size && bytes.size() <= max_bytes, "Invalid snapshot size");
    Reader header(bytes);
    const auto signature = header.take(magic.size());
    require(std::equal(signature.begin(), signature.end(), magic.begin()),
            "Invalid snapshot magic");
    u32 schema{}, size{};
    header(schema, size);
    require(schema >= 1 && schema <= lcd_pages_version, "Unsupported snapshot version");
    const auto checksum = text64(header.take(digest_size));
    const auto payload = header.take(size);
    require(header.empty() && sha256(payload) == checksum, "Snapshot integrity check failed");
    Reader a(payload);
    std::array<u8, 64 * 4 + 20> lcd_extra{};
    const bool lcd_pages = schema == lcd_pages_version;
    if (lcd_pages) {
        a(schema);
        require(schema >= 1 && schema <= sd_status_version, "Invalid LCD base schema");
        a.bytes(lcd_extra);
    }
    const bool card_extension = schema == sd_status_version;
    bool four_bit = false;
    u32 written = 0;
    if (card_extension) {
        a(schema, four_bit, written);
        require(schema >= peripheral_version && schema <= battery_version && written <= 128,
                "Invalid SD status snapshot");
    }
    Battery pack;
    u64 start = 0, elapsed = 0;
    if (schema == battery_version) {
        a(schema, pack.kind, pack.charge_ppm, pack.capacity_mah, pack.load_ma, start, elapsed);
        require(schema == hardware_version && pack.kind != Battery::manual && pack.valid(),
                "Invalid battery snapshot");
    }
    const bool hardware = schema == hardware_version;
    if (hardware) {
        a(schema);
        require(schema >= legacy_version && schema <= giii_q_version,
                "Invalid hardware snapshot schema");
    }
    const bool calibrated = schema == giii_q_version;
    const bool giii_extension = schema == giii_lcd_version || calibrated;
    u8 port_q{};
    Machine::GiiiResearchBoard research_board{};
    Ml9801a display;
    if (giii_extension) {
        a(schema, research_board, display.selected_, display.row_, display.column_);
        require(schema >= legacy_version && schema <= nor_buffer_version,
                "Invalid GIII snapshot base schema");
        array(a, display.controls_);
        array(a, display.ram_);
        if (calibrated)
            a(port_q);
    }
    const bool buffer_extension = schema == nor_buffer_version;
    u32 buffer_sector = 0, buffer_remaining = 0;
    std::vector<TimedNor::BufferWord> buffer_words;
    if (buffer_extension) {
        a(schema, buffer_sector, buffer_remaining);
        require(schema >= legacy_version && schema <= clock_version,
                "Invalid NOR buffer snapshot base schema");
        sequence(a, buffer_words, 128, [](auto& ar, auto& word) { ar(word.address, word.value); });
    }
    const bool rational_clock = schema == clock_version;
    const bool clock_extension = rational_clock || schema == legacy_clock_version;
    u32 applied_frqcr = 0x0f011112u;
    u64 delay_origin = 0;
    if (clock_extension) {
        a(schema, applied_frqcr);
        if (rational_clock)
            a(delay_origin);
        require(schema >= legacy_version && schema <= rtc_version && !(applied_frqcr & 0x80000000u),
                "Invalid clock snapshot extension");
    }
    const bool rtc_extension = schema == rtc_version;
    Machine::RtcClock rtc_clock;
    if (rtc_extension) {
        a(schema, rtc_clock.origin, rtc_clock.phase);
        require(schema >= legacy_version && schema <= file_sd_version,
                "Invalid RTC snapshot base schema");
        array(a, rtc_clock.calendar);
    }
    auto selected = find_profile(a.text(128));
    require(giii_extension == (selected.id == giii_sh4a_research.id),
            "GIII research snapshot requires a matching LCD extension");
    require(baseline.size() == selected.flash_bytes, "Wrong snapshot flash baseline size");
    require(a.text(digest_size) == sha256(baseline), "Snapshot requires the exact original flash");
    bool timed{};
    a(timed);
    u32 gl_hz{};
    if (hardware) {
        a(gl_hz);
        require(!gl_hz || (timed && gl_hz >= 100000 && gl_hz <= 500000000), "Invalid NOR clock");
    }
    std::optional<NorProfile> profile;
    if (timed) {
        profile.emplace();
        profile->gl064s_hz = gl_hz;
        transfer_profile(a, *profile);
    }
    if (giii_extension) {
        require(timed && profile->identification.has_value(),
                "GIII research snapshot requires an identified timed NOR");
        // The immutable original image, not its mutable flash delta, selects
        // the retail board. Never reconstruct it from a user-adjustable Q value.
        const auto [board, model] = Machine::giii_research_model(baseline);
        require(board == research_board, "GIII snapshot board does not match the original flash");
        selected = model;
        if (calibrated) {
            require(Machine::valid_giii_q(board, port_q) && port_q != model.port_q_inputs,
                    "Invalid GIII snapshot input calibration");
            selected.port_q_inputs = port_q;
        }
    }
    // The caller has already admitted this baseline. The virtual flash delta may
    // legitimately contain an erased OS; do not re-run ordinary OS admission.
    auto m =
        std::unique_ptr<Machine>(new Machine(baseline, false, std::move(profile), true, selected));
    load_delta(a, m->memory_.flash_);
    transfer(a, *m);
    if (pack.kind != Battery::manual) {
        require(selected.battery_adc && start <= m->cpu.cycles &&
                    elapsed <= selected.model_ips * 36000000u,
                "Invalid battery clock");
        m->battery_ = pack;
        m->battery_start_ = start;
        m->battery_elapsed_ = elapsed;
    }
    // Pre-v16 images had already applied the erase to the array.
    require(m->legacy_polls_ <= 4 && (!hardware || !m->legacy_polls_), "Invalid legacy erase");
    m->legacy_polls_ = 0;
    m->ccr_ =
        m->reg(selected.architecture == CpuArchitecture::sh3 ? 0xffffffecu : 0xff00001cu) & ~0x808u;
    if (hardware) {
        a(m->cpu.dsp.mod, m->cpu.dsp.rs, m->cpu.dsp.re);
        array(a, m->cpu.dsp.reg);
        require(selected.architecture != CpuArchitecture::sh3 || m->cpu.dsp == DspState{},
                "DSP state on SH3");
        a(m->alarm_next_);
        require(!m->alarm_next_ || (m->alarm_next_ >= m->cpu.cycles &&
                                    m->alarm_next_ - m->cpu.cycles <= m->profile.model_ips),
                "Invalid RTC alarm deadline");
        a(m->custom_adc_, m->adc_channel_, m->adc_sample_);
        array(a, m->analog_);
        Machine::BusTiming timing;
        a(m->erase_end_, timing.coherent_p1_ram, m->dma_next_, m->dma_channel_);
        require(m->dma_channel_ < 6 &&
                    (!m->dma_next_ || (selected.architecture == CpuArchitecture::sh4a &&
                                       m->dma_next_ > m->cpu.cycles &&
                                       m->dma_next_ - m->cpu.cycles < 0x2000000000ULL)),
                "Invalid DMA schedule");
        require(!m->erase_end_ ||
                    (!m->timed_nor_ && m->nor_sector_ % selected.sector_bytes == 0 &&
                     u64(m->nor_sector_) + selected.sector_bytes <= m->memory_.flash_.size() &&
                     m->erase_end_ > m->cpu.cycles && m->erase_end_ - m->cpu.cycles <= 4096),
                "Invalid NOR erase deadline");
        array(a, m->mmu_.instruction_);
        for (auto i : m->mmu_.instruction_)
            require(i <= 64, "Invalid instruction TLB");
        a(timing.bus_hz, timing.ram_first, timing.ram_next, timing.itlb_refill, m->wait_cycles_);
        m->configure_bus(timing);
        require(m->wait_cycles_ <= 0x1000000000ULL, "Invalid pending bus wait");
        for (const bool instruction : {true, false}) {
            u32 sets{};
            a(sets);
            if (!sets)
                continue;
            require(!instruction || selected.architecture != CpuArchitecture::sh3,
                    "Separate SH3 instruction cache");
            auto& bank = m->cache_bank(instruction);
            require(bank.sets == sets, "Invalid cache geometry");
            for (auto& line : bank.lines) {
                a(line.base, line.rank, line.valid, line.dirty);
                require(!(line.base & (bank.size - 1)) && line.base <= 0x1fffffffu &&
                            line.rank < 4 && (!line.dirty || (line.valid && !instruction)),
                        "Invalid cache line");
                a.bytes(std::span(line.bytes).first(bank.size));
            }
        }
        require(m->adc_channel_ < 4 && m->adc_sample_ < 1024 &&
                    std::ranges::all_of(m->analog_, [](u16 sample) { return sample < 1024; }),
                "Invalid ADC state");
    } else if (m->adc_sw_) {
        m->adc_channel_ = u8(
            m->reg(selected.architecture == CpuArchitecture::sh3 ? 0xa4000088 : 0xa4610088) & 3u);
        m->adc_sample_ = m->analog_[m->adc_channel_];
    }
    if (lcd_pages) {
        require(!giii_extension, "Invalid T6K11 display state");
        m->lcd_extra_ = lcd_extra;
    }
    if (giii_extension)
        m->ml_lcd_ = display;
    if (buffer_extension) {
        require(m->timed_nor_.has_value(), "NOR buffer snapshot requires timed NOR");
        auto& n = *m->timed_nor_;
        n.buffer_sector_ = buffer_sector;
        n.buffer_remaining_ = buffer_remaining;
        n.buffer_words_ = std::move(buffer_words);
        require(n.buffer_loading() || !n.buffer_words_.empty(), "Empty NOR buffer extension");
    } else if (m->timed_nor_) {
        require(u8(m->timed_nor_->phase_) <= u8(TimedNor::Phase::bypass_exit),
                "NOR buffer phase requires snapshot extension");
    }
    if (clock_extension) {
        m->applied_frqcr_ = applied_frqcr;
        if (!rational_clock && m->profile.architecture == CpuArchitecture::sh4a) {
            for (auto& timer : m->tmu_) {
                if (!timer.active)
                    continue;
                const auto rate =
                    std::max<u64>(1, m->nominal_peripheral_hz() >> (2 + 2 * (timer.control & 7u)));
                const Machine::TimerClock old{std::max<u64>(1, m->profile.model_ips / rate), 1};
                timer.rebase(timer.value(m->cpu.cycles, old), m->cpu.cycles,
                             m->timer_clock(timer, false));
            }
        }
    } else {
        // Legacy states used rounded integer ETMU periods and a fixed TMU
        // rate. Preserve the visible count at restore, then use the new clock.
        m->applied_frqcr_ = m->reg(0xa4150000, 0x0f011112u) & 0x7fffffffu;
        const auto migrate = [&](Machine::Timer& timer, bool extended) {
            if (!timer.active)
                return;
            u64 div = extended ? m->profile.model_ips / 32768
                      : m->profile.architecture == CpuArchitecture::sh3
                          ? u64{4} << (2 * (timer.control & 3u))
                          : m->profile.model_ips /
                                std::max<u64>(1, 7'372'800u >> (2 * (timer.control & 7u)));
            div = std::max<u64>(1, div);
            const u64 ticks =
                m->cpu.cycles >= timer.origin ? (m->cpu.cycles - timer.origin) / div : 0;
            const auto count =
                ticks <= timer.counter
                    ? timer.counter - u32(ticks)
                    : timer.reload - u32((ticks - timer.counter - 1) % (u64(timer.reload) + 1));
            timer.rebase(count, m->cpu.cycles, m->timer_clock(timer, extended));
            if (!extended && !m->tmu_clock_enabled())
                timer.active = false;
        };
        for (auto& timer : m->etmu_)
            migrate(timer, true);
        for (auto& timer : m->tmu_)
            migrate(timer, false);
    }
    if (rational_clock) {
        require(delay_origin <= m->cpu.cycles, "Invalid delay clock anchor");
        m->delay_origin_ = delay_origin;
    } else if (m->profile.architecture == CpuArchitecture::sh4a && (m->reg(0xa44a0000) & 0x20u)) {
        // Legacy snapshots had no elapsed delay state and always read match.
        // Preserve that already-observed completion rather than replay it.
        m->regs_[0xa44a0060] = (m->reg(0xa44a0060) & ~0x2000u) | 0x8000u;
        m->delay_origin_ = m->cpu.cycles;
    }
    if (!rational_clock && !m->adc_clock_enabled() && m->adc_sw_)
        m->adc_sw_done_ = m->adc_sw_done_ > m->cpu.cycles ? m->adc_sw_done_ - m->cpu.cycles : 0;
    if (m->adc_armed_ && (m->adc_clock_enabled() || !rational_clock)) {
        // Older snapshots used absolute idle ticks, even while gated.
        const auto origin = hardware ? m->cpu.cycles : m->cpu.idle;
        m->adc_idle_left_ -= std::min(m->adc_idle_left_, origin);
    }
    // The serial clock is derived from saved CPG registers. Restore its
    // reference time before loading serialized absolute SCIF deadlines.
    m->sync_serial_clock();
    if (rtc_extension) {
        m->rtc_clock_ = rtc_clock;
        m->rtc_configured_ = true;
    }
    if (schema >= 2)
        sequence(a, m->extra_breakpoints_, 255);
    const auto restore_card_state = [&] {
        if (card_extension) {
            require(m->sd_ && m->sd_->present(), "Missing card in SD status snapshot");
            m->sd_->four_bit_ = four_bit;
            m->sd_->written_blocks_ = written;
        } else if (m->sd_ && m->sd_->source_ == SdController::TransferSource::media_write) {
            // Old formats stored the cursor but did not track the ACMD22 count.
            m->sd_->written_blocks_ = m->sd_->pos_ / 512;
        }
        validate(*m);
    };
    if (schema == file_sd_version) {
        bool usb{}, writable{}, serial{};
        u64 capacity{};
        a(usb);
        if (usb) {
            m->usb_ =
                std::make_unique<UsbController>(m->profile.architecture == CpuArchitecture::sh3 &&
                                                m->profile.id != fx_sh3_gii_boot.id);
            transfer_usb(a, *m->usb_);
        }
        a(capacity, writable);
        require(external_card && external_card->file_ && external_card->capacity() == capacity &&
                    external_card->writable() == writable &&
                    a.text(digest_size) == external_card->media_digest(),
                "Snapshot requires the exact attached external SD image and access mode");
        m->sd_ = std::make_unique<SdController>(external_card->file_);
        m->sd_->file_write_blocked_ = external_card->file_write_blocked_;
        if (writable) {
            a(m->sd_->modified_, m->sd_->sectors_written_);
            array(a, m->sd_->write_block_);
        }
        transfer_sd(a, *m->sd_, true);
        a(serial);
        if (serial)
            transfer_scif(a, *m->serial_, m->cpu.cycles);
        a(m->exam_led_until_);
        require(a.empty(), "Trailing external SD snapshot data");
        restore_card_state();
        return m;
    }
    if (schema == sparse_sd_version) {
        bool usb{}, writable{}, serial{};
        u64 capacity{};
        a(usb);
        if (usb) {
            m->usb_ =
                std::make_unique<UsbController>(m->profile.architecture == CpuArchitecture::sh3 &&
                                                m->profile.id != fx_sh3_gii_boot.id);
            transfer_usb(a, *m->usb_);
        }
        a(capacity, writable);
        require(SparseSdImage::supported_size(capacity), "Invalid sparse SD capacity");
        if (writable) {
            SparseSdImage media(capacity);
            const auto count = a.count(u32(SparseSdImage::max_pages));
            u32 previous = 0;
            for (u32 i = 0; i < count; ++i) {
                u32 index{};
                a(index);
                const auto page = a.take(SparseSdImage::page_size);
                require((i == 0 || index > previous) &&
                            u64(index) * SparseSdImage::page_size < capacity &&
                            std::ranges::any_of(page, [](u8 v) { return v != 0; }),
                        "Invalid sparse SD page");
                require(media.write(u64(index) * SparseSdImage::page_size, page),
                        "Sparse SD page limit exceeded");
                previous = index;
            }
            m->sd_ = std::make_unique<SdController>(std::move(media), true);
            a(m->sd_->modified_, m->sd_->sectors_written_);
            array(a, m->sd_->write_block_);
        } else {
            require(sparse_image && sparse_image->size() == capacity &&
                        a.text(digest_size) == sparse_image->digest(),
                    "Snapshot requires the exact read-only sparse SD image");
            m->sd_ = std::make_unique<SdController>(*sparse_image);
        }
        transfer_sd(a, *m->sd_, true);
        a(serial);
        if (serial)
            transfer_scif(a, *m->serial_, m->cpu.cycles);
        a(m->exam_led_until_);
        require(a.empty(), "Trailing sparse snapshot payload data");
        restore_card_state();
        return m;
    }
    const bool led_extension = schema == exam_led_version;
    if (led_extension) {
        a(schema);
        require(schema >= legacy_version && schema <= sized_sd_version,
                "Invalid exam LED snapshot base schema");
    }
    if (schema >= peripheral_version) {
        bool usb{}, sd{};
        a(usb);
        if (usb) {
            m->usb_ =
                std::make_unique<UsbController>(m->profile.architecture == CpuArchitecture::sh3 &&
                                                m->profile.id != fx_sh3_gii_boot.id);
            transfer_usb(a, *m->usb_);
        }
        a(sd);
        if (sd) {
            bool present{};
            a(present);
            if (schema >= writable_sd_version) {
                require(present, "Writable SD snapshot has no card");
                u32 media_size = SdController::image_size;
                if (schema == sized_sd_version)
                    a(media_size);
                require(SdController::supported_size(media_size), "Invalid SD snapshot size");
                m->sd_ = std::make_unique<SdController>(a.take(media_size), true);
                a(m->sd_->modified_, m->sd_->sectors_written_);
                array(a, m->sd_->write_block_);
            } else {
                if (present) {
                    require(SdController::supported_size(sd_image.size()) &&
                                a.text(digest_size) == sha256(sd_image),
                            "Snapshot requires the exact read-only SD image");
                }
                m->sd_ = std::make_unique<SdController>(present ? sd_image : std::span<const u8>{});
            }
            transfer_sd(a, *m->sd_);
        }
        require(usb || sd || schema == serial_version, "Empty peripheral snapshot extension");
    }
    bool serial = schema == serial_version;
    if (schema >= writable_sd_version) {
        require(m->sd_ && m->sd_->writable(), "Missing writable SD snapshot state");
        a(serial);
    }
    if (serial)
        transfer_scif(a, *m->serial_, m->cpu.cycles);
    if (led_extension)
        a(m->exam_led_until_);
    require(a.empty(), "Trailing snapshot payload data");
    restore_card_state();
    return m;
}
std::unique_ptr<Machine> SnapshotCodec::load_with_card(std::span<const u8> bytes,
                                                       std::span<const u8> baseline,
                                                       const SdController* card) {
    const auto* sparse = card ? card->sparse_image() : nullptr;
    return load(bytes, baseline,
                card && !sparse && !card->file_backed() ? card->image() : std::span<const u8>{},
                sparse, card);
}
} // namespace emu98
