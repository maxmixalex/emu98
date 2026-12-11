#include "emu98/machine.hpp"

#include <algorithm>
#include <array>

namespace emu98 {
namespace {
constexpr std::array profiles{gii_sh4a, fx_sh3_boot, fx_sh3_gii_boot, fx_sh3_slim_boot};
constexpr std::string_view reference_digest =
    "d1b3380c6b6df5952646df3e96861dd76f361e8eea36a16d5c2a0c5465cdd9ac";
constexpr std::string_view boot_digest =
    "3d2d463ad7bd912e9a87b9303ad59f2ac610259273ae592996f0b288aa29a837";
constexpr std::string_view os_digest =
    "21e8993c44dab771fe8eafe57792461f83f70471607e4485806bcb8b63cf91da";
constexpr std::string_view legacy_os_digest =
    "36455f06a633bcc5eb87ffcc6c25971e811e05b0ae7a92f1b5bac8b53efaacee";
constexpr std::size_t os_bytes = 0x240000;
// Native information records contain an 8-byte Gy identifier, four zero
// bytes, then the vendor/processor string. A standalone string inside an
// application or a user's storage is not model metadata. Ambiguous records
// in the same region are deliberately discarded.
std::string hardware_id(std::span<const u8> bytes) {
    const std::string_view region(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    std::string result;
    constexpr std::string_view marker("\0\0\0\0RENESAS SH", 14);
    for (auto at = region.find("Gy"); at != std::string_view::npos;
         at = region.find("Gy", at + 2)) {
        if (region.size() - at < 8 + marker.size() ||
            region.substr(at + 8, marker.size()) != marker)
            continue;
        const auto id = region.substr(at, 8);
        if (!id.starts_with("Gy362") && !id.starts_with("Gy363") && !id.starts_with("Gy490"))
            continue;
        if (id.substr(5) != "000" && id.substr(5) != "006" && id.substr(5) != "007" &&
            id.substr(5) != "00F")
            continue;
        if (!result.empty() && result != id)
            return {};
        result = id;
    }
    return result;
}
std::string boot_date(std::span<const u8> image) {
    constexpr std::size_t offset = 0xffb0, length = 14;
    if (image.size() < offset + length)
        return {};
    const std::string_view date(reinterpret_cast<const char*>(image.data() + offset), length);
    for (std::size_t i = 0; i < date.size(); ++i) {
        const bool dot = i == 4 || i == 9;
        if (dot ? date[i] != '.' : date[i] < '0' || date[i] > '9')
            return {};
    }
    if (!date.starts_with("20"))
        return {};
    return std::string(date);
}
RomRegion board_region(std::span<const u8> image) {
    constexpr std::string_view marker = "CASIOABS";
    if (image.size() < 0x338 + marker.size() ||
        std::string_view(reinterpret_cast<const char*>(image.data() + 0x338), marker.size()) !=
            marker)
        return RomRegion::unknown;
    // The native 2.xx GlibGetOSVersionInfo BIOS descriptor uses these
    // region straps. The region is not itself an exact model identifier.
    if (image[0x303] == 'E')
        return RomRegion::australia;
    if (image[0x305] == 0x55)
        return RomRegion::france;
    if (image[0x305] == 0x99)
        return RomRegion::singapore;
    if (image[0x305] == 0xaa)
        return RomRegion::international;
    return RomRegion::unknown;
}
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
bool has_sh3_boot_layout(std::span<const u8> image) noexcept {
    // Reset code in both known SH3 generations contains the SH3 standby,
    // cache control and RTC register literals, unlike the SH7305 reset code.
    // Restrict to boot instructions/literal pool; OS protocol IDs are shared.
    if (image.size() < 0x200)
        return false;
    const auto prefix = image.first(0x200);
    const auto has = [&](std::array<u8, 4> bytes) {
        for (std::size_t offset = 0; offset + bytes.size() <= prefix.size(); offset += 4)
            if (std::ranges::equal(prefix.subspan(offset, bytes.size()), bytes))
                return true;
        return false;
    };
    return has({0xff, 0xff, 0xff, 0x82}) && has({0xff, 0xff, 0xff, 0xec}) &&
           has({0xff, 0xff, 0xfe, 0xc0});
}
bool matches_profile(std::span<const u8> image, const MachineProfile& profile) {
    constexpr std::string_view signature = "CASIOWIN";
    if (image.size() != profile.flash_bytes ||
        u64(profile.signature_offset) + signature.size() > image.size())
        return false;
    return std::string_view(reinterpret_cast<const char*>(image.data() + profile.signature_offset),
                            signature.size()) == signature &&
           (has_sh3_boot_layout(image) == (profile.architecture == CpuArchitecture::sh3));
}
bool matches_reference_bootcode(std::span<const u8> image) {
    return image.size() == gii_sh4a.flash_bytes &&
           sha256(image.first(gii_sh4a.boot_bytes)) == boot_digest;
}
bool matches_reference_os(std::span<const u8> image) {
    return image.size() == gii_sh4a.flash_bytes &&
           sha256(image.subspan(gii_sh4a.boot_bytes, os_bytes)) == os_digest;
}
BoardVariant identify_board(std::span<const u8> image) noexcept {
    if (image.size() != gii_sh4a.flash_bytes || board_region(image) != RomRegion::france)
        return BoardVariant::generic_gii;
    const std::string_view code(reinterpret_cast<const char*>(image.data() + 0x300), 4);
    // 801A/801B (Graph 35+E) and 802A (Graph 75+E) were observed in
    // checksum-valid historical 02.xx archive boot descriptors.
    const bool prefix =
        image[0x304] == 0 && image[0x305] == 0x55 && image[0x306] == 0xff && image[0x307] == 0xff;
    if (prefix && (code == "801A" || code == "801B") && image[0x337] == 2)
        return BoardVariant::graph35e;
    if (prefix && code == "802A" && image[0x337] == 1)
        return BoardVariant::graph75e;
    return BoardVariant::generic_gii;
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
        result.boot_hardware_id = hardware_id(image.first(profile.boot_bytes));
        result.os_hardware_id = hardware_id(image.subspan(profile.boot_bytes, os_bytes));
        if (profile.architecture == CpuArchitecture::sh3 && !result.boot_hardware_id.empty()) {
            // Processor hints are meaningful only after the SH3 reset-layout check.
            // SH4A images can contain the same legacy processor string.
            const std::string_view boot(reinterpret_cast<const char*>(image.data()),
                                        profile.boot_bytes);
            std::string record = result.boot_hardware_id;
            record.append("\0\0\0\0RENESAS SH", 14);
            if (boot.find(record + "735501") != std::string_view::npos &&
                boot.find(record + "733701") == std::string_view::npos)
                result.profile_id = fx_sh3_gii_boot.id;
        }
        result.boot_date = boot_date(image);
        result.region = board_region(image);
        result.board = identify_board(image);
        if (result.reference_os)
            result.os_version = "02.05.0201";
        else if (result.os_sha256 == legacy_os_digest)
            result.os_version = "02.02.0201";
        return result;
    }
    throw Fault("No supported machine profile matches the flash size and signature");
}
} // namespace emu98
