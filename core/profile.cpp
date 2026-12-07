#include "emu98/machine.hpp"

#include <algorithm>
#include <array>

namespace emu98 {
namespace {
constexpr std::array profiles{gii_sh4a};
constexpr std::string_view reference_digest =
    "d1b3380c6b6df5952646df3e96861dd76f361e8eea36a16d5c2a0c5465cdd9ac";
} // namespace

std::span<const MachineProfile> machine_profiles() noexcept {
    return profiles;
}
const MachineProfile& find_profile(std::string_view id) {
    const auto it = std::ranges::find(profiles, id, &MachineProfile::id);
    if (it == profiles.end())
        throw Fault("Unsupported machine profile: " + std::string(id));
    return *it;
}
bool matches_profile(std::span<const u8> image, const MachineProfile& profile) {
    constexpr std::string_view signature = "CASIOWIN";
    if (image.size() != profile.flash_bytes ||
        u64(profile.signature_offset) + signature.size() > image.size())
        return false;
    return std::string_view(reinterpret_cast<const char*>(image.data() + profile.signature_offset),
                            signature.size()) == signature;
}
RomIdentity identify_rom(std::span<const u8> image) {
    RomIdentity result;
    result.sha256 = sha256(image);
    for (const auto& profile : profiles) {
        if (matches_profile(image, profile)) {
            result.profile_id = profile.id;
            result.exact_reference = result.sha256 == reference_digest;
            return result;
        }
    }
    throw Fault("No supported machine profile matches the flash size and signature");
}
} // namespace emu98
