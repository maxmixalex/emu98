#include "emu98/program_archive.hpp"
#include <set>
#include "native_storage.hpp"
#include "usb_msc.hpp"

#include <map>

namespace emu98 {
namespace {
using Bytes = std::span<const u8>;
using Key = std::pair<u8, std::string>;
using Records = std::map<Key, Bytes>;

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
void validate_program(const std::string& name, Bytes payload) {
    if (!std::ranges::all_of(name,
                             [](unsigned char c) { return (c >= 32 && c < 127) || c == 0x99; }))
        throw Fault("Invalid G1M program record");
    if (std::ranges::any_of(payload.first(8), [](u8 c) { return c != 0; }))
        throw Fault("Password-protected BASIC programs cannot be imported into main memory.");
    if (payload[8] || payload[9])
        throw Fault("Unsupported BASIC program mode.");
    // The terminator precedes up to three alignment bytes. The OS may
    // leave nonzero bytes there. A zero inside a paired token is data.
    std::size_t pos = 10;
    while (pos < payload.size() && payload[pos]) {
        const auto token = payload[pos++];
        if (token == 0x7f || token == 0xf7 || token == 0xf9 || token == 0xe5 || token == 0xe6 ||
            token == 0xe7)
            ++pos;
    }
    if (pos >= payload.size() || payload.size() - pos > 4)
        throw Fault("Invalid G1M program record");
}
std::string group_name(u8 type, const std::string& name) {
    if (type == 1)
        return "PROGRAM";
    if (type == 5)
        return std::string("LISTFILE ") + name.front();
    if (type == 7)
        return "PICTURE " + name.substr(4);
    return std::string("MAT ") + name.back();
}
void parse_archive(Bytes data, Records& programs,
                   ProgramConflict conflict = ProgramConflict::reject,
                   std::vector<G1mRecord>* preview = nullptr,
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
        throw Fault("Invalid G1M record count");
    data = data.subspan(32);
    while (count) {
        if (data.size() < 20)
            throw Fault("Invalid G1M group size");
        const auto category = field(data.first(16));
        auto group = number(data.subspan(16, 4));
        if (!group || group > count)
            throw Fault("Invalid G1M group size");
        count -= group;
        data = data.subspan(20);
        for (u32 i = 0; i < group; ++i) {
            if (data.size() < 24)
                throw Fault("Invalid G1M record");
            const auto type = data[16];
            const auto folder = field(data.first(8));
            const auto name = program_name(data);
            const auto size = number(data.subspan(17, 4));
            const auto record = data;
            data = data.subspan(24);
            if (size < 12 || size > 65535 || size % 4 || size > data.size() || name.empty())
                throw Fault("Invalid G1M record");
            const auto payload = data.first(size);
            if (type == 1 && category == "PROGRAM" && folder == "system") {
                validate_program(name, payload);
            } else if ((type == 5 || type == 6 || type == 7) && folder == "main") {
                if (!detail::valid_data_record(type, name, payload) ||
                    (category != group_name(type, name) &&
                     !(type == 5 && category == "LIST " + name.substr(5))))
                    throw Fault(type == 7 ? "Invalid G1M record" : "Invalid G1M array record");
            } else {
                throw Fault("Unsupported main memory record. Import the archive into storage "
                            "memory instead.");
            }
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
                preview->push_back({std::move(display), type, size});
            }
            const auto [entry, inserted] = programs.emplace(Key{type, name}, payload);
            if (!inserted) {
                if (conflict == ProgramConflict::reject)
                    throw Fault(type == 1 ? "A program with this name already exists"
                                          : "A main memory record with this name already exists");
                if (conflict == ProgramConflict::replace)
                    entry->second = payload;
            }
            data = data.subspan(size);
        }
    }
    if (!data.empty())
        throw Fault("Trailing data in G1M archive");
}
Records index_records(std::span<const StorageFile> files) {
    Records index;
    for (const auto& file : files) {
        const Bytes b(file.data);
        if (editable_g1m_file(file) &&
            !index.emplace(Key{b[68], program_name(b.subspan(52))}, b.subspan(76)).second)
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

std::vector<G1mRecord> inspect_g1m_records(std::span<const u8> data) {
    Records records;
    std::vector<G1mRecord> result;
    parse_archive(data, records, ProgramConflict::skip, &result);
    return result;
}

std::vector<G1mProgram> inspect_g1m_programs(std::span<const u8> data) {
    std::vector<G1mProgram> result;
    for (const auto& record : inspect_g1m_records(data)) {
        if (record.type != 1)
            throw Fault(
                "This archive contains non-program data. Import it into storage memory instead.");
        result.push_back({record.name, record.size});
    }
    return result;
}

StorageFile select_program_archive(std::span<const StorageFile> files,
                                   std::span<const ProgramSelection> selection) {
    if (files.empty() || files.size() > Session::export_file_limit || selection.empty() ||
        selection.size() > 512)
        throw Fault("Invalid G1M record count");
    // Validate each input, including the records the user did not select.
    // Preserve every byte of the native payload (including alignment).
    std::vector<std::vector<Bytes>> sources(files.size());
    std::size_t bytes = 0;
    for (std::size_t i = 0; i < files.size(); ++i) {
        if (files[i].data.size() > 128 * 1024 - bytes)
            throw Fault("Main memory archive batch is too large");
        bytes += files[i].data.size();
        Records parsed;
        parse_archive(files[i].data, parsed, ProgramConflict::skip, nullptr, &sources[i]);
    }
    StorageFile result{files.front().name, {}};
    auto& data = result.data;
    const auto& header = files.front().data;
    data.assign(header.begin(), header.begin() + 32);
    std::set<Key> names;
    std::string last;
    std::size_t start = 0;
    u32 group_count = 0;
    const auto put = [&](std::size_t pos, u32 value) {
        for (int i = 3; i >= 0; --i)
            data[pos++] = u8(value >> (8 * i));
    };
    for (const auto& choice : selection) {
        if (choice.source >= sources.size() || choice.record >= sources[choice.source].size())
            throw Fault("Invalid G1M program record");
        const auto record = sources[choice.source][choice.record];
        const auto type = record[16];
        const auto name = type == 1 ? detail::native_program_name(choice.name) : choice.name;
        if (name.empty() || (type != 1 && name != program_name(record)) ||
            !names.emplace(type, name).second)
            throw Fault("Invalid main memory program");
        const auto category = group_name(type, name);
        if (category != last) {
            if (data.size() > 128 * 1024 - 20)
                throw Fault("Main memory archive batch is too large");
            start = data.size();
            data.resize(start + 20);
            std::ranges::copy(category, data.data() + start);
            group_count = 0;
            last = category;
        }
        put(start + 16, ++group_count);
        if (record.size() > 128 * 1024 - data.size())
            throw Fault("Main memory archive batch is too large");
        const auto offset = data.size();
        data.insert(data.end(), record.begin(), record.end());
        std::fill_n(data.data() + offset + 8, 8, u8{0});
        std::ranges::copy(name, data.data() + offset + 8);
    }
    const auto count = u32(selection.size());
    data[14] = u8(~(data.size() + 0x41u));
    put(16, ~u32(data.size()));
    data[20] = u8(~(data.size() + 0xb8u));
    data[30] = u8(~count >> 8);
    data[31] = u8(~count);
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
    if (machine().uses_usb_mass_storage() && !files.empty() &&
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
    if (machine().profile.architecture != CpuArchitecture::sh4a ||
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
    const auto initial = index_records(before);
    auto expected = initial;
    Records incoming;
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
                        throw Fault("A main memory record with this name already exists");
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
    // Only remove entries found in the live, validated directories.
    // A protected or unrecognised record must never be overwritten.
    std::vector<Key> removals;
    Records writes;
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
                throw Fault(name.first == 1 ? "A program with this name already exists"
                                            : "A main memory record with this name already exists");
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
        // The USB projection exposes both one aggregate per list file
        // and per-list aliases. Rewrite the affected files as complete
        // aggregates so unrelated lists in the same file survive.
        std::set<char> list_files;
        const auto append = [&](auto& target, const Key& key, Bytes payload) {
            const auto& [type, name] = key;
            if (type == 5)
                list_files.insert(name.front());
            else if (type != 1)
                target.push_back(detail::data_archive(type, name, payload));
            else
                target.push_back(detail::program_archive(name, payload));
        };
        for (const auto& key : removals)
            append(removed, key, initial.at(key));
        for (const auto& [key, payload] : writes)
            append(added, key, payload);
        const auto append_lists = [](auto& target, const Records& records, char file) {
            std::vector<StorageFile> lists;
            std::vector<ProgramSelection> selection;
            for (const auto& [key, payload] : records) {
                const auto& [type, name] = key;
                if (type == 5 && name.front() == file) {
                    selection.push_back({lists.size(), 0, name});
                    lists.push_back(detail::data_archive(type, name, payload));
                }
            }
            if (!lists.empty()) {
                auto archive = select_program_archive(lists, selection);
                archive.name = std::string("FILE") + file + ".g1m";
                target.push_back(std::move(archive));
            }
        };
        for (const char file : list_files) {
            append_lists(removed, initial, file);
            append_lists(added, expected, file);
        }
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
            host.delete_main_record(name.first == 1 ? "system" : "main", name.second);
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
            host.put_main_record(name.first == 1 ? "system" : "main", name.second, payload);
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
            throw Fault("Main memory readback mismatch");
    }
    const auto actual = index_records(after);
    if (actual.size() != expected.size())
        throw Fault("Main memory readback mismatch");
    for (const auto& [name, payload] : expected) {
        const auto found = actual.find(name);
        if (found == actual.end() || !std::ranges::equal(found->second, payload))
            throw Fault("Main memory readback mismatch");
    }
    check_cancelled();
    if (next->sd_)
        next->sd_->file_write_blocked_ = false;
    adopt_machine(std::move(next));
}
} // namespace emu98
