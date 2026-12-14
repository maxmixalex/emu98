#pragma once
#include "emu98/types.hpp"
#include <array>
#include <span>

namespace emu98::detail {
struct MscInterface {
    u8 configuration, interface_number, out_endpoint, in_endpoint;
};
MscInterface parse_msc_configuration(std::span<const u8> data);
std::array<u8, 31> make_msc_cbw(u32 tag, u32 bytes, std::span<const u8> cdb,
                                bool data_out = false);
void validate_msc_csw(std::span<const u8> csw, u32 tag, u32 requested, u32 received);
} // namespace emu98::detail
