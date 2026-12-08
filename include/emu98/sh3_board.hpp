#pragma once
#include "emu98/nor.hpp"
#include "emu98/sh3_reference_system.hpp"

#include <array>
#include <optional>
#include <span>
#include <vector>

namespace emu98 {
// Original T6K11 command family, not the later R8/R10 controller variant.
// GRAM includes four hidden pages and a separate icon row. The exported frame
// is the logical 128x64 viewport, not an analog simulation of the glass.
class Sh3Lcd {
  public:
    static constexpr u32 select = 0xb4000000, data = 0xb4010000;
    static constexpr unsigned width = 128, height = 64;
    using Frame = std::array<u8, width * height / 8>;
    u8 status() const noexcept;
    void select_register(u8 value) noexcept;
    u8 read_data();
    void write_data(u8 value);
    Frame frame() const noexcept;
    u64 writes() const noexcept {
        return writes_;
    }

  private:
    static constexpr unsigned pages = 20;
    std::array<u8, 65 * pages> gram_{};
    std::array<u8, 16> control_{};
    unsigned row_ = 0, col_ = 0, reg_ = 0, counter_ = 3, scroll_ = 0;
    u64 writes_ = 0;
    void advance_address() noexcept;
};

// Explicit, experimental fx-9860G-era physical map. No automatic identification,
// speculative register stubs, or writes to host files. With no captured NOR
// geometry the flash is immutable; an explicit profile enables an in-memory copy.
class Sh3BoardMemory {
  public:
    static constexpr u32 flash_bytes = 0x400000, ram_base = 0x08000000, ram_bytes = 0x80000;
    explicit Sh3BoardMemory(std::span<const u8> image,
                            std::optional<NorProfile> nor = std::nullopt);
    u32 read(u32 address, unsigned width);
    void write(u32 address, unsigned width, u32 value);
    void advance(u64 clocks);
    std::span<const u8> flash_image() const noexcept {
        return flash_;
    }
    const Sh3Lcd& lcd() const noexcept {
        return lcd_;
    }
    u64 clocks() const noexcept {
        return clocks_;
    }

  private:
    std::vector<u8> flash_, ram_;
    std::optional<TimedNor> nor_;
    Sh3Lcd lcd_;
    u64 clocks_ = 0;
};

class Sh3Board {
  public:
    explicit Sh3Board(std::span<const u8> image, std::optional<NorProfile> nor = std::nullopt,
                      u32 peripheral_hz = 0);
    Sh3Board(const Sh3Board&) = delete;
    Sh3Board& operator=(const Sh3Board&) = delete;
    Sh3ReferenceSystem<Sh3BoardMemory>& system() noexcept {
        return system_;
    }
    const Sh3BoardMemory& memory() const noexcept {
        return memory_;
    }
    // Explicit clock intervals, not inferred real hardware clock ratios.
    void step(u64 clocks);

  private:
    Sh3BoardMemory memory_;
    Sh3ReferenceSystem<Sh3BoardMemory> system_;
};
} // namespace emu98
