#pragma once

#include "emu98/session.hpp"
#include "localization.hpp"

#include <QDir>
#include <QFile>
#include <QMap>
#include <QRegularExpression>
#include <QSet>
#include <functional>

namespace emu98::desktop::python_project {
constexpr std::size_t max_source = 1024 * 1024;
using Files = QMap<QString, StorageFile>;

inline QString text(const std::vector<u8>& bytes) {
    const QByteArrayView view(reinterpret_cast<const char*>(bytes.data()), qsizetype(bytes.size()));
    if (!view.isValidUtf8() || view.contains('\0'))
        throw Fault(ui("Open a UTF-8 or ASCII text file.").toStdString());
    return QString::fromUtf8(view)
        .replace(QStringLiteral("\r\n"), QStringLiteral("\n"))
        .replace('\r', '\n');
}
inline StorageFile read_local(const QString& path) {
    QFile in(path);
    if (!in.open(QIODevice::ReadOnly))
        throw Fault(in.errorString().toStdString());
    const auto bytes = in.read(qint64(max_source + 1));
    if (in.error() != QFileDevice::NoError)
        throw Fault(in.errorString().toStdString());
    if (bytes.size() > qsizetype(max_source))
        throw Fault(ui("Program file is too large.").toStdString());
    return {QFileInfo(path).fileName().toStdString(), {bytes.begin(), bytes.end()}};
}

inline bool module_name(const QString& name) {
    static const QRegularExpression valid(R"(^[A-Za-z_][A-Za-z0-9_]*\.[Pp][Yy]\z)");
    static const QRegularExpression reserved(R"(^(?:CON|PRN|AUX|NUL|COM[0-9]|LPT[0-9])\.)",
                                             QRegularExpression::CaseInsensitiveOption);
    return valid.match(name).hasMatch() && !reserved.match(name).hasMatch();
}

inline Files installed(Session& session) {
    Files files;
    std::vector<std::string> names;
    std::size_t total = 0;
    const auto flush = [&] {
        if (names.empty())
            return;
        auto batch = session.export_storage_batch(names);
        for (auto& file : batch) {
            const auto key = QString::fromStdString(file.name).toCaseFolded();
            files[key] = std::move(file);
        }
        names.clear();
        total = 0;
    };
    for (const auto& entry : session.storage_catalog().entries) {
        const auto name = QString::fromStdString(entry.name);
        if (!entry.directory.empty() || entry.size > max_source ||
            !name.endsWith(".py", Qt::CaseInsensitive))
            continue;
        if (names.size() == Session::export_file_limit ||
            total + entry.size > Session::export_byte_limit)
            flush();
        names.push_back(entry.name);
        total += entry.size;
    }
    flush();
    return files;
}

// Only a module's first identifier names a file in the calculator's flat
// import directory. Never evaluate user code or interpret a string as a path.
inline QStringList imports(const QString& source) {
    enum class State : u8 { start, first, next, alias, skip };
    State state = State::start;
    QStringList result;
    int depth = 0;
    const auto n = source.size();
    for (qsizetype i = 0; i < n;) {
        const auto ch = source[i++];
        if (ch == '#') {
            while (i < n && source[i] != '\n')
                ++i;
        } else if (ch == '\\' && i < n && source[i] == '\n') {
            ++i;
        } else if (ch == '"' || ch == '\'') {
            const bool triple = i + 1 < n && source[i] == ch && source[i + 1] == ch;
            if (triple)
                i += 2;
            while (i < n) {
                const auto c = source[i++];
                if (c == '\\')
                    ++i;
                else if (c == ch &&
                         (!triple || (i + 1 < n && source[i] == ch && source[i + 1] == ch))) {
                    if (triple)
                        i += 2;
                    break;
                }
            }
            state = State::skip;
        } else if (!depth && (ch == ';' || ch == ':' || ch == '\n')) {
            state = State::start;
        } else if (ch.isSpace()) {
            continue;
        } else if (ch == '(' || ch == '[' || ch == '{') {
            ++depth;
            state = State::skip;
        } else if (ch == ')' || ch == ']' || ch == '}') {
            depth = std::max(0, depth - 1);
        } else if (state == State::alias && ch == ',') {
            state = State::next;
        } else if (state == State::alias || state == State::skip) {
            continue;
        } else if (ch.isLetter() || ch == '_') {
            const auto begin = i - 1;
            while (i < n && (source[i].isLetterOrNumber() || source[i] == '_'))
                ++i;
            const auto word = source.mid(begin, i - begin);
            if (state == State::start)
                state = word == "from"     ? State::first
                        : word == "import" ? State::next
                                           : State::skip;
            else {
                const auto name = word + ".py";
                if (module_name(name))
                    result << name;
                state = state == State::next ? State::alias : State::skip;
            }
        } else
            state = State::skip;
    }
    return result;
}

struct Document {
    StorageFile file;
    QString source;
    QString path; // Empty for calculator storage.
};
using Project = QMap<QString, Document>;
using ModulePicker = std::function<QString(const QString&, const QStringList&)>;
inline constexpr qsizetype max_project_files = 512;

// Resolve the transitive closure in one directory. A calculator-only module
// cannot pull arbitrary host files into an upload. FAT names are case-insensitive.
// An empty result means the caller cancelled a module choice.
inline Project collect(const StorageFile& entry, const QString& path, const Files& flash,
                       const ModulePicker& pick = {}) {
    const auto root = QString::fromStdString(entry.name).toCaseFolded();
    Project project;
    project.insert(root, {entry, text(entry.data), path});
    QMap<QString, QStringList> siblings;
    if (!path.isEmpty()) {
        const auto dir = QFileInfo(path).absoluteDir();
        for (const auto& name : dir.entryList({"*.py"}, QDir::Files | QDir::NoSymLinks)) {
            if (module_name(name))
                siblings[name.toCaseFolded()].append(dir.filePath(name));
        }
    }
    QStringList queue{root};
    QSet<QString> seen{root};
    std::size_t total = entry.data.size();
    for (qsizetype i = 0; i < queue.size(); ++i) {
        const auto parent = project.constFind(queue[i]);
        for (const auto& name : imports(parent->source)) {
            const auto key = name.toCaseFolded();
            if (seen.contains(key) || name == "math.py" || name == "random.py" ||
                name == "casioplot.py")
                continue;
            seen.insert(key);
            const auto matches = parent->path.isEmpty() ? QStringList{} : siblings.value(key);
            if (matches.isEmpty() && !flash.contains(key))
                continue; // Firmware modules and unresolved imports belong to the guest.
            if (project.size() >= max_project_files)
                throw Fault(ui("%1 would bring the project to %2 files (limit %3).")
                                .arg(name)
                                .arg(project.size() + 1)
                                .arg(max_project_files)
                                .toStdString());
            auto local = matches.value(0);
            if (matches.size() > 1) {
                if (!pick)
                    throw Fault(ui("Multiple files match %1.").arg(name).toStdString());
                local = pick(name, matches);
                if (local.isEmpty())
                    return {};
            }
            StorageFile file;
            if (!local.isEmpty())
                file = read_local(local);
            else
                file = flash.value(key);
            total += file.data.size();
            if (total > Session::export_byte_limit)
                throw Fault(ui("%1 would bring the project to %2 bytes (limit %3).")
                                .arg(name)
                                .arg(total)
                                .arg(Session::export_byte_limit)
                                .toStdString());
            auto source = text(file.data);
            project.insert(key, {std::move(file), std::move(source), local});
            queue << key;
        }
    }
    return project;
}
} // namespace emu98::desktop::python_project
