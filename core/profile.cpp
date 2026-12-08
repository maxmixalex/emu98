#include "emu98/machine.hpp"

#include <algorithm>
#include <array>

namespace emu98 {
namespace {
constexpr std::array profiles{gii_sh4a};
constexpr std::string_view reference_digest =
    "d1b3380c6b6df5952646df3e96861dd76f361e8eea36a16d5c2a0c5465cdd9ac";
constexpr std::string_view boot_digest =
    "3d2d463ad7bd912e9a87b9303ad59f2ac610259273ae592996f0b288aa29a837";
constexpr std::string_view os_digest =
    "21e8993c44dab771fe8eafe57792461f83f70471607e4485806bcb8b63cf91da";
constexpr std::string_view legacy_os_digest =
    "36455f06a633bcc5eb87ffcc6c25971e811e05b0ae7a92f1b5bac8b53efaacee";
constexpr std::size_t os_bytes = 0x240000;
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
bool matches_reference_bootcode(std::span<const u8> image) {
    return image.size() == gii_sh4a.flash_bytes &&
           sha256(image.first(gii_sh4a.boot_bytes)) == boot_digest;
}
bool matches_reference_os(std::span<const u8> image) {
    return image.size() == gii_sh4a.flash_bytes &&
           sha256(image.subspan(gii_sh4a.boot_bytes, os_bytes)) == os_digest;
}
RomIdentity identify_rom(std::span<const u8> image) {
    for (const auto& profile : profiles) {
        if (!matches_profile(image, profile))
            continue;
        RomIdentity result;
        result.profile_id = profile.id;
        result.sha256 = sha256(image);
        result.boot_sha256 = sha256(image.first(profile.boot_bytes));
        result.os_sha256 = sha256(image.subspan(profile.boot_bytes, os_bytes));
        result.exact_reference = result.sha256 == reference_digest;
        result.reference_bootcode = result.boot_sha256 == boot_digest;
        result.reference_os = result.os_sha256 == os_digest;
        if (result.reference_os)
            result.os_version = "02.05.0201";
        else if (result.os_sha256 == legacy_os_digest)
            result.os_version = "02.02.0201";
        return result;
    }
    throw Fault("No supported machine profile matches the flash size and signature");
}
} // namespace emu98
