#pragma once
#include "emu98/types.hpp"
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace emu98 {
// Timing is in model cycles. Identification and geometry are explicitly supplied
// captures, not inferred chip identities. Single bank, x16 command model.
struct NorIdentification {
    std::string source;
    std::vector<std::uint8_t> cfi;                     // low bytes, starting at word 0x10
    std::map<std::uint32_t, std::uint16_t> autoselect; // word addresses
    std::vector<std::uint32_t> protected_sectors;      // byte addresses
};
struct NorProfile {
    std::uint64_t program_cycles = 64, erase_cycles = 4096;
    std::optional<NorIdentification> identification;
    // Zero selects the explicit legacy per-word and per-sector costs.
    std::uint32_t gl064s_hz = 0;
    void use_gl064s_timings(std::uint32_t model_hz);
    std::uint64_t write_time(std::size_t words) const;
    std::uint64_t erase_time(std::uint32_t bytes) const;
};
enum class CutOutcome : std::uint8_t { unchanged, partial, complete };
struct NorStatus {
    bool busy = false;
    std::string mode = "array", operation;
    std::uint32_t offset = 0;
    std::uint64_t remaining = 0, programs = 0, erases = 0, rejected = 0;
};
// Only command decoder rejections are non-fatal on cache evictions.
struct NorCommandRejected final : Fault {
    using Fault::Fault;
};
class TimedNor {
  public:
    explicit TimedNor(NorProfile profile, std::uint32_t capacity = 0x400000);
    const NorProfile& profile() const {
        return profile_;
    }
    std::uint32_t read(std::span<std::uint8_t> flash, std::uint32_t addr, unsigned width,
                       std::uint64_t now);
    void write(std::span<std::uint8_t> flash, std::uint32_t addr, unsigned width,
               std::uint32_t value, std::uint64_t now);
    void advance(std::span<std::uint8_t> flash, std::uint64_t now);
    void cut(std::span<std::uint8_t> flash, std::uint64_t now, CutOutcome outcome);
    std::uint64_t deadline() const;
    NorStatus status(std::uint64_t now) const;
    bool array_idle() const noexcept {
        return !op_ && phase_ == Phase::idle && mode_ == Mode::array;
    }

  private:
    friend class SnapshotCodec;
    enum class Phase : std::uint8_t {
        idle,
        unlock1,
        unlock2,
        program,
        erase1,
        erase2,
        erase3,
        bypass,
        bypass_program,
        bypass_exit,
        buffer_count,
        buffer_load,
        buffer_confirm
    };
    enum class Mode : std::uint8_t { array, cfi, autoselect };
    struct Region {
        std::uint32_t start, end, size;
    };
    struct Op {
        bool erase;
        std::uint32_t address, size, value;
        std::uint64_t end;
    };
    struct BufferWord {
        std::uint32_t address;
        std::uint16_t value;
    };
    NorProfile profile_;
    Phase phase_ = Phase::idle;
    Mode mode_ = Mode::array;
    std::optional<Op> op_;
    std::vector<Region> regions_;
    std::uint32_t buffer_sector_ = 0, buffer_remaining_ = 0;
    std::vector<BufferWord> buffer_words_;
    bool toggle_ = false;
    std::uint64_t programs_ = 0, erases_ = 0, rejected_ = 0;
    std::pair<std::uint32_t, std::uint32_t> sector(std::uint32_t address) const;
    bool protected_at(std::uint32_t address) const;
    std::uint32_t buffer_bytes() const noexcept;
    bool buffer_loading() const noexcept {
        return phase_ == Phase::buffer_count || phase_ == Phase::buffer_load ||
               phase_ == Phase::buffer_confirm;
    }
    void clear_buffer() noexcept;
    [[noreturn]] void reject(const std::string& reason);
};
} // namespace emu98
