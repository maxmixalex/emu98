#include "emu98/program_archive.hpp"
#include <set>
#include "native_storage.hpp"
#include "usb_msc.hpp"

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
void parse_archive(Bytes data, Programs& programs,
                   ProgramConflict conflict = ProgramConflict::reject,
                   std::vector<G1mProgram>* preview = nullptr,
                   std::vector<Bytes>* records = nullptr) {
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
            const auto record = data;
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
            if (records)
                records->push_back(record.first(24u + size));
            if (preview) {
                std::string display;
                for (const char c : name) {
                    if (u8(c) == 0x99)
                        display += "\342\210\222";
                    else
                        display += c;
                }
                preview->push_back({std::move(display), size});
            }
            const auto [entry, inserted] = programs.emplace(name, payload);
            if (!inserted) {
                if (conflict == ProgramConflict::reject)
                    throw Fault("A program with this name already exists");
                if (conflict == ProgramConflict::replace)
                    entry->second = payload;
            }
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

MainMemoryPath main_memory_path(const StorageFile& file) {
    if ((file.name.ends_with(".g1m") || file.name.ends_with(".g2m")) && file.data.size() >= 76)
        return {field(Bytes(file.data).subspan(32, 16)), file.name};
    return {"", file.name};
}

bool editable_main_record(const StorageFile& file) {
    const Bytes data(file.data);
    if (!file.name.ends_with(".g2m") || data.size() <= 76 || data.size() > 65535 + 76 ||
        data[68] != 0xfe)
        return false;
    constexpr std::array<u8, 14> signature{'U', 'S',  'B', 'P', 'o', 'w', 'e',
                                           'r', 0x62, 0,   16,  0,   16,  0};
    if (!std::ranges::equal(data.first(14), signature, [](u8 a, u8 b) { return a == u8(~b); }) ||
        data[14] != u8(~(data.size() + 0x41u)) || data[15] != 0xfe ||
        ~number(data.subspan(16, 4)) != u32(data.size()) ||
        data[20] != u8(~(data.size() + 0xb8u)) || data[21] != 1 ||
        number(data.subspan(30, 2)) != 0xfffe || number(data.subspan(48, 4)) != 1 ||
        number(data.subspan(69, 4)) != data.size() - 76)
        return false;
    const auto safe = [](unsigned char c) { return c >= 32 && c < 127 && c != '/' && c != '\\'; };
    try {
        const auto folder = field(data.subspan(52, 8));
        const auto name = field(data.subspan(60, 8));
        return folder.starts_with('@') && !name.empty() && std::ranges::all_of(folder, safe) &&
               std::ranges::all_of(name, safe) &&
               field(data.subspan(32, 16)) == (folder == "@RUNMAT" ? "SYSTEM" : folder) &&
               file.name == name + ".g2m";
    } catch (const Fault&) {
        return false;
    }
}

std::vector<G1mProgram> inspect_g1m_programs(std::span<const u8> data) {
    Programs programs;
    std::vector<G1mProgram> result;
    parse_archive(data, programs, ProgramConflict::skip, &result);
    return result;
}

StorageFile select_program_archive(std::span<const StorageFile> files,
                                   std::span<const ProgramSelection> selection) {
    if (files.empty() || files.size() > Session::export_file_limit || selection.empty() ||
        selection.size() > 512)
        throw Fault("Invalid G1M program count");
    // Validate each input, including the records the user did not select.
    // Preserve every byte of the native payload (including alignment).
    std::vector<std::vector<Bytes>> sources(files.size());
    std::size_t bytes = 0;
    for (std::size_t i = 0; i < files.size(); ++i) {
        if (files[i].data.size() > 128 * 1024 - bytes)
            throw Fault("Main memory archive batch is too large");
        bytes += files[i].data.size();
        Programs parsed;
        parse_archive(files[i].data, parsed, ProgramConflict::skip, nullptr, &sources[i]);
    }
    StorageFile result{files.front().name, {}};
    auto& data = result.data;
    const auto& header = files.front().data;
    data.assign(header.begin(), header.begin() + 52);
    std::set<std::string> names;
    for (const auto& choice : selection) {
        if (choice.source >= sources.size() || choice.record >= sources[choice.source].size())
            throw Fault("Invalid G1M program record");
        const auto record = sources[choice.source][choice.record];
        const auto name = detail::native_program_name(choice.name);
        if (name.empty() || !names.insert(name).second)
            throw Fault("Invalid main memory program");
        if (record.size() > 128 * 1024 - data.size())
            throw Fault("Main memory archive batch is too large");
        const auto offset = data.size();
        data.insert(data.end(), record.begin(), record.end());
        std::fill_n(data.data() + offset + 8, 8, u8{0});
        std::ranges::copy(name, data.data() + offset + 8);
    }
    const auto put = [&](unsigned pos, u32 value) {
        for (int i = 3; i >= 0; --i)
            data[pos++] = u8(value >> (8 * i));
    };
    const auto count = u32(selection.size());
    data[14] = u8(~(data.size() + 0x41u));
    put(16, ~u32(data.size()));
    data[20] = u8(~(data.size() + 0xb8u));
    data[30] = u8(~count >> 8);
    data[31] = u8(~count);
    put(48, count);
    return result;
}

void Session::import_main_programs(std::span<const StorageFile> files,
                                   const std::function<void(std::size_t)>& progress,
                                   ProgramConflict conflict) {
    if (files.empty() || files.size() > 16)
        throw Fault("Main memory import requires 1..16 archives");
    edit_main_programs(files, false, conflict, progress, {});
}

void Session::delete_main_programs(std::span<const StorageFile> confirmed,
                                   const std::function<bool()>& cancelled) {
    edit_main_programs(confirmed, true, ProgramConflict::reject, {}, cancelled);
}

void Session::restore_main_records(std::span<const StorageFile> files, ProgramConflict conflict,
                                   const std::function<bool()>& cancelled) {
    if (!machine().profile.color_lcd && machine().uses_usb_mass_storage() && !files.empty() &&
        fixed_msc_record(files.front().name, files.front().data.size())) {
        if (conflict != ProgramConflict::replace)
            throw Fault("Invalid or duplicate storage copy path");
        restore_msc_records(files, cancelled);
        return;
    }
    edit_main_programs(files, false, conflict, {}, cancelled, true);
}

void Session::edit_main_programs(std::span<const StorageFile> files, bool deleting,
                                 ProgramConflict conflict,
                                 const std::function<void(std::size_t)>& progress,
                                 const std::function<bool()>& cancelled, bool restoring_records) {
    if (machine().profile.color_lcd || machine().profile.architecture != CpuArchitecture::sh4a ||
        machine().board == BoardVariant::fd10_pro)
        throw Fault("Main memory import is unavailable on this calculator");
    if (files.empty() || files.size() > export_file_limit)
        throw Fault("Storage copy requires 1..64 files");
    if (machine().examination_mode())
        throw Fault("Storage is unavailable during examination mode.");
    const auto check_cancelled = [&] {
        if (cancelled && cancelled())
            throw Fault("Storage operation cancelled");
    };
    check_cancelled();
    const auto before = machine().main_memory_files();
    const auto initial = index_programs(before);
    auto expected = initial;
    Programs incoming;
    // Application files have an independent namespace per native folder.
    std::map<MainMemoryPath, const StorageFile*> applications;
    std::set<MainMemoryPath> remove_apps;
    std::size_t bytes = 0;
    for (const auto& file : files) {
        if (file.data.size() > 128 * 1024 - bytes)
            throw Fault("Main memory archive batch is too large");
        bytes += file.data.size();
        if (deleting && std::ranges::none_of(before, [&](const auto& current) {
                return current.name == file.name && current.data == file.data;
            }))
            throw Fault("Storage copy source changed; refresh storage");
        if ((restoring_records || deleting) && !machine().uses_usb_mass_storage() &&
            editable_main_record(file)) {
            const auto path = main_memory_path(file);
            const auto found = std::ranges::find_if(
                before, [&](const auto& entry) { return main_memory_path(entry) == path; });
            if (found != before.end()) {
                if (!deleting) {
                    if (conflict == ProgramConflict::reject)
                        throw Fault("A program with this name already exists");
                    if (conflict == ProgramConflict::skip || found->data == file.data)
                        continue;
                }
                remove_apps.insert(path);
            }
            if (!applications.emplace(path, &file).second)
                throw Fault("Invalid or duplicate storage copy path");
        } else {
            parse_archive(file.data, incoming, conflict);
        }
    }
    // Only remove entries found in the live, normal BASIC directory.
    // A protected or unrecognised record must never be overwritten.
    std::vector<std::string> removals;
    Programs writes;
    for (const auto& [name, payload] : incoming) {
        auto found = expected.find(name);
        if (deleting) {
            if (found == expected.end() || !std::ranges::equal(found->second, payload))
                throw Fault("Storage copy source changed; refresh storage");
            expected.erase(found);
            removals.push_back(name);
            continue;
        }
        if (found != expected.end()) {
            if (conflict == ProgramConflict::reject)
                throw Fault("A program with this name already exists");
            if (conflict == ProgramConflict::skip || std::ranges::equal(found->second, payload))
                continue;
            removals.push_back(name);
        }
        expected.insert_or_assign(name, payload);
        writes.emplace(name, payload);
    }
    if (removals.empty() && writes.empty() && applications.empty()) {
        if (progress)
            progress(incoming.size());
        return;
    }
    std::unique_ptr<Machine> next;
    if (machine().uses_usb_mass_storage()) {
        auto copy = storage_fork();
        std::vector<StorageFile> removed, added;
        for (const auto& name : removals)
            removed.push_back(detail::program_archive(name, initial.at(name)));
        for (const auto& [name, payload] : writes)
            added.push_back(detail::program_archive(name, payload));
        detail::write_msc_programs(machine(), copy.machine(), removed, added, cancelled);
        next = std::move(copy.machine_);
        if (progress)
            progress(incoming.size());
    } else {
        const auto nor = machine().nor_status();
        auto writer = detail::open_live_storage(storage_write_fork(true), cancelled, true);
        auto host = writer.copy->usb_host();
        host.set_cancel_check(cancelled);
        for (const auto& name : removals) {
            check_cancelled();
            host.delete_main_record("system", name);
        }
        for (const auto& [path, file] : applications) {
            check_cancelled();
            const Bytes data(file->data);
            const auto folder = field(data.subspan(52, 8));
            const auto name = field(data.subspan(60, 8));
            if (remove_apps.contains(path))
                host.delete_main_record(folder, name);
            if (!deleting)
                host.put_main_record(folder, name, data.subspan(76));
        }
        std::size_t done = incoming.size() - writes.size();
        for (const auto& [name, payload] : writes) {
            check_cancelled();
            host.put_main_record("system", name, payload);
            ++done;
            if (progress)
                progress(done);
        }
        // LINK writes main RAM only. A cold reset would discard the very data
        // being verified. Check flash, SD and the live directory after EXIT.
        detail::close_native_storage(writer, true, cancelled);
        if (nor) {
            const auto status = writer.copy->nor_status();
            if (!status || status->programs != nor->programs || status->erases != nor->erases ||
                status->mode != nor->mode)
                throw Fault("Main memory transfer modified flash");
        }
        next = std::move(writer.copy);
    }
    const auto after = next->main_memory_files();
    for (const auto& app : applications) {
        const auto found = std::ranges::find(after, app.first, main_memory_path);
        if (deleting ? found != after.end()
                     : (found == after.end() || found->data != app.second->data))
            throw Fault("Main memory program readback mismatch");
    }
    const auto actual = index_programs(after);
    if (actual.size() != expected.size())
        throw Fault("Main memory program readback mismatch");
    for (const auto& [name, payload] : expected) {
        const auto found = actual.find(name);
        if (found == actual.end() || !std::ranges::equal(found->second, payload))
            throw Fault("Main memory program readback mismatch");
    }
    check_cancelled();
    if (next->sd_)
        next->sd_->file_write_blocked_ = false;
    adopt_machine(std::move(next));
}
} // namespace emu98
