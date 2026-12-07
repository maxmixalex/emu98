#include "emu98/snapshot.hpp"

#include <algorithm>
#include <limits>
#include <type_traits>

namespace emu98 {
namespace {
constexpr std::array<u8, 8> magic{'E', '9', '8', 'S', 'T', 'A', 'T', 'E'};
constexpr u32 version = 2;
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

template <class Archive, class Model> void SnapshotCodec::transfer(Archive& a, Model& m) {
    auto& c = m.cpu;
    array(a, c.r);
    array(a, c.bank);
    a(c.pc, c.sr, c.pr, c.gbr, c.vbr, c.ssr, c.spc, c.sgr, c.dbr, c.mach, c.macl, c.fpul, c.fpscr,
      c.cycles, c.idle, c.interrupts, c.exceptions, c.illegal, c.last_exception, c.sleeping,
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
    a(m.strict_, m.in_slot_, m.slot_exception_, m.dirty_, m.slot_pc_, m.breakpoint_,
      m.has_breakpoint_);
    sequence(a, m.pending_, 4096, [](auto& ar, auto& p) { ar(p.event, p.level); });
    for (auto& t : m.tlb_)
        a(t.vpn, t.asid, t.data, t.ptea);
    a(m.last_tlb_, m.mmu_at_);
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
    a(m.adc_mode_, m.adc_armed_, m.adc_sw_, m.adc_done_, m.adc_sw_done_, m.nor_, m.erase_reads_,
      m.erase_toggle_, m.buffer_left_, m.erase_sector_);
    sequence(a, m.buffer_, 65536, [](auto& ar, auto& w) { ar(w.addr, w.bytes, w.value); });
    if (m.timed_nor_)
        transfer_nor(a, *m.timed_nor_);
}

void SnapshotCodec::validate(const Machine& m) {
    require(!m.usb_ && !m.sd_, "Snapshots with attached USB or SD controllers are not supported");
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
    require(!m.in_slot_ && !m.slot_exception_, "Snapshot requires a complete instruction boundary");
    require(m.last_tlb_ < m.tlb_.size() && m.lcd_counter_ <= 3 && m.scan_left_ <= 2 &&
                m.cpu.idle <= m.cpu.cycles && m.cpu.cycles < std::numeric_limits<u64>::max() / 2,
            "Invalid snapshot CPU or controller state");
    require(u8(m.nor_) <= u8(Machine::Nor::buffer_confirm) && m.buffer_left_ <= 65536 &&
                m.erase_reads_ <= 4 &&
                (!m.erase_reads_ || m.erase_sector_ < m.memory_.flash_.size()) &&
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
    if (!m.timed_nor_)
        return;
    const auto& n = *m.timed_nor_;
    require(u8(n.phase_) <= u8(TimedNor::Phase::erase3) &&
                u8(n.mode_) <= u8(TimedNor::Mode::autoselect),
            "Invalid timed NOR state");
    require(n.mode_ == TimedNor::Mode::array || n.profile_.identification.has_value(),
            "NOR query state requires identification");
    if (n.op_) {
        const auto& op = *n.op_;
        require(n.phase_ == TimedNor::Phase::idle && n.mode_ == TimedNor::Mode::array &&
                    op.size != 0 && u64(op.address) + op.size <= m.memory_.flash_.size() &&
                    op.end >= m.cpu.cycles &&
                    op.end - m.cpu.cycles <=
                        (op.erase ? n.profile_.erase_cycles : n.profile_.program_cycles),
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
    validate(m);
    Writer payload;
    payload.data.reserve(10 * 1024 * 1024);
    payload.text(m.profile.id, 128);
    payload.text(sha256(baseline), digest_size);
    payload(m.timed_nor_.has_value());
    if (m.timed_nor_)
        transfer_profile(payload, m.timed_nor_->profile());
    save_delta(payload, baseline, m.memory_.flash_);
    transfer(payload, m);
    sequence(payload, m.extra_breakpoints_, 255);
    require(payload.data.size() <= max_bytes - header_size, "Snapshot exceeds maximum size");
    Writer header;
    header.bytes(magic);
    header(version, u32(payload.data.size()));
    const auto digest = sha256(payload.data);
    header.bytes({reinterpret_cast<const u8*>(digest.data()), digest.size()});
    header.data.reserve(header_size + payload.data.size());
    header.bytes(payload.data);
    return std::move(header.data);
}

std::unique_ptr<Machine> SnapshotCodec::load(std::span<const u8> bytes,
                                             std::span<const u8> baseline) {
    require(bytes.size() >= header_size && bytes.size() <= max_bytes, "Invalid snapshot size");
    Reader header(bytes);
    const auto signature = header.take(magic.size());
    require(std::equal(signature.begin(), signature.end(), magic.begin()),
            "Invalid snapshot magic");
    u32 schema{}, size{};
    header(schema, size);
    require(schema == 1 || schema == version, "Unsupported snapshot version");
    const auto checksum = text64(header.take(digest_size));
    const auto payload = header.take(size);
    require(header.empty() && sha256(payload) == checksum, "Snapshot integrity check failed");
    Reader a(payload);
    const auto& selected = find_profile(a.text(128));
    require(baseline.size() == selected.flash_bytes, "Wrong snapshot flash baseline size");
    require(a.text(digest_size) == sha256(baseline), "Snapshot requires the exact original flash");
    bool timed{};
    a(timed);
    std::optional<NorProfile> profile;
    if (timed) {
        profile.emplace();
        transfer_profile(a, *profile);
    }
    // The caller has already admitted this baseline. The virtual flash delta may
    // legitimately contain an erased OS; do not re-run ordinary OS admission.
    auto m = std::unique_ptr<Machine>(
        new Machine(baseline, false, std::move(profile), true, selected.id));
    load_delta(a, m->memory_.flash_);
    transfer(a, *m);
    if (schema >= 2)
        sequence(a, m->extra_breakpoints_, 255);
    require(a.empty(), "Trailing snapshot payload data");
    validate(*m);
    return m;
}
} // namespace emu98
