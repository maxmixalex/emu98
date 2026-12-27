#pragma once
#include <cstdint>
#include <vector>
#include <optional>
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
    // Channel and nominal 10-bit code at 1.50 V per cell. Zero disables
    // the control on boards without a known battery sense circuit.
    std::uint8_t battery_channel = 0;
    std::uint16_t battery_adc = 0;
    bool color_lcd = false;
    // Zero means only the populated physical array is decoded.
    std::uint32_t ram_decode_bytes = 0, flash_decode_bytes = 0;
    std::string_view product_name{};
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
                                         1,
                                         0,
                                         true,
                                         2,
                                         567};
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
                                            0x8c,
                                            true,
                                            2,
                                            576};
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
// Explicit board candidates, separate from qualified monochrome profiles.
inline constexpr MachineProfile cg10 = [] {
    auto p = gii_sh4a;
    p.id = "cg10";
    p.product_name = "fx-CG10";
    p.flash_bytes = 0x2000000;
    p.ram_bytes = 0x200000;
    p.sector_bytes = 0x20000;
    p.boot_bytes = p.signature_offset = 0x20000;
    p.color_lcd = true;
    p.ram_decode_bytes = p.flash_decode_bytes = 0x4000000;
    return p;
}();
inline constexpr MachineProfile cg20 = [] {
    auto p = cg10;
    p.id = "cg20";
    p.product_name = "fx-CG20";
    return p;
}();
inline constexpr MachineProfile cg50 = [] {
    auto p = cg10;
    p.id = "cg50";
    p.product_name = "fx-CG50";
    p.ram_base = 0x0c000000;
    p.ram_bytes = 0x800000;
    p.ram_decode_bytes = p.flash_decode_bytes = 0;
    p.model_ips = 45'000'000;
    return p;
}();
// CG100 / Graph Math+ with the original RGB565 panel. Keep the keyboard,
// snapshot identity and stock OS services distinct from the CG50.
inline constexpr MachineProfile cg100 = [] {
    auto p = cg50;
    p.id = "cg100";
    p.product_name = "fx-CG100";
    return p;
}();
// Regional products share the board and keyboard but have independent
// snapshot identities. Selecting a product never rewrites a supplied flash.
constexpr MachineProfile cg_variant(MachineProfile board, std::string_view id,
                                    std::string_view name) {
    board.id = id;
    board.product_name = name;
    return board;
}
inline constexpr auto cg20au = cg_variant(cg20, "cg20au", "fx-CG20AU");
inline constexpr auto cg20cn = cg_variant(cg20, "cg20cn", "fx-CG20CN");
inline constexpr auto cg50au = cg_variant(cg50, "cg50au", "fx-CG50AU");
inline constexpr auto graph90e = cg_variant(cg50, "graph90e", "Graph 90+E");
inline constexpr auto graphmathplus = cg_variant(cg100, "graphmathplus", "GRAPH MATH+");
inline constexpr auto fx1au = cg_variant(cg100, "fx1au", "fx-1AU GRAPH");
constexpr bool is_cg100_family(std::string_view id) noexcept {
    return id == cg100.id || id == graphmathplus.id || id == fx1au.id;
}
std::span<const MachineProfile> cg_research_profiles() noexcept;
// Hints require matching boot and OS product descriptors. They never select
// hardware without confirmation or make a ROM eligible for admission.
std::string_view cg_product_hint(std::span<const std::uint8_t> image) noexcept;
void initialize_cg_fixture(std::span<std::uint8_t> image, std::string_view model);
// Observed in five stock GIII firmware prefixes. These are firmware boundaries,
// not a claim about the missing storage region or executable board geometry.
inline constexpr std::uint32_t giii_boot_bytes = 0x10000;
inline constexpr std::uint32_t giii_firmware_bytes = 0x3b0000;
// Keep the serialized profile ID stable. Only a validated retail descriptor
// selects the board, input straps and NOR identification at open time.
inline constexpr MachineProfile giii_sh4a_research = [] {
    auto profile = gii_sh4a;
    profile.id = "giii-sh4a-research";
    profile.soc = "SH7305 (GIII)";
    profile.flash_bytes = 0x800000;
    profile.model_ips = 59'000'000;
    profile.port_q_inputs = 0;
    return profile;
}();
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
MachineProfile board_defaults(MachineProfile model, std::span<const std::uint8_t> image) noexcept;
enum class BoardVariant : std::uint8_t { generic_gii, graph35e, graph75e, graph35e2, fd10_pro };
BoardVariant identify_board(std::span<const std::uint8_t> image) noexcept;
enum class RomChecksumStatus : std::uint8_t { unknown, valid, mismatch };
inline constexpr std::size_t fd10_firmware_bytes = 0x260000;
constexpr bool legacy_prefix_size(std::size_t size) {
    return size == 0x250000 || size == fd10_firmware_bytes || size == 0x270000;
}
// Recover only the absent erased tail of a boot + checksum-valid OS archive.
std::vector<std::uint8_t> expand_legacy_prefix(std::span<const std::uint8_t> image);

struct RomIdentity {
    // The OS may be a cross-flash. Keep its capability separate from
    // the slot on the board described by the boot block.
    std::optional<bool> boot_sd_slot;
    std::optional<bool> sd_slot() const noexcept {
        if (boot_sd_slot)
            return boot_sd_slot;
        if (sd_known || sd_enabled)
            return sd_enabled;
        return {};
    }
    bool sd_enabled = false;
    bool sd_known = false;
    std::string sha256, boot_sha256, os_sha256;
    std::string_view profile_id;
    std::string os_version;
    std::string serial_number;
    std::string boot_hardware_id, os_hardware_id, boot_date, observed_board_code;
    std::uint32_t image_bytes = 0;
    RomRegion region = RomRegion::unknown;
    BoardVariant board = BoardVariant::generic_gii;
    // GIII requires both native checksums in addition to a retail descriptor.
    RomChecksumStatus boot_checksum = RomChecksumStatus::unknown;
    RomChecksumStatus os_checksum = RomChecksumStatus::unknown;
    std::uint32_t observed_signature_offset = 0;
    bool exact_reference = false;
    // reference_os means the exact 2.05 reference fingerprint, not every identified OS.
    bool reference_bootcode = false, reference_os = false;
    bool giii_firmware_valid() const noexcept {
        return profile_id == giii_sh4a_research.id && !observed_board_code.empty() &&
               !os_version.empty() && boot_checksum == RomChecksumStatus::valid &&
               os_checksum == RomChecksumStatus::valid;
    }
    bool known_firmware() const noexcept {
        return reference_bootcode && (reference_os || os_version == "02.02.0201");
    }
};
// A size/signature match is only a candidate, not proof of model or OS compatibility.
RomIdentity identify_rom(std::span<const std::uint8_t> image);
RomIdentity identify_cg_rom(std::span<const std::uint8_t> image, const MachineProfile& profile);
// Validated stock SH3 boot/OS pairs; mutable storage is excluded.
struct Sh3Firmware {
    std::string_view profile_id, boot_sha256, os_sha256, os_version;
    std::uint32_t idle_pc;
};
const Sh3Firmware* qualified_sh3_firmware(const RomIdentity& identity) noexcept;
} // namespace emu98
