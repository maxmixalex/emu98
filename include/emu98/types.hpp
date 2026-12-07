#pragma once
#include <cstdint>
#include <stdexcept>

namespace emu98 {
using u8 = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;
using u64 = std::uint64_t;
struct MmuFault {
    u32 va, code, vector;
};
struct Fault : std::runtime_error {
    using runtime_error::runtime_error;
};
} // namespace emu98
