#include "emu98/session.hpp"
#include "native_storage.hpp"

#include <map>

namespace emu98 {
namespace {
using Bytes = std::span<const u8>;
using Programs = std::map<std::string, Bytes>;

u32 number(Bytes bytes) {
    u32 n = 0;
    for (auto byte : bytes)
        n = (n << 8) | byte;
    return n;
}
std::string field(Bytes bytes) {
    const auto end = std::ranges::find(bytes, u8{0});
    if (!std::all_of(end, bytes.end(), [](u8 c) { return c == 0; }))
        throw Fault("Invalid G1M field padding");
    return {bytes.begin(), end};
}
std::string program_name(Bytes record) {
    return field(record.subspan(8, 8));
}
void parse_archive(Bytes data, Programs& programs) {
    constexpr std::array<u8, 14> signature{'U', 'S',  'B', 'P', 'o', 'w', 'e',
                                           'r', 0x31, 0,   16,  0,   16,  0};
    if (data.size() < 32 || data.size() > 128 * 1024 ||
        !std::ranges::equal(data.first(14), signature, [](u8 a, u8 b) { return a == u8(~b); }) ||
        data[14] != u8(~(data.size() + 0x41u)) || data[15] != 0xfe ||
        ~number(data.subspan(16, 4)) != u32(data.size()) || data[20] != u8(~(data.size() + 0xb8u)))
        throw Fault("Invalid G1M archive header");
    auto count = number(data.subspan(30, 2)) ^ 0xffffu;
    if (!count || count > 512 - programs.size())
        throw Fault("Invalid G1M program count");
    data = data.subspan(32);
    while (count) {
        if (data.size() < 20 || field(data.first(16)) != "PROGRAM")
            throw Fault(
                "This archive contains non-program data. Import it into storage memory instead.");
        auto group = number(data.subspan(16, 4));
        if (!group || group > count)
            throw Fault("Invalid G1M group size");
        count -= group;
        data = data.subspan(20);
        for (u32 i = 0; i < group; ++i) {
            if (data.size() < 24 || field(data.first(8)) != "system" || data[16] != 1)
                throw Fault("Invalid G1M program record");
            const auto name = program_name(data);
            const auto size = number(data.subspan(17, 4));
            data = data.subspan(24);
            if (size < 12 || size > 65535 || size % 4 || size > data.size() || name.empty() ||
                !std::ranges::all_of(
                    name, [](unsigned char c) { return (c >= 32 && c < 127) || c == 0x99; }))
                throw Fault("Invalid G1M program record");
            const auto payload = data.first(size);
            if (std::ranges::any_of(payload.first(8), [](u8 c) { return c != 0; }))
                throw Fault(
                    "Password-protected BASIC programs cannot be imported into main memory.");
            if (payload[8] || payload[9])
                throw Fault("Unsupported BASIC program mode.");
            // The terminator precedes up to three alignment bytes. The OS may
            // leave nonzero bytes there. A zero inside a paired token is data.
            std::size_t pos = 10;
            while (pos < payload.size() && payload[pos]) {
                const auto token = payload[pos++];
                if (token == 0x7f || token == 0xf7 || token == 0xf9 || token == 0xe5 ||
                    token == 0xe6 || token == 0xe7)
                    ++pos;
            }
            if (pos >= payload.size() || payload.size() - pos > 4)
                throw Fault("Invalid G1M program record");
            if (!programs.emplace(name, payload).second)
                throw Fault("A program with this name already exists");
            data = data.subspan(size);
        }
    }
    if (!data.empty())
        throw Fault("Trailing data in G1M archive");
}
Programs index_programs(std::span<const StorageFile> files) {
    Programs index;
    for (const auto& file : files) {
        const Bytes b(file.data);
        if (file.name.ends_with(".g1m") && b.size() >= 76 && b[68] == 1 &&
            !index.emplace(program_name(b.subspan(52)), b.subspan(76)).second)
            throw Fault("Duplicate main memory program");
    }
    return index;
}
} // namespace

void Session::import_main_programs(std::span<const StorageFile> files,
                                   const std::function<void(std::size_t)>& progress) {
    if (machine().profile.id != gii_sh4a.id || machine().board == BoardVariant::fd10_pro)
        throw Fault("Main memory import requires a GII SH4A system");
    if (files.empty() || files.size() > 16)
        throw Fault("Main memory import requires 1..16 archives");
    const auto before = machine().main_memory_files();
    auto expected = index_programs(before);
    Programs incoming;
    std::size_t bytes = 0;
    for (const auto& file : files) {
        if (file.data.size() > 128 * 1024 - bytes)
            throw Fault("Main memory archive batch is too large");
        bytes += file.data.size();
        parse_archive(file.data, incoming);
    }
    for (const auto& [name, payload] : incoming)
        if (!expected.emplace(name, payload).second)
            throw Fault("A program with this name already exists");

    const auto nor = machine().nor_status();
    auto writer = detail::open_live_storage(storage_write_fork(true), {}, true);
    auto host = writer.copy->usb_host();
    std::size_t done = 0;
    for (const auto& [name, payload] : incoming) {
        host.put_program(name, payload);
        ++done;
        if (progress)
            progress(done * files.size() / incoming.size());
    }
    // LINK writes main RAM only. A cold reset would discard the very data
    // being verified. Check flash, SD and the live directory after EXIT.
    detail::close_native_storage(writer, true);
    if (nor) {
        const auto status = writer.copy->nor_status();
        if (!status || status->programs != nor->programs || status->erases != nor->erases ||
            status->mode != nor->mode)
            throw Fault("Main memory transfer modified flash");
    }
    const auto after = writer.copy->main_memory_files();
    const auto actual = index_programs(after);
    if (actual.size() != expected.size())
        throw Fault("Main memory program readback mismatch");
    for (const auto& [name, payload] : expected) {
        const auto found = actual.find(name);
        if (found == actual.end() || !std::ranges::equal(found->second, payload))
            throw Fault("Main memory program readback mismatch");
    }
    if (writer.copy->sd_)
        writer.copy->sd_->file_write_blocked_ = false;
    adopt_machine(std::move(writer.copy));
}
} // namespace emu98
