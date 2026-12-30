#include "emu98/nor.hpp"
#include "emu98/types.hpp"
#include <algorithm>
#include <limits>
#include <utility>
#include <sstream>
namespace emu98 {
namespace {
constexpr u64 never = std::numeric_limits<u64>::max();
u32 array_read(std::span<const u8> b, u32 a, unsigned n) {
    u32 v = 0;
    for (unsigned i = 0; i < n; ++i)
        v = (v << 8) | b[a + i];
    return v;
}
void program(std::span<u8> b, u32 a, u32 v) {
    b[a] &= u8(v >> 8);
    b[a + 1] &= u8(v);
}
} // namespace
// Infineon 001-98286 Rev. K, Embedded Algorithm Performance.
// Typical times exclude host overhead. Round up to a whole model cycle.
static u64 microseconds(u32 hz, u32 us) {
    return (u64(hz) * us + 999999) / 1000000;
}
void NorProfile::use_gl064s_timings(u32 model_hz) {
    if (model_hz < 100000 || model_hz > 500000000)
        throw Fault("Invalid NOR model frequency");
    gl064s_hz = model_hz;
    program_cycles = microseconds(model_hz, 150);
    erase_cycles = microseconds(model_hz, 300000);
}
u64 NorProfile::write_time(std::size_t words) const {
    if (!words || words > 128)
        throw Fault("Invalid NOR buffer length");
    if (!gl064s_hz || words == 1)
        return program_cycles * words;
    // Interpolate only between published lengths, never multiply a full
    // single-word program latency by the number of words in a buffer.
    constexpr u32 points[] = {1, 16, 32, 64, 128}, us[] = {150, 200, 220, 300, 400};
    unsigned i = 1;
    while (points[i] < words)
        ++i;
    const auto span = points[i] - points[i - 1];
    const auto units = us[i - 1] * span + (u32(words) - points[i - 1]) * (us[i] - us[i - 1]);
    return (u64(gl064s_hz) * units + span * 1000000 - 1) / (span * 1000000);
}
u64 NorProfile::erase_time(u32 bytes) const {
    return gl064s_hz && bytes == 8192 ? microseconds(gl064s_hz, 235000) : erase_cycles;
}
TimedNor::TimedNor(NorProfile p, u32 capacity) : profile_(std::move(p)) {
    if (capacity != 0x400000 && capacity != 0x800000)
        throw Fault("unsupported timed NOR capacity");
    if (profile_.program_cycles < 8 || profile_.program_cycles > 1'000'000 ||
        profile_.erase_cycles < 8 || profile_.erase_cycles > 500'000'000)
        throw Fault("NOR timing outside model bounds");
    if (profile_.gl064s_hz) {
        NorProfile ref;
        ref.use_gl064s_timings(profile_.gl064s_hz);
        if (capacity != 0x800000 || ref.program_cycles != profile_.program_cycles ||
            ref.erase_cycles != profile_.erase_cycles)
            throw Fault("Inconsistent GL064S timings");
    }
    if (!profile_.identification) {
        if (capacity != 0x400000)
            throw Fault("8 MiB NOR requires explicit identification and geometry");
        regions_.push_back({0, capacity, 0x10000});
        return;
    }
    const auto& id = *profile_.identification;
    const auto& q = id.cfi;
    if (id.source.empty() || id.source.size() > 512 ||
        id.source.find_first_not_of(" \t\r\n") == std::string::npos || q.size() < 33 ||
        q.size() > 1024)
        throw Fault("invalid NOR identification capture");
    auto at = [&](unsigned word) { return q.at(word - 0x10); };
    if (at(0x10) != 'Q' || at(0x11) != 'R' || at(0x12) != 'Y' || at(0x13) != 2 || at(0x14) ||
        at(0x27) != (capacity == 0x400000 ? 22 : 23) || (at(0x28) != 1 && at(0x28) != 2) ||
        at(0x29))
        throw Fault("CFI must describe AMD x16 NOR matching the selected capacity");
    const unsigned count = at(0x2c);
    if (count < 1 || count > 2 || q.size() < 0x1d + 4 * count)
        throw Fault("unsupported CFI erase regions");
    u32 pos = 0, small = 0, large = 0;
    for (unsigned i = 0; i < count; ++i) {
        unsigned a = 0x2d + 4 * i;
        u32 n = 1 + at(a) + (u32(at(a + 1)) << 8);
        u32 sz = (at(a + 2) + (u32(at(a + 3)) << 8)) * 256;
        if (sz == 0x2000)
            small += n;
        else if (sz == 0x10000)
            large += n;
        else
            throw Fault("unsupported CFI sector size");
        if (u64(n) * sz > capacity - pos)
            throw Fault("invalid CFI geometry");
        regions_.push_back({pos, pos + n * sz, sz});
        pos += n * sz;
    }
    const auto uniform_sectors = capacity / 0x10000;
    if (pos != capacity || !((count == 1 && large == uniform_sectors) ||
                             (count == 2 && small == 8 && large == uniform_sectors - 1)))
        throw Fault("unsupported CFI geometry");
    if (id.autoselect.size() < 2 || id.autoselect.size() > 256)
        throw Fault("missing explicit NOR ID words");
    for (auto [addr, value] : id.autoselect)
        if (addr >= capacity / 2)
            throw Fault("NOR ID address out of range");
    for (u32 a : {0u, 1u}) {
        auto i = id.autoselect.find(a);
        if (i == id.autoselect.end() || i->second == 0 || i->second == 0xffff)
            throw Fault("invalid NOR ID word");
    }
    for (u32 a : id.protected_sectors)
        if (a >= capacity || sector(a).first != a)
            throw Fault("invalid protected sector offset");
    for (u32 a = 0; a < capacity;) {
        auto i = id.autoselect.find(a / 2 + 2);
        if (i != id.autoselect.end() && bool(i->second & 1) != protected_at(a))
            throw Fault("conflicting protection capture");
        a += sector(a).second;
    }
}
std::pair<u32, u32> TimedNor::sector(u32 a) const {
    for (auto r : regions_)
        if (a >= r.start && a < r.end)
            return {r.start + (a - r.start) / r.size * r.size, r.size};
    throw Fault("NOR offset outside geometry");
}
bool TimedNor::protected_at(u32 a) const {
    if (!profile_.identification)
        return false;
    const auto& s = profile_.identification->protected_sectors;
    return std::find(s.begin(), s.end(), a) != s.end();
}
u32 TimedNor::buffer_bytes() const noexcept {
    // CFI words 0x2a/0x2b encode log2(maximum write-buffer bytes).
    // Zero advertises no buffer; this model supports up to 128 x16 words.
    if (!profile_.identification)
        return 0;
    const auto& cfi = profile_.identification->cfi;
    const auto exponent = u32(cfi[0x2a - 0x10]) | (u32(cfi[0x2b - 0x10]) << 8);
    return exponent >= 1 && exponent <= 8 ? 1u << exponent : 0;
}
void TimedNor::clear_buffer() noexcept {
    buffer_sector_ = buffer_remaining_ = 0;
    buffer_words_.clear();
}
void TimedNor::reject(const std::string& reason) {
    ++rejected_;
    if (!op_)
        clear_buffer();
    phase_ = Phase::idle;
    throw NorCommandRejected(std::string("timed NOR: ") + reason);
}
u64 TimedNor::deadline() const {
    return op_ ? op_->end : never;
}
NorStatus TimedNor::status(u64 now) const {
    NorStatus s;
    s.mode = mode_ == Mode::array ? "array" : mode_ == Mode::cfi ? "cfi" : "autoselect";
    s.programs = programs_;
    s.erases = erases_;
    s.rejected = rejected_;
    if (op_) {
        s.busy = true;
        s.operation = op_->erase ? "erase" : buffer_words_.empty() ? "program" : "buffer-program";
        s.offset = op_->address;
        s.remaining = op_->end > now ? op_->end - now : 0;
    }
    return s;
}
void TimedNor::advance(std::span<u8> b, u64 now) {
    if (b.size() != regions_.back().end)
        throw Fault("timed NOR array size does not match geometry");
    if (!op_ || now < op_->end)
        return;
    const auto op = *op_;
    op_.reset();
    if (op.erase) {
        std::fill_n(b.begin() + op.address, op.size, u8{0xff});
        ++erases_;
    } else if (!buffer_words_.empty()) {
        for (const auto& word : buffer_words_)
            program(b, word.address, word.value);
        programs_ += buffer_words_.size();
        clear_buffer();
    } else {
        program(b, op.address, op.value);
        ++programs_;
    }
}
u32 TimedNor::read(std::span<u8> b, u32 a, unsigned n, u64 now) {
    advance(b, now);
    if ((n != 1 && n != 2 && n != 4) || u64(a) + n > b.size())
        throw Fault("timed NOR read outside array");
    if (!op_ && mode_ == Mode::array)
        return array_read(b, a, n);
    u32 v = 0;
    for (unsigned i = 0; i < n; ++i) {
        u32 p = a + i;
        u8 lane = 0;
        if (op_) {
            if (!(p & 1) || i == 0)
                toggle_ = !toggle_;
            if (p & 1) {
                if (toggle_)
                    lane |= 0x40;
                if (op_->erase) {
                    lane |= 8;
                    if (toggle_ && p >= op_->address && p < op_->address + op_->size)
                        lane |= 4;
                } else if (p == op_->address + 1)
                    lane |= u8(~op_->value & 0x80);
            }
        } else {
            const auto& id = *profile_.identification;
            u32 w = p / 2;
            u16 word = 0;
            if (mode_ == Mode::cfi) {
                if (w < 0x10 || w - 0x10 >= id.cfi.size())
                    throw Fault("uncaptured CFI word");
                word = id.cfi[w - 0x10];
            } else {
                auto j = id.autoselect.find(w);
                if (j == id.autoselect.end())
                    throw Fault("uncaptured autoselect word");
                word = j->second;
            }
            lane = u8((p & 1) ? word : word >> 8);
        }
        v = (v << 8) | lane;
    }
    return v;
}
void TimedNor::write(std::span<u8> b, u32 a, unsigned n, u32 v, u64 now) {
    advance(b, now);
    auto bad = [&](const char* reason) {
        std::ostringstream out;
        out << reason << " (offset=" << std::hex << a << " width=" << std::dec << n
            << " value=" << std::hex << v << ')';
        reject(out.str());
    };
    if (n != 2 || (a & 1) || u64(a) + 2 > b.size() || v > 0xffff)
        bad("expected mapped aligned x16 command");
    if (op_)
        bad("command while busy");
    if (phase_ != Phase::program && phase_ != Phase::bypass_program && !buffer_loading() &&
        v == 0xf0) {
        phase_ = Phase::idle;
        mode_ = Mode::array;
        return;
    }
    if (mode_ != Mode::array)
        bad("reset required to exit identification mode");
    if (phase_ == Phase::idle && a == 0xaa && v == 0x98) {
        if (!profile_.identification)
            bad("no explicit CFI capture");
        mode_ = Mode::cfi;
        return;
    }
    auto start = [&](bool erase, u32 address, u32 size, u64 delay) {
        if (now > never - delay)
            bad("deadline overflow");
        op_ = Op{erase, address, size, v, now + delay};
        phase_ = phase_ == Phase::bypass_program ? Phase::bypass : Phase::idle;
        toggle_ = false;
    };
    switch (phase_) {
    case Phase::idle:
    case Phase::erase1:
        if (a != 0xaaa || v != 0xaa)
            bad("expected unlock AA");
        phase_ = phase_ == Phase::idle ? Phase::unlock1 : Phase::erase2;
        return;
    case Phase::unlock1:
    case Phase::erase2:
        if (a != 0x554 || v != 0x55)
            bad("expected unlock 55");
        phase_ = phase_ == Phase::unlock1 ? Phase::unlock2 : Phase::erase3;
        return;
    case Phase::unlock2:
        if (v == 0x25) {
            if (!buffer_bytes())
                bad("write buffer not advertised by CFI");
            const auto base = sector(a).first;
            if (protected_at(base))
                bad("protected write buffer sector");
            buffer_sector_ = base;
            phase_ = Phase::buffer_count;
            return;
        }
        if (a != 0xaaa && !(v == 0x90 && profile_.identification && (a & 0x1fff) == 0xaaa))
            bad("unsupported command address");
        if (v == 0xa0)
            phase_ = Phase::program;
        else if (v == 0x80)
            phase_ = Phase::erase1;
        else if (v == 0x20)
            phase_ = Phase::bypass;
        else if (v == 0x90 && profile_.identification) {
            mode_ = Mode::autoselect;
            phase_ = Phase::idle;
        } else
            bad("unsupported command or absent ID capture");
        return;
    case Phase::bypass:
        if (v == 0xa0)
            phase_ = Phase::bypass_program;
        else if (v == 0x90)
            phase_ = Phase::bypass_exit;
        else
            bad("unsupported unlock bypass command");
        return;
    case Phase::bypass_exit:
        if (v != 0)
            bad("expected unlock bypass reset 00");
        phase_ = Phase::idle;
        return;
    case Phase::bypass_program:
    case Phase::program:
        if (protected_at(sector(a).first))
            bad("protected sector program");
        if ((array_read(b, a, 2) & v) != v)
            bad("program would require 0-to-1 transition");
        start(false, a, 2, profile_.program_cycles);
        return;
    case Phase::buffer_count:
        if (sector(a).first != buffer_sector_ || v >= buffer_bytes() / 2)
            bad("invalid write buffer word count or sector");
        buffer_remaining_ = v + 1;
        phase_ = Phase::buffer_load;
        return;
    case Phase::buffer_load: {
        const auto bytes = buffer_bytes();
        if (!bytes || sector(a).first != buffer_sector_ ||
            (!buffer_words_.empty() && a / bytes != buffer_words_.front().address / bytes))
            bad("write buffer crosses sector or page");
        // Every load consumes a slot, even when an address is repeated.
        // Preserve last-loaded order for DQ7 polling and the final data.
        std::erase_if(buffer_words_, [a](const auto& word) { return word.address == a; });
        buffer_words_.push_back({a, u16(v)});
        if (!--buffer_remaining_)
            phase_ = Phase::buffer_confirm;
        return;
    }
    case Phase::buffer_confirm: {
        if (v != 0x29 || sector(a).first != buffer_sector_)
            bad("invalid write buffer confirmation");
        for (const auto& word : buffer_words_)
            if ((array_read(b, word.address, 2) & word.value) != word.value)
                bad("write buffer would require 0-to-1 transition");
        const auto delay = profile_.write_time(buffer_words_.size());
        if (now > never - delay)
            bad("deadline overflow");
        const auto& last = buffer_words_.back();
        op_ = Op{false, last.address, 2, last.value, now + delay};
        phase_ = Phase::idle;
        toggle_ = false;
        return;
    }
    case Phase::erase3: {
        if (v != 0x30)
            bad("only sector erase is modeled");
        auto [base, size] = sector(a);
        if (protected_at(base))
            bad("protected sector erase");
        start(true, base, size, profile_.erase_time(size));
        return;
    }
    }
}
void TimedNor::cut(std::span<u8> b, u64 now, CutOutcome outcome) {
    advance(b, now);
    if (op_) {
        auto op = *op_;
        if (outcome == CutOutcome::complete) {
            if (op.erase)
                std::fill_n(b.begin() + op.address, op.size, u8{0xff});
            else if (!buffer_words_.empty()) {
                for (const auto& word : buffer_words_)
                    program(b, word.address, word.value);
            } else
                program(b, op.address, op.value);
        } else if (outcome == CutOutcome::partial) {
            if (op.erase)
                std::fill_n(b.begin() + op.address, op.size / 2, u8{0xff});
            else if (buffer_words_.size() > 1) {
                // Deterministic experimental partial outcome, not a chip-level
                // failure distribution: only half of the loaded words commit.
                for (std::size_t i = 0; i < buffer_words_.size() / 2; ++i)
                    program(b, buffer_words_[i].address, buffer_words_[i].value);
            } else {
                u32 old = array_read(b, op.address, 2), changed = old & ~op.value, mask = 0;
                unsigned count = 0;
                for (u32 bit = 1; bit <= 0x8000; bit <<= 1)
                    if (changed & bit) {
                        if ((count++ & 1) == 0)
                            mask |= bit;
                    }
                program(b, op.address, old & ~mask);
            }
        }
        op_.reset();
    }
    clear_buffer();
    phase_ = Phase::idle;
    mode_ = Mode::array;
    toggle_ = false;
}
} // namespace emu98
