#pragma once
#include "emu98/profile.hpp"
#include "emu98/types.hpp"

#include <optional>
#include <type_traits>
#include <vector>

namespace emu98 {
// Physical array mapping by machine profile. No CPU, MMIO, Qt,
// filesystem or wall-clock dependency. Machine owns translation and device routing.
class MemoryBus {
  public:
    MemoryBus(std::span<const u8> image, const MachineProfile& profile)
        : flash_(copy_flash(image, profile)), ram_(profile.ram_bytes), ilram_(profile.ilram_bytes),
          ocram_(profile.ocram_bytes), xyram_(profile.xyram_bytes), ram_base_(profile.ram_base),
          architecture_(profile.architecture) {}

    std::span<const u8> flash_image() const noexcept {
        return flash_;
    }

    static void check_width(unsigned width) {
        if (width != 1 && width != 2 && width != 4)
            throw Fault("invalid bus width");
    }

    static constexpr u32 physical(u32 address) noexcept {
        return address & 0x1fffffff;
    }

    std::optional<u32> read_ram(u32 address, unsigned width) const {
        check_width(width);
        const auto bytes = mapped_ram(*this, address, width);
        if (bytes.empty())
            return std::nullopt;
        return read_be(bytes);
    }

    bool write_ram(u32 address, unsigned width, u32 value) {
        check_width(width);
        auto bytes = mapped_ram(*this, address, width);
        if (bytes.empty())
            return false;
        for (unsigned i = 0; i < width; ++i)
            bytes[i] = u8(value >> (8 * (width - i - 1)));
        return true;
    }

    std::optional<u32> peek(u32 address, unsigned width) const {
        if (const auto value = read_ram(address, width))
            return value;
        const auto offset = physical(address);
        if (address < 0xe0000000 && inside(offset, 0, flash_.size(), width))
            return read_be(std::span<const u8>(flash_).subspan(offset, width));
        return std::nullopt;
    }

    std::optional<u16> fetch_ram(u32 offset) const {
        if (!inside(offset, ram_base_, ram_.size(), 2))
            return std::nullopt;
        const auto i = offset - ram_base_;
        return u16((u16(ram_[i]) << 8) | ram_[i + 1]);
    }

  private:
    friend class Machine;
    friend class SnapshotCodec;
    static std::vector<u8> copy_flash(std::span<const u8> image, const MachineProfile& profile) {
        if (image.size() != profile.flash_bytes)
            throw Fault("Invalid physical flash size");
        return {image.begin(), image.end()};
    }

    static u32 read_be(std::span<const u8> bytes) noexcept {
        u32 value = 0;
        for (auto byte : bytes)
            value = (value << 8) | byte;
        return value;
    }

    std::vector<u8> flash_, ram_, ilram_, ocram_, xyram_;
    u32 ram_base_;
    CpuArchitecture architecture_;

    static bool inside(u32 address, u32 base, std::size_t size, unsigned width) noexcept {
        return address >= base && u64(address - base) + width <= size;
    }

    template <class Self>
    static auto mapped_ram(Self& self, u32 address, unsigned width)
        -> std::span<std::conditional_t<std::is_const_v<Self>, const u8, u8>> {
        using Byte = std::conditional_t<std::is_const_v<Self>, const u8, u8>;
        const auto slice = [width](std::span<Byte> bytes, u32 offset) {
            if (u64(offset) + width > bytes.size())
                throw Fault("array access crosses a mapped region");
            return bytes.subspan(offset, width);
        };
        if (self.architecture_ == CpuArchitecture::sh3) {
            if (address < 0xe0000000) {
                const auto offset = physical(address);
                if (inside(offset, 0x05600000, self.ilram_.size(), width))
                    return slice(self.ilram_, offset - 0x05600000);
                if (inside(offset, self.ram_base_, self.ram_.size(), width))
                    return slice(self.ram_, offset - self.ram_base_);
            }
            return {};
        }
        if (address >= 0xe0000000) {
            if (inside(address, 0xfd800000, 0x10000, width))
                return slice(self.ilram_, (address - 0xfd800000) & 0x3fff);
            if (inside(address, 0xe5000000, self.xyram_.size(), width))
                return slice(self.xyram_, address - 0xe5000000);
            if (inside(address, 0xfe200000, self.ocram_.size(), width))
                return slice(self.ocram_, address - 0xfe200000);
        } else {
            const auto offset = physical(address);
            if (inside(offset, self.ram_base_, self.ram_.size(), width))
                return slice(self.ram_, offset - self.ram_base_);
        }
        return {};
    }
};
} // namespace emu98
