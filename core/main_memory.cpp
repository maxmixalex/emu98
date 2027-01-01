#include "emu98/program_archive.hpp"
#include <set>
#include "emu98/storage_path.hpp"
#include "emu98/debug_tools.hpp"
#include "native_storage.hpp"
#include "usb_msc.hpp"

#include <map>
#include <charconv>
#include <limits>

namespace emu98 {
namespace {
using Bytes = std::span<const u8>;
// LINK and the native object directory key a file by folder and name.
// Group names describe the external bundle, not another namespace.
using Key = std::pair<std::string, std::string>;
struct Record {
    std::string group, folder, name;
    u8 type;
    Bytes data;
    bool g2;
    Bytes payload() const {
        return data.subspan(24);
    }
    Key key() const {
        return {folder, name};
    }
    bool fixed() const {
        return folder == "$GLOBAL";
    }
    bool list() const {
        return type == 5 && name.size() >= 6 && name[0] >= '1' && name[0] <= '6' &&
               name.substr(1, 4) == "LIST";
    }
};
using Records = std::map<Key, Record>;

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
void validate_program(const std::string& name, Bytes payload, bool editing) {
    if (payload.size() < 12 || payload.size() % 4)
        throw Fault("Invalid G1M program record");
    if (!std::ranges::all_of(name,
                             [](unsigned char c) { return (c >= 32 && c < 127) || c == 0x99; }))
        throw Fault("Invalid G1M program record");
    if (editing && std::ranges::any_of(payload.first(8), [](u8 c) { return c != 0; }))
        throw Fault("Password-protected BASIC programs cannot be opened in the editor.");
    if (editing && (payload[8] || payload[9]))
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
bool slot(std::string_view digits, unsigned limit) {
    unsigned n = 0;
    if (digits.empty() || digits.front() == '0')
        return false;
    const auto result = std::from_chars(digits.data(), digits.data() + digits.size(), n);
    return result.ec == std::errc{} && result.ptr == digits.data() + digits.size() && n <= limit;
}
bool printable(std::string_view value) {
    return !value.empty() && std::ranges::all_of(value, [](unsigned char c) {
        return c >= 32 && c < 127 && c != '/' && c != '\\';
    });
}
void validate_record(const Record& e, bool editing) {
    const auto& group = e.group;
    const auto& name = e.name;
    const auto data = e.payload();
    if (!printable(group) || !printable(e.folder))
        throw Fault("Invalid G1M record");
    if (e.type == 1 && group == "PROGRAM" && e.folder == "system") {
        validate_program(name, data, editing);
        return;
    }
    if (!printable(name))
        throw Fault("Invalid G1M record");
    if (e.folder == "main") {
        if (e.list()) {
            if (!detail::valid_data_record(5, name, data) ||
                (group != std::string("LISTFILE ") + name.front() &&
                 group != "LIST " + name.substr(5)))
                throw Fault("Invalid G1M array record");
            return;
        }
        if (e.type == 6 && (name.starts_with("MAT_") || name.starts_with("VCT_"))) {
            const auto id = name.substr(4);
            if (group != name.substr(0, 3) + " " + id ||
                !detail::valid_data_record(6, "MAT_" + (id == "ANS" ? "A" : id), data))
                throw Fault("Invalid G1M array record");
            return;
        }
        if (e.type == 7 && detail::valid_data_record(7, name, data) &&
            group == "PICTURE " + name.substr(4))
            return;
        if (e.type == 4 && name.starts_with("STR") && slot(name.substr(3), 20) &&
            group == "STRING " + name.substr(3) && std::ranges::find(data, u8{0}) != data.end())
            return;
        if (e.type == 5 && name.starts_with("VMEM") && slot(name.substr(4), 6) &&
            group == "V-WIN " + name.substr(4))
            return;
        if (e.type == 5 && (name == "0LIST0" || name == "LISTANS") && group == "LIST ANS" &&
            detail::valid_data_record(5, "1LIST1", data))
            return;
        if (e.type == 6 && group == "EQUATION" && detail::valid_data_record(6, "MAT_A", data))
            return;
        // These groups include several record types. The OS owns their
        // internal representation, so keep the payload and type together.
        if ((e.type == 2 && (group == "Y=DATA" || group == "RECURSION" || group == "EQUATION")) ||
            (e.type == 5 &&
             (group == "Y=DATA" || group == "STAT" || group == "SYSTEM" || group == "RECURSION" ||
              group == "EQUATION" || group == "TABLE" || group == "DYNA MEM")))
            return;
    }
    if (e.folder == "$GLOBAL" &&
        ((e.type == 0 && group == "ALPHA MEM" && name == "ALPHAMEM" && data.size() == 696) ||
         ((e.type == 0 || e.type == 0x12 || e.type == 0x14) && group == "SETUP" &&
          name == "SETUP" && data.size() == 100)))
        return;
    if (e.folder.starts_with('@') && e.folder != "@APLWORK" && (e.type == 0xfe || e.type == 0x0a))
        return;
    throw Fault("Unsupported main memory record. Import the archive into storage memory instead.");
}
void parse_archive(Bytes data, Records& programs,
                   ProgramConflict conflict = ProgramConflict::reject,
                   std::vector<G1mRecord>* preview = nullptr,
                   std::vector<Record>* records = nullptr, bool editing = false,
                   bool native = false) {
    const bool g2 = data.size() >= 32 && data[8] == u8(~0x62);
    const std::array<u8, 14> signature{'U', 'S', 'B', 'P', 'o', 'w', 'e', 'r', u8(g2 ? 0x62 : 0x31),
                                       0,   16,  0,   16,  0};
    if (data.size() < 32 || data.size() > std::numeric_limits<u32>::max() ||
        !std::ranges::equal(data.first(14), signature, [](u8 a, u8 b) { return a == u8(~b); }) ||
        data[14] != u8(~(data.size() + 0x41u)) || data[15] != 0xfe ||
        ~number(data.subspan(16, 4)) != u32(data.size()) || data[20] != u8(~(data.size() + 0xb8u)))
        throw Fault("Invalid G1M archive header");
    auto count = number(data.subspan(30, 2)) ^ 0xffffu;
    if (!count || count > (data.size() - 32) / 24)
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
            if (!size || size > 65535 || size > data.size() || name.empty())
                throw Fault("Invalid G1M record");
            const Record item{category, folder, name, type, record.first(24u + size), g2};
            if (!native)
                validate_record(item, editing);
            if (records)
                records->push_back(item);
            if (preview) {
                std::string display;
                for (const char c : name) {
                    if (u8(c) == 0x99)
                        display += "\342\210\222";
                    else
                        display += c;
                }
                preview->push_back({std::move(display), type, size, category, folder});
            }
            const auto [entry, inserted] = programs.emplace(item.key(), item);
            if (!inserted) {
                if (conflict == ProgramConflict::reject)
                    throw Fault(type == 1 ? "A program with this name already exists"
                                          : "A main memory record with this name already exists");
                if (conflict == ProgramConflict::replace)
                    entry->second = item;
            }
            data = data.subspan(size);
        }
    }
    if (!data.empty())
        throw Fault("Trailing data in G1M archive");
}
void put(std::vector<u8>& data, std::size_t pos, u32 value) {
    for (int i = 3; i >= 0; --i)
        data[pos++] = u8(value >> (8 * i));
}
StorageFile bundle(std::string name, std::span<const Record> records) {
    if (records.empty() || records.size() > std::numeric_limits<u16>::max())
        throw Fault("Invalid G1M record count");
    const bool g2 = std::ranges::any_of(records, &Record::g2);
    const std::array<u8, 14> signature{'U', 'S', 'B', 'P', 'o', 'w', 'e', 'r', u8(g2 ? 0x62 : 0x31),
                                       0,   16,  0,   16,  0};
    std::vector<u8> data(32);
    std::ranges::transform(signature, data.begin(), [](u8 c) { return u8(~c); });
    data[15] = 0xfe;
    if (g2)
        data[21] = 1;
    std::string last;
    std::size_t start = 0;
    u32 group_count = 0;
    for (const auto& item : records) {
        const auto& category = item.group;
        if (category != last) {
            start = data.size();
            data.resize(start + 20);
            std::ranges::copy(category, data.data() + start);
            group_count = 0;
            last = category;
        }
        put(data, start + 16, ++group_count);
        if (data.size() > std::numeric_limits<u32>::max() - item.data.size())
            throw Fault("Main memory archive batch is too large");
        const auto offset = data.size();
        data.insert(data.end(), item.data.begin(), item.data.end());
        std::fill_n(data.data() + offset + 8, 8, u8{0});
        std::ranges::copy(item.name, data.data() + offset + 8);
    }
    data[14] = u8(~(data.size() + 0x41u));
    put(data, 16, ~u32(data.size()));
    data[20] = u8(~(data.size() + 0xb8u));
    data[30] = u8(~u32(records.size()) >> 8);
    data[31] = u8(~records.size());
    return {std::move(name), std::move(data)};
}
// Keep the projected archive paths alongside the native record keys. An OS
// group can own several records, and a list may have multiple FAT aliases.
struct Catalog {
    std::vector<StorageFile> files;
    Records index;
    std::map<std::string, std::vector<Record>> contents;
    std::map<Key, std::string> paths;
    std::set<std::string> directories;

    void read() {
        for (const auto& file : files) {
            if (!file.name.ends_with(".g1m") && !file.name.ends_with(".g2m"))
                continue;
            std::vector<Record> records;
            parse_archive(file.data, index, ProgramConflict::skip, nullptr, &records, false, true);
            for (const auto& item : records) {
                const auto& first = index.at(item.key());
                if (!std::ranges::equal(first.payload(), item.payload()) || first.type != item.type)
                    throw Fault("Duplicate main memory program");
                if (!item.list() || item.group.starts_with("LISTFILE "))
                    paths[item.key()] = file.name;
            }
            contents.emplace(file.name, std::move(records));
        }
    }
    void project(const FatReader& media) {
        const auto catalog = inspect_fat_media(media);
        const auto root = std::ranges::find(catalog.entries, u"@MainMem", &SdDirectoryEntry::name);
        if (root == catalog.entries.end() || !root->directory)
            throw Fault("Main memory readback mismatch");
        const auto append = [&](const SdDirectoryEntry& entry, const std::string& path) {
            if (entry.directory || (!path.ends_with(".g1m") && !path.ends_with(".g2m")))
                return;
            const auto parts = fat_storage_path(path);
            if (!parts)
                throw Fault("Invalid FAT storage path");
            files.push_back({path, read_fat_media_file(media, *parts)});
        };
        for (const auto& entry : root->children) {
            const std::string path = "@MainMem/" + fat_storage_name(entry.name);
            if (!entry.directory)
                append(entry, path);
            else {
                directories.insert(path);
                for (const auto& child : entry.children)
                    append(child, path + "/" + fat_storage_name(child.name));
            }
        }
        read();
    }
    // CASIO USB mass-storage projection, manual chapter 13 (Main Memory).
    std::string path_for(const Record& r) const {
        if (const auto old = paths.find(r.key()); old != paths.end())
            return old->second;
        const auto& name = r.name;
        const std::string root = "@MainMem/";
        const auto& group = r.group;
        if (r.type == 1) {
            std::string text;
            for (char c : name)
                if (u8(c) == 0x99)
                    text += "\342\210\222";
                else
                    text += c;
            return root + "PROGRAM/" + projected_program_filename(text);
        }
        if (r.list())
            return root + "LISTFILE/FILE" + name.front() + ".g1m";
        if (group == "LIST ANS")
            return root + "LISTFILE/LISTANS.g1m";
        if (r.type == 6 && group != "EQUATION")
            return root + "MAT_VCT/" + name.substr(0, 3) + name.substr(4) +
                   (name.starts_with("VCT_") ? ".g2m" : ".g1m");
        if (r.type == 4)
            return root + "STRING/STRING" + name.substr(3) + ".g2m";
        if (group.starts_with("V-WIN "))
            return root + "V-WIN/" + name + ".g1m";
        if (r.type == 7 || (r.folder == "@REV2" && name.starts_with("CAPT"))) {
            std::string leaf = name;
            if (leaf.size() == 5)
                leaf.insert(4, 1, '0');
            return root + (r.type == 7 ? "PICTURE/" : "CAPTURE/") + leaf + ".g1m";
        }
        const auto ext = r.g2 ? ".g2m" : ".g1m";
        if (r.folder == "@SSHEET")
            return root + "SSHEET/" + (group.starts_with("S-SHEET ") ? group.substr(8) : name) +
                   ext;
        if (group.starts_with('@'))
            return root + r.folder + "/" + name + ext;
        // Rebuild shared ROOT archives in their original order and encoding.
        for (const auto& [key, item] : index)
            if (item.group == group && paths.contains(key))
                return paths.at(key);
        if (group == "FINANCIAL")
            return root + "FINANCE.g2m";
        if (group == "RECURSION")
            return root + "RECUR" + ext;
        return root + group + ext;
    }
    std::vector<SdEditRequest> edits(const Records& expected, const std::set<Key>& changed) const {
        std::set<std::string> dirty;
        for (const auto& key : changed)
            dirty.insert(path_for(expected.contains(key) ? expected.at(key) : index.at(key)));
        std::vector<SdEditRequest> result;
        std::map<std::string, std::vector<Record>> targets;
        std::set<Key> assigned;
        const auto add = [&](const Key& key) {
            if (!expected.contains(key) || !assigned.insert(key).second)
                return;
            auto item = expected.at(key);
            const auto target = path_for(item);
            if (item.list())
                item.group = std::string("LISTFILE ") + item.name.front();
            targets[target].push_back(item);
        };
        for (const auto& file : files) {
            const auto& records = contents.at(file.name);
            if (std::ranges::none_of(records,
                                     [&](const Record& r) { return dirty.contains(path_for(r)); }))
                continue;
            for (const auto& r : records)
                add(r.key());
            const auto path = fat_storage_path(file.name);
            if (!path)
                throw Fault("Invalid FAT storage path");
            result.push_back({SdEdit::remove, *path, {}, {}, u32(file.data.size()), false});
        }
        for (const auto& key : changed)
            add(key);
        auto known = directories;
        for (const auto& [target, records] : targets) {
            const auto parts = fat_storage_path(target);
            if (!parts || parts->size() > 3)
                throw Fault("Invalid FAT storage path");
            if (parts->size() == 3 && known.insert(target.substr(0, target.rfind('/'))).second)
                result.push_back(
                    {SdEdit::create_directory, {parts->front(), (*parts)[1]}, {}, {}, {}});
            result.push_back({SdEdit::import_file, *parts, {}, bundle(target, records).data, {}});
        }
        return result;
    }
};
bool matches(const Record& a, const Record& b) {
    return (a.type == b.type || a.fixed()) && std::ranges::equal(a.payload(), b.payload());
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
    const std::array<u8, 14> signature{'U', 'S',  'B', 'P', 'o', 'w', 'e',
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

std::vector<G1mRecord> detail::editor_records(std::span<const u8> data) {
    Records records;
    std::vector<G1mRecord> entries;
    parse_archive(data, records, ProgramConflict::skip, &entries, nullptr, true);
    return entries;
}

std::vector<G1mProgram> inspect_g1m_programs(std::span<const u8> data) {
    std::vector<G1mProgram> result;
    for (const auto& record : detail::editor_records(data)) {
        if (record.type != 1)
            throw Fault(
                "This archive contains non-program data. Import it into storage memory instead.");
        result.push_back({record.name, record.size});
    }
    return result;
}

StorageFile select_program_archive(std::span<const StorageFile> files,
                                   std::span<const ProgramSelection> selection) {
    if (files.empty() || selection.empty())
        throw Fault("Invalid G1M record count");
    // Validate each input, including the records the user did not select.
    // Preserve every byte of the native payload (including alignment).
    std::vector<std::vector<Record>> sources(files.size());
    for (std::size_t i = 0; i < files.size(); ++i) {
        Records parsed;
        parse_archive(files[i].data, parsed, ProgramConflict::skip, nullptr, &sources[i]);
    }
    std::set<Key> names;
    std::vector<Record> picked;
    for (const auto& choice : selection) {
        if (choice.source >= sources.size() || choice.record >= sources[choice.source].size())
            throw Fault("Invalid G1M program record");
        auto item = sources[choice.source][choice.record];
        if (item.type == 1)
            item.name = detail::native_program_name(choice.name);
        else if (item.name != choice.name)
            throw Fault("Invalid main memory program");
        if (item.name.empty() || !names.emplace(item.key()).second)
            throw Fault("Invalid main memory program");
        picked.push_back(std::move(item));
    }
    return bundle(files.front().name, picked);
}

void Session::import_main_programs(std::span<const StorageFile> files,
                                   const std::function<void(std::size_t)>& progress,
                                   ProgramConflict conflict) {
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
    edit_main_programs(files, false, conflict, {}, cancelled);
}

void Session::edit_main_programs(std::span<const StorageFile> files, bool deleting,
                                 ProgramConflict conflict,
                                 const std::function<void(std::size_t)>& progress,
                                 const std::function<bool()>& cancelled,
                                 const StorageFile* original) {
    if (machine().profile.architecture != CpuArchitecture::sh4a ||
        machine().board == BoardVariant::fd10_pro)
        throw Fault("Main memory import is unavailable on this calculator");
    if (files.empty())
        throw Fault("Storage copy requires at least one file");
    if (machine().examination_mode())
        throw Fault("Storage is unavailable during examination mode.");
    const auto check_cancelled = [&] {
        if (cancelled && cancelled())
            throw Fault("Storage operation cancelled");
    };
    check_cancelled();
    Records incoming;
    for (const auto& file : files) {
        check_cancelled();
        parse_archive(file.data, incoming, conflict);
    }
    Catalog before;
    const bool msc = machine().uses_usb_mass_storage();
    if (msc)
        before.project(projected_storage());
    else {
        before.files = main_memory_files();
        before.read();
    }
    auto expected = before.index;
    std::optional<Key> removed;
    if (original) {
        Records prior;
        parse_archive(original->data, prior, ProgramConflict::reject);
        if (prior.size() != 1 || incoming.size() != 1 || prior.begin()->second.type != 1 ||
            incoming.begin()->second.type != 1 || prior.begin()->first == incoming.begin()->first)
            throw Fault("Invalid main memory program");
        removed = prior.begin()->first;
        const auto old = expected.find(*removed);
        if (old == expected.end() || !matches(old->second, prior.begin()->second))
            throw Fault("Storage copy source changed; refresh storage");
        expected.erase(old);
    }
    std::set<Key> changed;
    for (const auto& [key, record] : incoming) {
        const auto old = expected.find(key);
        if (deleting) {
            if (record.fixed() || old == expected.end() || !matches(old->second, record))
                throw Fault("Storage copy source changed; refresh storage");
            expected.erase(old);
        } else {
            if (old != expected.end()) {
                if (conflict == ProgramConflict::reject)
                    throw Fault(record.type == 1
                                    ? "A program with this name already exists"
                                    : "A main memory record with this name already exists");
                if (conflict == ProgramConflict::skip || matches(old->second, record))
                    continue;
            } else if (record.fixed())
                throw Fault("Main memory readback mismatch");
            expected.insert_or_assign(key, record);
        }
        changed.insert(key);
    }
    if (changed.empty()) {
        if (progress)
            progress(incoming.size());
        return;
    }
    check_cancelled();
    auto affected = changed;
    if (removed)
        affected.insert(*removed);
    Session staged(msc ? apply_msc_archives(before.edits(expected, affected), cancelled)
                       : storage_write_fork(true),
                   baseline_);
    Catalog after;
    if (msc) {
        if (progress)
            progress(incoming.size());
        check_cancelled();
        // The edited FAT image is a transfer buffer. Read the objects that
        // the OS actually accepted, after eject, on a disposable verifier.
        auto verifier = staged.storage_fork();
        verifier.machine().key("EXIT");
        verifier.run(120'000'000);
        after.project(verifier.projected_storage());
    } else {
        const auto nor = machine().nor_status();
        std::size_t done = incoming.size() - changed.size();
        const auto report = [&] {
            if (progress)
                progress(++done);
        };
        if (std::ranges::any_of(changed, [&](const Key& k) { return !incoming.at(k).fixed(); })) {
            auto writer = detail::open_live_storage(std::move(staged.machine_), cancelled, true);
            auto host = writer.copy->usb_host();
            host.set_cancel_check(cancelled);
            if (removed)
                host.delete_main_record(removed->first, removed->second,
                                        before.index.at(*removed).type);
            for (const auto& key : changed) {
                check_cancelled();
                if (before.index.contains(key) && !incoming.at(key).fixed())
                    host.delete_main_record(key.first, key.second, before.index.at(key).type);
            }
            for (const auto& key : changed) {
                check_cancelled();
                const auto& item = incoming.at(key);
                if (item.fixed())
                    continue;
                if (!deleting)
                    host.put_main_record(item.folder, item.name, item.type, item.payload());
                report();
            }
            detail::close_native_storage(writer, true, cancelled);
            if (nor) {
                const auto status = writer.copy->nor_status();
                if (!status || status->programs != nor->programs || status->erases != nor->erases ||
                    status->mode != nor->mode)
                    throw Fault("Main memory transfer modified flash");
            }
            staged.machine_ = std::move(writer.copy);
        }
        // $GLOBAL records are fixed RAM areas, outside the LINK directory.
        // Resolve each address from the live OS, never from the input file.
        for (const auto& key : changed) {
            const auto& item = incoming.at(key);
            if (!item.fixed())
                continue;
            check_cancelled();
            u32 address = 0;
            if (item.name == "SETUP") {
                (void)staged.main_records(true);
                if (staged.setup_location_)
                    address = staged.setup_location_->address;
            } else {
                const auto vars = inspect_basic_scalars(staged.machine());
                if (vars.size() == 26)
                    address = vars.front().address;
            }
            if (!address || !std::ranges::equal(staged.read_array(address, item.payload().size()),
                                                before.index.at(key).payload()))
                throw Fault("Storage copy source changed; refresh storage");
            staged.machine().debug_write_array(address, item.payload());
            report();
        }
        after.files = staged.main_memory_files();
        after.read();
    }
    if (removed && after.index.contains(*removed))
        throw Fault("Main memory readback mismatch");
    for (const auto& key : changed)
        if (deleting && after.index.contains(key))
            throw Fault("Main memory readback mismatch");
    for (const auto& [key, item] : expected) {
        // The OS updates its own scratch/history entries and setup while
        // entering LINK. Verify them whenever explicitly selected.
        if (!changed.contains(key) && (item.fixed() || item.group == "SYSTEM"))
            continue;
        const auto found = after.index.find(key);
        if (found == after.index.end() || !matches(found->second, item))
            throw Fault("Main memory readback mismatch");
    }
    check_cancelled();
    if (staged.machine_->sd_)
        staged.machine_->sd_->file_write_blocked_ = false;
    adopt_machine(std::move(staged.machine_));
}
} // namespace emu98
