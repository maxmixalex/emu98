#include "emu98/machine.hpp"

#include <algorithm>
#include <array>
#include <numeric>

namespace emu98 {
namespace {
constexpr std::array profiles{gii_sh4a, fx_sh3_boot, fx_sh3_gii_boot, fx_sh3_slim_boot,
                              giii_sh4a_research};
// A marker alone is provisional intake evidence, not a board identity.
bool signature_at(std::span<const u8> image, u32 offset) {
    constexpr std::string_view signature = "CASIOWIN";
    return u64(offset) + signature.size() <= image.size() &&
           std::string_view(reinterpret_cast<const char*>(image.data() + offset),
                            signature.size()) == signature;
}
u32 giii_signature(std::span<const u8> image) {
    for (const u32 offset : {0x10000u, 0x20000u, 0x30000u})
        if (signature_at(image, offset))
            return offset;
    return 0;
}
constexpr std::array cg_profiles{cg10,   cg20,     cg20au, cg20cn,        cg50,
                                 cg50au, graph90e, cg100,  graphmathplus, fx1au};
constexpr std::string_view reference_digest =
    "d1b3380c6b6df5952646df3e96861dd76f361e8eea36a16d5c2a0c5465cdd9ac";
constexpr std::string_view boot_digest =
    "3d2d463ad7bd912e9a87b9303ad59f2ac610259273ae592996f0b288aa29a837";
constexpr std::string_view os_digest =
    "21e8993c44dab771fe8eafe57792461f83f70471607e4485806bcb8b63cf91da";
constexpr std::string_view legacy_os_digest =
    "36455f06a633bcc5eb87ffcc6c25971e811e05b0ae7a92f1b5bac8b53efaacee";
constexpr std::size_t os_bytes = 0x240000;
constexpr Sh3Firmware sh3_firmware[] = {
    {fx_sh3_boot.id, "89ff8789e752d3343e67484ed069efe6eace9f3c7ee02c00b8429700deeafb88",
     "45d83718d835814177a109933987233527b45e951a549b7dc4c8a1a6e02522af", "02.00", 0x8003b414},
    {fx_sh3_gii_boot.id, "f367cb6396d9cca03c4bdaa74f92234f26ac5c4018ce48bcd626e8fb74e3d41c",
     "3966014a22fa8629e3b0d036cf8d6e6cdb34cfe256ce30652e4b0b80a4758112", "02.00", 0x8003de2c},
    {fx_sh3_slim_boot.id, "246e7b6c17da4a93be6b70212203082ee367af82375d5bc62f2ce78af1cf4550",
     "985acbba2cce9e1b3b94e6df0e5c03a11a4d0be0186c8427b6460c245f8cd86d", "02.00", 0x800499dc},
    {fx_sh3_boot.id, "89ff8789e752d3343e67484ed069efe6eace9f3c7ee02c00b8429700deeafb88",
     "abbde966111dc73f15d036464300598ce78c296588ae8a1c3c0d08c879305646", "02.01", 0x8003bdb4},
    {fx_sh3_boot.id, "5030895dfaf543b5a842f3c7c79f0dcbc08ef1f9910f2b18a62d3c8f9ddb986f",
     "7922ce58b188a77c391e471024d6fc6867745781be6496cfa9ce62de1b0c70b7", "02.01", 0x8003bd5c},
    {fx_sh3_gii_boot.id, "f367cb6396d9cca03c4bdaa74f92234f26ac5c4018ce48bcd626e8fb74e3d41c",
     "ad2856f0bc9b1707e50962957b111d67a157914279b09b17a82ca8b589e4f60b", "02.01", 0x8003e8e8},
    {fx_sh3_gii_boot.id, "f367cb6396d9cca03c4bdaa74f92234f26ac5c4018ce48bcd626e8fb74e3d41c",
     "62aab32111efdbebaccda6ce5437296e4337615fef1653863d4c7dfa65a05128", "02.04", 0x8003edd4},
    {fx_sh3_gii_boot.id, "f06a09f8e235b88f956cbd768715dae65f3170be80ab6144dc2d5ae790faf433",
     "a2d016144792cb85ddef58713bafde07aa53b1a44f698737f95d9420b950d286", "02.08", 0x8003edd4},
};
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
bool has_boot_descriptor(std::span<const u8> image) {
    constexpr std::string_view marker = "CASIOABS";
    return image.size() >= 0x340 &&
           std::string_view(reinterpret_cast<const char*>(image.data() + 0x338), marker.size()) ==
               marker;
}
// The high bit on the first model byte is present in the two international
// archive prefixes. Preserve the actual image; normalize only the model hint.
std::string_view giii_board_code(std::span<const u8> image) {
    if (image.size() < giii_boot_bytes || !has_boot_descriptor(image) ||
        (image[0x300] & 0x7f) != '8' || image[0x301] != '3' || image[0x303] != 'A' ||
        image[0x304] != 0 || image[0x306] != 0xff || image[0x307] != 0xff || image[0x337] != 2)
        return {};
    switch (image[0x302]) {
    case '5':
        return "835A";
    case '7':
        return "837A";
    case '8':
        return "838A";
    default:
        return {};
    }
}
bool giii_prefix(std::span<const u8> image) {
    const auto size = image.size();
    return !giii_board_code(image).empty() &&
           (size == giii_boot_bytes || size == giii_firmware_bytes ||
            size == gii_sh4a.flash_bytes || size == giii_sh4a_research.flash_bytes);
}
std::string giii_os_version(std::span<const u8> image) {
    constexpr std::size_t offset = 0x10020, length = 10;
    if (!signature_at(image, giii_boot_bytes) || image.size() < offset + length)
        return {};
    const std::string_view version(reinterpret_cast<const char*>(image.data() + offset), length);
    if (!version.starts_with("03."))
        return {};
    for (std::size_t i = 0; i < version.size(); ++i)
        if (i == 2 || i == 5 ? version[i] != '.' : version[i] < '0' || version[i] > '9')
            return {};
    return std::string(version);
}
RomChecksumStatus checksum_status(std::span<const u8> image, std::size_t offset, u32 sum,
                                  u32 maximum) {
    u32 expected = 0;
    for (const auto byte : image.subspan(offset, 4))
        expected = (expected << 8) | byte;
    if (expected == 0 || expected > maximum)
        return RomChecksumStatus::unknown;
    return expected == sum ? RomChecksumStatus::valid : RomChecksumStatus::mismatch;
}
void inspect_checksums(RomIdentity& identity, std::span<const u8> image,
                       std::size_t os_checksum_offset = 0x24fff8) {
    if (!has_boot_descriptor(image) || identity.boot_date.empty())
        return;
    // Native 2.xx check excludes the board descriptor and factory identity slots.
    const auto boot = std::accumulate(image.begin(), image.begin() + 0x300, u32{0}) +
                      std::accumulate(image.begin() + 0x340, image.begin() + 0xffc0, u32{0});
    identity.boot_checksum = checksum_status(image, 0xfffc, boot, (0x300 + 0xffc0 - 0x340) * 255u);
    if (image.size() < os_checksum_offset + 4)
        return;
    const auto os = std::accumulate(image.begin() + 0x10000,
                                    image.begin() + std::ptrdiff_t(os_checksum_offset), u32{0});
    identity.os_checksum =
        checksum_status(image, os_checksum_offset, os, u32(os_checksum_offset - 0x10000) * 255u);
}
RomRegion board_region(std::span<const u8> image) {
    if (!has_boot_descriptor(image))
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

std::pair<Machine::GiiiResearchBoard, MachineProfile>
Machine::giii_research_model(std::span<const u8> image) {
    struct BoardSpec {
        GiiiResearchBoard board;
        std::string_view code, soc;
        u8 port_q;
    };
    // The first two Q values are from retail diagnostics. For CY837A
    // only Q0-low is confirmed by the stock boot experiment. Q2:1 are
    // provisional and must never be used to reconstruct board identity.
    static constexpr BoardSpec boards[] = {
        {GiiiResearchBoard::graph35e2, "835A", "SH7305 (Graph 35+E II research)", 0b010},
        {GiiiResearchBoard::fx9750giii, "838A", "SH7305 (fx-9750GIII research)", 0b110},
        {GiiiResearchBoard::fx9860giii, "837A", "SH7305 (fx-9860GIII research)", 0b100},
    };
    // Opening, saving and restoring all validate the same native layout.
    // SnapshotCodec independently hashes the full baseline. Avoid computing
    // the inventory's three additional SHA-256 hashes on every fork.
    if (image.size() < giii_firmware_bytes || !giii_prefix(image) || giii_os_version(image).empty())
        throw Fault("Expected a GIII firmware image with a native CASIOWIN 03.xx header");
    const auto* spec = std::ranges::find(boards, giii_board_code(image), &BoardSpec::code);
    RomIdentity identity;
    identity.boot_date = boot_date(image);
    inspect_checksums(identity, image, giii_firmware_bytes - 8);
    if (spec == std::end(boards) || identity.boot_checksum != RomChecksumStatus::valid ||
        identity.os_checksum != RomChecksumStatus::valid)
        throw Fault(
            "GIII research requires matching checksum-valid firmware for the selected board");
    auto model = giii_sh4a_research;
    model.soc = spec->soc;
    model.port_q_inputs = spec->port_q;
    return {spec->board, model};
}

std::span<const MachineProfile> machine_profiles() noexcept {
    return profiles;
}
std::span<const MachineProfile> cg_research_profiles() noexcept {
    return cg_profiles;
}
const MachineProfile& find_profile(std::string_view id) {
    const auto it = std::ranges::find(profiles, id, &MachineProfile::id);
    if (it != profiles.end())
        return *it;
    const auto cg = std::ranges::find(cg_profiles, id, &MachineProfile::id);
    if (cg != cg_profiles.end())
        return *cg;
    throw Fault("Unsupported machine profile: " + std::string(id));
}
namespace {
constexpr std::array<std::size_t, 2> product_offsets{0x300, 0xb5fe80};
struct CgProduct {
    std::string_view code, model;
};
constexpr CgProduct cg_products[] = {
    {"755F", cg20au.id},
    {"810F", cg50au.id},
    {"875", graphmathplus.id},
    {"876", cg100.id},
    {"877", fx1au.id},
    // Matching descriptors on shared international firmware identify a
    // board family, but cannot select a single regional model.
    {"755A", {}},
    {"810A", {}},
};
CgProduct cg_product(std::span<const u8> image) noexcept {
    if (image.size() != cg100.flash_bytes)
        return {};
    for (const auto& product : cg_products) {
        const auto code = product.code;
        if (std::ranges::all_of(product_offsets, [&](std::size_t offset) {
                return image[offset + code.size()] == 0 &&
                       std::ranges::equal(code, image.subspan(offset, code.size()));
            }))
            return product;
    }
    return {};
}
} // namespace
std::string_view cg_product_hint(std::span<const u8> image) noexcept {
    return cg_product(image).model;
}
void initialize_cg_fixture(std::span<u8> image, std::string_view model) {
    // Only the intact, shared 02.20 resource with an erased storage area.
    // Machine::open_image never invokes this opt-in fixture builder.
    if (image.size() != cg100.flash_bytes ||
        sha256(image) != "2032107b759025abe7b0117b0e9a38ef422cf470565543d980b93bc3bda44a59")
        throw Fault("Expected the unmodified shared CG 02.20 updater with erased storage");
    for (const auto& [code, id] : cg_products) {
        if (id != model || !is_cg100_family(id))
            continue;
        for (const auto offset : product_offsets)
            std::ranges::copy(code, image.begin() + offset);
        return;
    }
    throw Fault("Expected cg100, graphmathplus or fx1au");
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
    if (profile.id == giii_sh4a_research.id)
        return giii_prefix(image) ||
               (image.size() == profile.flash_bytes && giii_signature(image) != 0);
    if (image.size() != profile.flash_bytes || !giii_board_code(image).empty())
        return false;
    return signature_at(image, profile.signature_offset) &&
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
static bool os_descriptor(std::span<const u8> image, std::size_t end) {
    return image.size() >= end &&
           std::string_view(reinterpret_cast<const char*>(image.data() + end - 0xe8), 8) ==
               "CASIOABS";
}
// CASIOBLOCK has a three-digit product ID, region and SD flag. The first
// byte may have its high bit set. Do not limit detection to CY49x boards.
static std::optional<bool> sd_capability(std::span<const u8> image, RomIdentity& identity) {
    const auto read = [&](std::size_t offset) -> std::optional<bool> {
        const auto code = image.subspan(offset, 5);
        const auto digit = [](int value) { return value >= '0' && value <= '9'; };
        if (!digit(code[0] & 0x7f) || !digit(code[1]) || !digit(code[2]) || code[3] < 'A' ||
            code[3] > 'Z' || (code[4] != 0 && code[4] != 0xff))
            return {};
        // The Australian 365E OS uses erased padding here and has no slot.
        return code[3] != 'E' && code[4] == 0xff;
    };
    if (has_boot_descriptor(image))
        identity.boot_sd_slot = read(0x300);
    // Keep the guest flag for tools that inspect the installed OS.
    for (const auto end : {0x250000u, 0x270000u}) {
        if (os_descriptor(image, end))
            if (const auto flag = read(end - 0x120))
                return flag;
    }
    return identity.boot_sd_slot;
}

MachineProfile board_defaults(MachineProfile model, std::span<const u8> image) noexcept {
    // Physical strap observation on fx-9860GII SD, PQCR=00FF, PQDR=07.
    // A flash upgrade can change the OS capability byte independently.
    if (model.id == gii_sh4a.id && image.size() >= 0x306 && (image[0x300] & 127) == '4' &&
        image[0x301] == '9' && image[0x302] == '7' && image[0x303] == 'A' && image[0x304] == 0xff)
        model.port_q_inputs = 7;
    return model;
}
BoardVariant identify_board(std::span<const u8> image) noexcept {
    // PolyOS documents the FD10 Pro 1.00 block ending at 0x230000,
    // distinct from the 2.xx GII block. Never infer this from a filename.
    if (image.size() == gii_sh4a.flash_bytes && signature_at(image, 0x10000) &&
        !has_sh3_boot_layout(image) && os_descriptor(image, 0x230000) &&
        std::string_view(reinterpret_cast<const char*>(image.data() + 0x10020), 5) == "01.00") {
        const auto sum = std::accumulate(image.begin() + 0x10000, image.begin() + 0x22fff8, u32{0});
        if (checksum_status(image, 0x22fff8, sum, 0x21fff8u * 255u) == RomChecksumStatus::valid)
            return BoardVariant::fd10_pro;
    }
    if (image.size() >= giii_firmware_bytes && giii_prefix(image) &&
        giii_board_code(image) == "835A")
        return BoardVariant::graph35e2;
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
const Sh3Firmware* qualified_sh3_firmware(const RomIdentity& identity) noexcept {
    for (const auto& item : sh3_firmware)
        if (identity.boot_sha256 == item.boot_sha256 && identity.os_sha256 == item.os_sha256)
            return &item;
    return nullptr;
}
RomIdentity identify_cg_rom(std::span<const u8> image, const MachineProfile& profile) {
    if (!profile.color_lcd || !matches_profile(image, profile))
        throw Fault("CG identity requires an explicitly selected matching board");
    RomIdentity result;
    result.profile_id = profile.id;
    result.image_bytes = u32(image.size());
    result.observed_signature_offset = profile.signature_offset;
    result.sd_known = true;
    result.observed_board_code = cg_product(image).code;
    result.sha256 = sha256(image);
    result.boot_sha256 = sha256(image.first(profile.boot_bytes));
    result.os_sha256 = sha256(image.subspan(profile.boot_bytes, 0xb60000 - profile.boot_bytes));
    const std::string_view version(reinterpret_cast<const char*>(image.data() + 0x20020), 10);
    bool valid = true;
    for (std::size_t i = 0; i < version.size(); ++i)
        valid &= (i == 2 || i == 5) ? version[i] == '.' : version[i] >= '0' && version[i] <= '9';
    if (valid)
        result.os_version = version;
    return result;
}
std::vector<u8> expand_legacy_prefix(std::span<const u8> image) {
    if (!legacy_prefix_size(image.size()))
        throw Fault("Invalid boot and OS archive size");
    std::vector<u8> full(image.begin(), image.end());
    full.resize(gii_sh4a.flash_bytes, 0xff);
    const auto identity = identify_rom(full);
    const bool fd = identity.board == BoardVariant::fd10_pro;
    // Some legacy SD archives have a modified boot block. Preserve its
    // reported checksum just as for full dumps, and require a verified OS.
    if (!has_boot_descriptor(image) || identity.boot_date.empty() ||
        identity.os_checksum != RomChecksumStatus::valid ||
        (!fd && !os_descriptor(image, 0x250000)))
        throw Fault("Invalid boot descriptor or OS checksum in firmware archive");
    if (fd) {
        if (image.size() != fd10_firmware_bytes ||
            identity.boot_checksum != RomChecksumStatus::valid)
            throw Fault("Invalid FD10 Pro boot block or incomplete firmware");
        const auto sum = std::accumulate(image.begin() + 0x230000, image.end() - 0x20, u32{0});
        if (checksum_status(image, image.size() - 4, sum, 0x2ffe0u * 255u) !=
            RomChecksumStatus::valid)
            throw Fault("Invalid FD10 Pro auxiliary block checksum");
    }
    return full;
}
RomIdentity identify_rom(std::span<const u8> image) {
    if (legacy_prefix_size(image.size())) {
        auto result = identify_rom(expand_legacy_prefix(image));
        result.image_bytes = u32(image.size());
        result.sha256 = sha256(image);
        result.exact_reference = false;
        return result;
    }
    for (const auto& profile : profiles) {
        if (!matches_profile(image, profile))
            continue;
        RomIdentity result;
        result.profile_id = profile.id;
        // The last boot sector carries an eight-byte device ID. Update
        // prefixes can have an erased slot even on identified hardware.
        if (image.size() >= 0xffd8) {
            const auto id = image.subspan(0xffd0, 8);
            if (std::ranges::all_of(id, [](u8 c) {
                    return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') ||
                           (c >= 'a' && c <= 'z');
                }))
                result.serial_number.assign(id.begin(), id.end());
        }
        result.sha256 = sha256(image);
        result.image_bytes = u32(image.size());
        result.observed_signature_offset = profile.signature_offset;
        if (profile.id == giii_sh4a_research.id) {
            result.observed_signature_offset = giii_signature(image);
            // A marker-only 8 MiB candidate remains unidentified. Structured
            // descriptors permit read-only inspection of the observed 03.xx layout.
            if (giii_prefix(image)) {
                result.observed_board_code = giii_board_code(image);
                result.board = identify_board(image);
                result.sd_known = !result.observed_board_code.empty();
                result.boot_sha256 = sha256(image.first(giii_boot_bytes));
                result.boot_date = boot_date(image);
                result.region = board_region(image);
                inspect_checksums(result, image, giii_firmware_bytes - 8);
                if (image.size() >= giii_firmware_bytes && signature_at(image, giii_boot_bytes)) {
                    result.os_sha256 = sha256(
                        image.subspan(giii_boot_bytes, giii_firmware_bytes - giii_boot_bytes));
                    result.os_version = giii_os_version(image);
                }
            }
            return result;
        }
        result.boot_sha256 = sha256(image.first(profile.boot_bytes));
        result.board = identify_board(image);
        const bool fd = result.board == BoardVariant::fd10_pro;
        const auto length = fd ? 0x220000u : os_bytes;
        result.os_sha256 = sha256(image.subspan(profile.boot_bytes, length));
        result.exact_reference = result.sha256 == reference_digest;
        result.reference_bootcode = result.boot_sha256 == boot_digest;
        result.reference_os = result.os_sha256 == os_digest;
        result.boot_hardware_id = hardware_id(image.first(profile.boot_bytes));
        result.os_hardware_id = hardware_id(image.subspan(profile.boot_bytes, length));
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
        inspect_checksums(result, image, fd ? 0x22fff8 : 0x24fff8);
        result.region = board_region(image);
        if (fd) {
            result.os_version = "01.00";
            result.observed_board_code = "fx-FD10 Pro";
            result.os_checksum = RomChecksumStatus::valid;
            result.sd_enabled = true;
            result.sd_known = true;
        } else if (const auto sd = sd_capability(image, result)) {
            result.sd_known = true;
            result.sd_enabled = *sd;
        }
        if (result.reference_os)
            result.os_version = "02.05.0201";
        else if (result.os_sha256 == legacy_os_digest)
            result.os_version = "02.02.0201";
        if (const auto* verified = qualified_sh3_firmware(result)) {
            result.profile_id = verified->profile_id;
            result.os_version = verified->os_version;
        } else if (profile.architecture == CpuArchitecture::sh3) {
            // Bootcode is a board hint independent of the OS contents. An OS
            // translation or upgrade must not turn a known Slim into a classic.
            // Unknown bootcode still uses the structural processor hint above.
            for (const auto& known : sh3_firmware) {
                if (result.boot_sha256 == known.boot_sha256) {
                    result.profile_id = known.profile_id;
                    break;
                }
            }
        }
        if (result.profile_id == fx_sh3_slim_boot.id) {
            result.boot_sd_slot = false;
            result.sd_known = true;
            result.sd_enabled = false;
        }
        return result;
    }
    throw Fault("No supported machine profile matches the flash size and signature");
}
} // namespace emu98
