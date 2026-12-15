#pragma once
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace emu98 {
// Stable identities are independent of filenames, product labels and OS versions.
enum class CpuArchitecture : std::uint8_t { sh4a, sh3 };
struct MachineProfile {
    std::string_view id;
    std::uint32_t flash_bytes, ram_base, ram_bytes, sector_bytes, reset_pc;
    std::uint64_t model_ips;
    CpuArchitecture architecture;
    std::string_view soc;
    std::uint32_t boot_bytes, signature_offset, ilram_bytes, ocram_bytes, xyram_bytes;
    // External Port Q levels for the virtual GII board; Q0 high is experimentally qualified.
    std::uint8_t port_q_inputs = 0;
    // SH3 board identification straps (PE7, PE3, PE2), not output latches.
    std::uint8_t port_e_inputs = 0;
    bool execution_supported = true;
};
inline constexpr MachineProfile gii_sh4a{"gii-sh4a-experimental",
                                         0x400000,
                                         0x08000000,
                                         0x80000,
                                         0x10000,
                                         0xa0000000,
                                         30'000'000,
                                         CpuArchitecture::sh4a,
                                         "SH7305",
                                         0x10000,
                                         0x10000,
                                         0x4000,
                                         0x200000,
                                         0x210000,
                                         1};
// Explicit boot-research model; it is not a qualified desktop machine.
inline constexpr MachineProfile fx_sh3_boot{"fx-sh3-boot-experimental",
                                            0x400000,
                                            0x08000000,
                                            0x80000,
                                            0x10000,
                                            0xa0000000,
                                            14'745'600,
                                            CpuArchitecture::sh3,
                                            "SH7337",
                                            0x10000,
                                            0x10000,
                                            0x4000,
                                            0,
                                            0,
                                            0,
                                            0x8c};
inline constexpr MachineProfile fx_sh3_gii_boot = [] {
    auto profile = fx_sh3_boot;
    profile.id = "fx-sh3-gii-experimental";
    profile.soc = "SH7355";
    profile.port_e_inputs = 0x0c;
    return profile;
}();
inline constexpr MachineProfile fx_sh3_slim_boot = [] {
    auto profile = fx_sh3_boot;
    profile.id = "fx-sh3-slim-experimental";
    profile.soc = "SH7337 (Slim)";
    profile.port_e_inputs = 0x80;
    return profile;
}();
// Observed in five stock GIII firmware prefixes. These are firmware boundaries,
// not a claim about the missing storage region or executable board geometry.
inline constexpr std::uint32_t giii_boot_bytes = 0x10000;
inline constexpr std::uint32_t giii_firmware_bytes = 0x3b0000;
// Research-only 8 MiB intake profile. Boot/OS placement is observed; the
// executable board geometry, reset and clock parameters remain unqualified.
inline constexpr MachineProfile giii_sh4a_research{"giii-sh4a-research",
                                                   0x800000,
                                                   0,
                                                   0,
                                                   0,
                                                   0,
                                                   0,
                                                   CpuArchitecture::sh4a,
                                                   "SH7305 (candidate)",
                                                   giii_boot_bytes,
                                                   giii_boot_bytes,
                                                   0,
                                                   0,
                                                   0,
                                                   0,
                                                   0,
                                                   false};
bool has_sh3_boot_layout(std::span<const std::uint8_t> image) noexcept;
std::span<const MachineProfile> machine_profiles() noexcept;
const MachineProfile& find_profile(std::string_view id);
bool matches_profile(std::span<const std::uint8_t> image, const MachineProfile& profile);
// These checks identify known firmware regions independently of mutable storage.
bool matches_reference_bootcode(std::span<const std::uint8_t> image);
bool matches_reference_os(std::span<const std::uint8_t> image);
// Model hints are descriptive only: shared or upgraded firmware may not
// identify the physical product. They never participate in core admission.
enum class RomRegion : std::uint8_t { unknown, international, france, australia, singapore };
enum class BoardVariant : std::uint8_t { generic_gii, graph35e, graph75e, graph35e2 };
BoardVariant identify_board(std::span<const std::uint8_t> image) noexcept;
enum class RomChecksumStatus : std::uint8_t { unknown, valid, mismatch };
struct RomIdentity {
    std::string sha256, boot_sha256, os_sha256;
    std::string_view profile_id;
    std::string os_version;
    std::string boot_hardware_id, os_hardware_id, boot_date, observed_board_code;
    std::uint32_t image_bytes = 0;
    RomRegion region = RomRegion::unknown;
    BoardVariant board = BoardVariant::generic_gii;
    // Observational native additive checks; never used to admit or alter a ROM.
    RomChecksumStatus boot_checksum = RomChecksumStatus::unknown;
    RomChecksumStatus os_checksum = RomChecksumStatus::unknown;
    std::uint32_t observed_signature_offset = 0;
    bool exact_reference = false;
    // reference_os means the exact 2.05 reference fingerprint, not every identified OS.
    bool reference_bootcode = false, reference_os = false;
    bool known_firmware() const noexcept {
        return reference_bootcode && (reference_os || os_version == "02.02.0201");
    }
};
// A size/signature match is only a candidate, not proof of model or OS compatibility.
RomIdentity identify_rom(std::span<const std::uint8_t> image);
// Validated stock SH3 boot/OS pairs; mutable storage is excluded.
struct Sh3Firmware {
    std::string_view profile_id, boot_sha256, os_sha256, os_version;
    std::uint32_t idle_pc;
};
const Sh3Firmware* qualified_sh3_firmware(const RomIdentity& identity) noexcept;
} // namespace emu98
