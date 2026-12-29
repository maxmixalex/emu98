#include "python_language.hpp"
#include "python_call.hpp"
#include "completion_match.hpp"
#include "localization.hpp"
#include "program_language.hpp"
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QJsonArray>
#include <QJsonDocument>
#include <QStandardPaths>
#include <QUrl>
namespace emu98::desktop {
namespace {
using Obj = QJsonObject;
using Array = QJsonArray;
// ty treats math as a built-in module even when a project supplies a stub.
// Use the same list for module imports, member lookup and compatibility checks.
bool math_member(const QString& name) {
    static const auto members = [] {
        QSet<QString> names;
        QFile file(":/types/math.pyi");
        if (file.open(QIODevice::ReadOnly)) {
            const auto text = QString::fromUtf8(file.readAll());
            const QRegularExpression def(R"((?m)^(?:def )?(\w+)[(:])");
            auto matches = def.globalMatch(text);
            while (matches.hasNext())
                names.insert(matches.next().captured(1));
        }
        return names;
    }();
    return members.contains(name);
}
bool math_definition(const QString& path) {
    return path.endsWith("/math/__init__.pyi") || path.endsWith("/math.pyi");
}
// The public members of these types differ from ty's desktop typeshed.
// The GIII 3.50 and 3.71 interpreters expose real/imag and range attributes even
// though dir() omits them. Leave all unverified types and special methods alone.
bool unavailable_member(const QString& owner, const QString& name) {
    if (owner.isEmpty() || name.startsWith('_'))
        return false;
    if (owner == "str" || owner == "bytes") {
        static const QSet<QString> methods{
            "count",   "endswith", "find",  "format",     "index",  "isalpha", "isdigit", "islower",
            "isspace", "isupper",  "join",  "lower",      "lstrip", "replace", "rfind",   "rindex",
            "rsplit",  "rstrip",   "split", "startswith", "strip",  "upper"};
        return !methods.contains(name);
    }
    if (owner == "int")
        return name != "from_bytes" && name != "to_bytes";
    if (owner == "complex")
        return name != "real" && name != "imag";
    if (owner == "range")
        return name != "start" && name != "stop" && name != "step";
    return owner == "float";
}
QString file_uri(const QString& path) {
    return QUrl::fromLocalFile(path).toString(QUrl::FullyEncoded);
}
QString as_text(const QJsonValue& value) {
    auto text = value.isString() ? value.toString() : value["value"].toString();
    return text.replace("&nbsp;", " ")
        .replace("&lt;", "<")
        .replace("&gt;", ">")
        .replace("&amp;", "&")
        .replace("\\_", "_")
        .trimmed();
}
// Normalize ty's semantic token legend to the editor's language-independent roles.
Obj semantic(const QStringList& legend, const Array& data) {
    static const QHash<QString, int> roles{
        {"variable", 0},        {"function", 1}, {"parameter", 2}, {"selfParameter", 2},
        {"clsParameter", 2},    {"property", 3}, {"class", 4},     {"typeParameter", 4},
        {"namespace", 5},       {"keyword", 6},  {"number", 7},    {"string", 8},
        {"builtinConstant", 9}, {"method", 10},  {"decorator", 1}};
    Array result;
    int row = 0, col = 0, lastRow = 0, lastCol = 0;
    for (qsizetype i = 0; i + 4 < data.size(); i += 5) {
        row += data[i].toInt();
        col = (data[i].toInt() ? 0 : col) + data[i + 1].toInt();
        const int role = roles.value(legend.value(data[i + 3].toInt()), -1);
        if (role < 0)
            continue;
        result.append(row - lastRow);
        result.append(row == lastRow ? col - lastCol : col);
        result.append(data[i + 2]);
        result.append(role);
        result.append(0);
        lastRow = row;
        lastCol = col;
    }
    return {{"data", result}};
}
QString word_at(const QString& text, int col, bool prefix = false) {
    int start = std::clamp(col, 0, int(text.size())), end = start;
    const auto id = [](QChar c) { return c.isLetterOrNumber() || c == '_'; };
    while (start && id(text[start - 1]))
        --start;
    if (!prefix)
        while (end < text.size() && id(text[end]))
            ++end;
    return text.mid(start, end - start);
}
} // namespace
QString PythonLanguage::builtin_owner(const QJsonValue& location) {
    const auto uri = location["uri"].toString();
    if (!uri.endsWith("/stdlib/builtins.pyi"))
        return {};
    // Cache class ranges from the active typeshed. Using the declaration
    // location keeps homonymous methods on user classes out of the filter.
    if (builtin_owners_.isEmpty()) {
        const auto symbols =
            rpc("textDocument/documentSymbol", {{"textDocument", Obj{{"uri", uri}}}}).toArray();
        for (const QJsonValue symbol : symbols) {
            if (symbol["kind"].toInt() != 5) // SymbolKind.Class
                continue;
            const auto range = symbol["location"]["range"];
            const auto owner = symbol["name"].toString();
            const int end = range["end"]["line"].toInt();
            for (int row = range["start"]["line"].toInt(); row <= end; ++row)
                builtin_owners_.insert(row, owner);
        }
    }
    return builtin_owners_.value(location["range"]["start"]["line"].toInt(-1));
}
PythonLanguage::PythonLanguage(const QString& uri, bool graph_modules)
    : graph_modules_(graph_modules) {
    if (!scratch_.isValid())
        return;
    const auto local = QUrl(uri).toLocalFile();
    const auto root = local.isEmpty() ? scratch_.path() : QFileInfo(local).absolutePath();
    const auto bundled = QCoreApplication::applicationDirPath() + QStringLiteral("/runtime/ty")
#ifdef Q_OS_WIN
                         + QStringLiteral(".exe")
#endif
        ;
    const auto exe = QFileInfo::exists(bundled) ? bundled : QStandardPaths::findExecutable("ty");
    if (exe.isEmpty())
        return;
    const auto stubs = scratch_.filePath("stubs");
    if (!QDir().mkpath(stubs))
        return;
    if (graph_modules_ && !QDir().mkpath(stubs + "/matplotlib"))
        return;
    for (const auto& stub : QDir(":/types").entryList({"*.pyi"}, QDir::Files)) {
        if (!graph_modules_ && (stub == "turtle.pyi" || stub == "pyplot.pyi"))
            continue;
        const auto dest = stub == "pyplot.pyi" ? "/matplotlib/" + stub : "/" + stub;
        if (!QFile::copy(":/types/" + stub, stubs + dest))
            return;
    }
    // Supply a dedicated Python prefix. Without it ty discovers .venv, conda,
    // or the interpreter on PATH and indexes the desktop's site-packages.
    const auto runtime = scratch_.filePath("calculator");
    if (!QDir().mkpath(runtime + "/lib/python3.11/site-packages") ||
        !QDir().mkpath(runtime + "/Lib/site-packages"))
        return;
    auto environment = QProcessEnvironment::systemEnvironment();
    for (const auto* variable : {"PYTHONHOME", "PYTHONPATH", "VIRTUAL_ENV", "CONDA_PREFIX"})
        environment.remove(variable);
    server_.setProcessEnvironment(environment);
    server_.setWorkingDirectory(root);
    server_.setStandardErrorFile(QProcess::nullDevice());
    server_.start(exe, {"server"});
    if (!server_.waitForStarted(2500))
        return;
    const Obj semanticTokens{{"requests", Obj{{"full", true}}},
                             {"tokenTypes", Array{}},
                             {"tokenModifiers", Array{}},
                             {"formats", Array{"relative"}}};
    const Obj doc{{"completion", Obj{{"completionItem", Obj{{"labelDetailsSupport", true}}}}},
                  {"hover", Obj{{"contentFormat", Array{"markdown", "plaintext"}}}},
                  {"diagnostic", Obj{}},
                  {"semanticTokens", semanticTokens}};
    const Obj env{{"extra-paths", Array{stubs}}, {"python", runtime}};
    const Obj analysis{{"return-type-inference", "always"}};
    const Obj settings{{"configuration", Obj{{"environment", env}, {"analysis", analysis}}},
                       {"completions", Obj{{"autoImport", false}}}};
    const Obj options{
        {"processId", QCoreApplication::applicationPid()},
        {"rootUri", file_uri(root)},
        {"workspaceFolders", Array{Obj{{"name", "Emu98"}, {"uri", file_uri(root)}}}},
        {"capabilities",
         Obj{{"textDocument", doc}, {"general", Obj{{"positionEncodings", Array{"utf-16"}}}}}},
        {"initializationOptions", settings}};
    const auto caps = rpc("initialize", options)["capabilities"];
    if (!caps.isObject())
        return;
    const auto kinds = caps["semanticTokensProvider"]["legend"]["tokenTypes"].toArray();
    for (const auto& k : kinds)
        legend_.append(k.toString());
    rpc("initialized", {}, true);
    ready_ = true;
}
PythonLanguage::~PythonLanguage() {
    if (server_.state() != QProcess::NotRunning) {
        write({{"jsonrpc", "2.0"}, {"id", ++sequence_}, {"method", "shutdown"}});
        write({{"jsonrpc", "2.0"}, {"method", "exit"}});
        server_.closeWriteChannel();
        if (!server_.waitForFinished(300)) {
            server_.kill();
            server_.waitForFinished(500);
        }
    }
}
void PythonLanguage::write(const Obj& envelope) {
    const auto payload = QJsonDocument(envelope).toJson(QJsonDocument::Compact);
    server_.write("Content-Length: " + QByteArray::number(payload.size()) + "\r\n\r\n" + payload);
}
QJsonValue PythonLanguage::rpc(const QString& method, const Obj& params, bool notification) {
    if (server_.state() != QProcess::Running)
        return {};
    Obj envelope{{"jsonrpc", "2.0"}, {"method", method}, {"params", params}};
    if (!notification)
        envelope["id"] = ++sequence_;
    write(envelope);
    if (notification)
        return {};
    QElapsedTimer elapsed;
    elapsed.start();
    const int limit = ready_ ? 2200 : 4000;
    while (elapsed.elapsed() < limit) {
        input_ += server_.readAllStandardOutput();
        const int header = int(input_.indexOf("\r\n\r\n"));
        if (header >= 0) {
            int length = -1;
            const auto fields = input_.left(header).split('\n');
            for (const auto& h : fields)
                if (h.toLower().startsWith("content-length:"))
                    length = h.mid(15).trimmed().toInt();
            if (length < 0 || length > 32 * 1024 * 1024)
                break;
            if (input_.size() >= header + 4 + length) {
                const auto reply = QJsonDocument::fromJson(input_.mid(header + 4, length)).object();
                input_.remove(0, header + 4 + length);
                if (reply.contains("method")) {
                    if (reply.contains("id"))
                        write({{"jsonrpc", "2.0"}, {"id", reply["id"]}, {"result", QJsonValue()}});
                    continue;
                }
                if (reply["id"].toInt() == sequence_)
                    return reply.value("result");
                continue;
            }
        }
        if (!server_.waitForReadyRead(std::max(1, limit - int(elapsed.elapsed()))))
            break;
    }
    ready_ = false;
    server_.kill();
    return {};
}
void PythonLanguage::refresh_files(const QString& uri) {
    const auto dir = QFileInfo(QUrl(paths_.value(uri)).toLocalFile()).absoluteDir();
    const auto siblings = dir.entryInfoList({"*.py", "*.pyi"}, QDir::Files | QDir::NoSymLinks);
    Array events;
    QHash<QString, qint64> current;
    for (const auto& file : siblings) {
        const auto url = file_uri(file.absoluteFilePath());
        const auto stamp = file.lastModified().toMSecsSinceEpoch();
        current[url] = stamp;
        if (!paths_.values().contains(url) && timestamps_.value(url, -1) != stamp)
            events.append(Obj{{"uri", url}, {"type", timestamps_.contains(url) ? 2 : 1}});
    }
    for (auto it = timestamps_.cbegin(); it != timestamps_.cend(); ++it)
        if (!current.contains(it.key()) && !paths_.values().contains(it.key()))
            events.append(Obj{{"uri", it.key()}, {"type", 3}});
    timestamps_ = current;
    if (!events.isEmpty())
        rpc("workspace/didChangeWatchedFiles", {{"changes", events}}, true);
}
void PythonLanguage::sync(const QString& uri, const QString& text, int version) {
    inferred_.clear();
    sources_[uri] = text;
    if (!ready_)
        return;
    const bool first = !paths_.contains(uri);
    if (first)
        paths_[uri] = QUrl(uri).isLocalFile()
                          ? uri
                          : file_uri(scratch_.filePath(QString::number(++sequence_) + ".py"));
    refresh_files(uri);
    Obj doc{{"uri", paths_[uri]}, {"version", version}};
    if (first) {
        doc["languageId"] = "python";
        doc["text"] = text;
        rpc("textDocument/didOpen", {{"textDocument", doc}}, true);
    } else
        rpc("textDocument/didChange",
            {{"textDocument", doc}, {"contentChanges", Array{Obj{{"text", text}}}}}, true);
}
void PythonLanguage::close(const QString& uri) {
    if (ready_)
        rpc("textDocument/didClose", {{"textDocument", Obj{{"uri", paths_.take(uri)}}}}, true);
    inferred_.clear();
    sources_.remove(uri);
}
// ty 1.5 exposes inferred results in inlayHint, but may still render
// "-> Unknown" in the declaration, overload and completion labels. Join
// the server's hints to its symbols, retaining identity across nested defs.
const PythonLanguage::Results& PythonLanguage::returns(const QString& file) {
    if (const auto found = inferred_.constFind(file); found != inferred_.cend())
        return found.value();
    auto& facts = inferred_[file];
    const Obj doc{{"uri", file}};
    const auto symbols = rpc("textDocument/documentSymbol", {{"textDocument", doc}}).toArray();
    struct Function {
        int start, end;
        QString name;
    };
    QList<Function> definitions;
    int last = 0;
    for (const QJsonValue item : symbols) {
        const auto kind = item["kind"].toInt();
        if (kind != 12 && kind != 6)
            continue;
        auto range = item["location"]["range"];
        if (!range.isObject())
            range = item["range"];
        const int from = range["start"]["line"].toInt(), to = range["end"]["line"].toInt();
        definitions.append({from, to, item["name"].toString()});
        last = std::max(last, to);
    }
    if (definitions.isEmpty())
        return facts;
    const Obj range{{"start", Obj{{"line", 0}, {"character", 0}}},
                    {"end", Obj{{"line", last + 1}, {"character", 0}}}};
    const auto hints =
        rpc("textDocument/inlayHint", {{"textDocument", doc}, {"range", range}}).toArray();
    for (const QJsonValue hint : hints) {
        const auto label = hint["label"];
        auto value = label.toString();
        for (const QJsonValue part : label.toArray())
            value += part["value"].toString();
        value = value.trimmed();
        if (!value.startsWith("-> "))
            continue;
        const int row = hint["position"]["line"].toInt();
        const Function* owner = nullptr;
        for (const auto& f : std::as_const(definitions))
            if (f.start <= row && row <= f.end && (!owner || owner->start < f.start))
                owner = &f;
        if (owner)
            facts.by_line.insert(owner->start, value.mid(3));
    }
    for (const auto& f : std::as_const(definitions)) {
        // Completion on a partial identifier may have no definition yet.
        // Only use an unambiguous local name in that case.
        facts.by_name.insert(f.name, facts.by_name.contains(f.name) ? QString{}
                                                                    : facts.by_line.value(f.start));
    }
    return facts;
}
QString PythonLanguage::return_at(const Obj& params) {
    const auto result = rpc("textDocument/definition", params);
    const auto loc = result.isArray() ? result[0] : result;
    const auto file = loc["uri"].toString();
    if (!file.endsWith(".py", Qt::CaseInsensitive))
        return {};
    return returns(file).by_line.value(loc["range"]["start"]["line"].toInt(-1));
}
namespace {
// At an empty argument ty supplies the expected type in signatureHelp.
// Never run or unquote Python code. Accept only complete, atomic literal
// choices, leaving aliases and expressions to the server's own completion.
Array literal_options(const QJsonValue& reply) {
    const auto active = reply["signatures"][reply["activeSignature"].toInt()];
    const auto index = active["activeParameter"].toInt(reply["activeParameter"].toInt(-1));
    if (index < 0)
        return {};
    const auto p = active["parameters"][index]["label"];
    const auto type =
        p.isArray() ? active["label"].toString().mid(p[0].toInt(), p[1].toInt() - p[0].toInt())
                    : p.toString();
    static const QRegularExpression literal(
        R"re((?:^|:\s*)(?:typing\.)?Literal\[((?:"(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*'|[^\]"'])+)\]\s*(?:=|$))re");
    static const QRegularExpression atom(
        R"re(\G\s*("(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*'|-?\d+|True|False|None)\s*(?:,|$))re");
    const auto values = literal.match(type).captured(1);
    Array items;
    for (qsizetype offset = 0; offset < values.size();) {
        const auto match = atom.match(values, offset);
        if (!match.hasMatch())
            return {};
        const auto choice = match.captured(1);
        items.append(Obj{{"label", choice}, {"kind", 12}, {"detail", "Literal[" + choice + "]"}});
        offset = match.capturedEnd();
    }
    return items;
}
void apply_result(QString& label, const QString& type) {
    if (!type.isEmpty() && label.endsWith(" -> Unknown")) {
        label.chop(7);
        label += type;
    }
}
} // namespace
// Query ty for the actual exports instead of indexing every package installed
// on the desktop. In particular a first completion must not have to wait for
// the project's global auto-import index. These documents never touch disk.
QJsonArray PythonLanguage::module_members(const QString& module) {
    if (members_.contains(module))
        return members_.value(module);
    const auto path = file_uri(scratch_.filePath("exports_" + module + ".py"));
    const QString statement = "from " + module + " import ";
    const Obj doc{{"uri", path}};
    rpc("textDocument/didOpen",
        {{"textDocument",
          Obj{{"uri", path}, {"languageId", "python"}, {"text", statement}, {"version", 1}}}},
        true);
    const auto list = rpc("textDocument/completion",
                          {{"textDocument", doc},
                           {"position", Obj{{"line", 0}, {"character", int(statement.size())}}}});
    rpc("textDocument/didClose", {{"textDocument", doc}}, true);
    const auto items = list.isArray() ? list.toArray() : list["items"].toArray();
    if (!items.isEmpty())
        members_.insert(module, items);
    return items;
}

QJsonArray PythonLanguage::import_candidates(const QString& source, const QString& prefix,
                                             bool annotation) {
    // Keep encoding comments, the module docstring and future imports first.
    const auto rows = source.split('\n');
    int line = 0;
    bool docstring = true;
    while (line < rows.size()) {
        const auto trimmed = rows[line].trimmed();
        if (trimmed.isEmpty() || trimmed.startsWith('#')) {
            ++line;
            continue;
        }
        if (docstring && (trimmed.startsWith('"') || trimmed.startsWith('\''))) {
            const auto quote = trimmed.left(1);
            const auto delimiter =
                trimmed.startsWith(quote.repeated(3)) ? quote.repeated(3) : quote;
            auto end = trimmed.indexOf(delimiter, delimiter.size());
            while (end < 0 && ++line < rows.size())
                end = rows[line].indexOf(delimiter);
            if (end < 0)
                return {};
            ++line;
            docstring = false;
            continue;
        }
        if (!trimmed.startsWith("from __future__ import "))
            break;
        docstring = false;
        if (trimmed.contains('(')) {
            while (line < rows.size() && !rows[line].contains(')'))
                ++line;
        }
        ++line;
    }
    if (line >= rows.size())
        return {};
    const Obj at{{"line", line}, {"character", 0}};
    const Obj range{{"start", at}, {"end", at}};
    Array result;
    for (const auto& module : {QStringLiteral("typing"), QStringLiteral("math"),
                               QStringLiteral("random"), QStringLiteral("casioplot")}) {
        if (module == "typing" && !annotation)
            continue;
        const auto items = module_members(module);
        for (const QJsonValue value : items) {
            const auto label = value["label"].toString();
            if (completion_score(label, prefix) < 0 || label.startsWith('_') ||
                (module == "math" && !math_member(label)))
                continue;
            const Obj edit{{"range", range},
                           {"newText", "from " + module + " import " + label + "\n"}};
            result.append(Obj{{"label", label},
                              {"kind", value["kind"]},
                              {"detail", "(import " + module + ")"},
                              {"documentation", as_text(value["documentation"])},
                              {"additionalTextEdits", Array{edit}}});
        }
    }
    return result;
}
// Return a value for import contexts owned by the calculator. Only delegate
// member lookup to ty once the module itself has been resolved here.
std::optional<QJsonArray> PythonLanguage::import_list(const QString& uri, const Obj& pos,
                                                      QString& member_of) const {
    const auto source = sources_.value(uri);
    const int row = pos["line"].toInt();
    auto statement = source.section('\n', row, row).left(pos["character"].toInt());
    for (int i = row; i > 0 && !statement.contains('('); --i) {
        const auto prior = source.section('\n', i - 1, i - 1).section('#', 0, 0).trimmed();
        if (prior.endsWith('\\'))
            statement.prepend(prior.chopped(1) + " ");
        else if (prior.endsWith(',') || prior.endsWith('(') || prior.isEmpty())
            statement.prepend(prior + " ");
        else
            break;
    }
    const bool separated = !statement.isEmpty() && statement.back().isSpace();
    statement = statement.section(';', -1).section(':', -1).simplified();
    static const QRegularExpression start(R"(^(?:from|import)\b)");
    if (!start.match(statement).hasMatch())
        return {};
    QStringList modules{"builtins", "casioplot", "math", "random"};
    if (uri.endsWith(".pyi"))
        modules << "typing";
    if (graph_modules_)
        modules << "matplotlib" << "turtle";
    const QFileInfo current(QUrl(uri).toLocalFile());
    if (!current.filePath().isEmpty()) {
        const auto files =
            current.absoluteDir().entryInfoList({"*.py"}, QDir::Files | QDir::NoSymLinks);
        static const QRegularExpression identifier(R"(^[a-zA-Z_]\w*$)");
        for (const auto& file : files) {
            const auto name = file.completeBaseName();
            if (file != current && identifier.match(name).hasMatch() && !modules.contains(name))
                modules.append(name);
        }
    }
    static const QRegularExpression from(R"(^from ([\w.]+) import\b(.*)$)");
    const auto members = from.match(statement);
    auto prefix = statement.section(' ', 1).section(',', -1).trimmed();
    if (members.hasMatch()) {
        member_of = members.captured(1);
        prefix = members.captured(2).section(',', -1).remove('(').trimmed();
        if (prefix.contains(' '))
            return Array{};
        if (member_of == "matplotlib" && graph_modules_)
            modules = {"pyplot"};
        else if (modules.contains(member_of) ||
                 (graph_modules_ && member_of == "matplotlib.pyplot"))
            return {};
        else
            return Array{};
    } else if (statement.startsWith("from ") && modules.contains(statement.section(' ', 1, 1)) &&
               (separated || statement.count(' ') > 1)) {
        const auto partial = statement.section(' ', 2);
        if (QStringLiteral("import").startsWith(partial))
            return Array{Obj{{"label", "import"}, {"kind", 14}, {"insertText", "import "}}};
        return Array{};
    } else if (graph_modules_ && prefix.startsWith("matplotlib.")) {
        modules = {"pyplot"};
        prefix.remove(0, 11);
    }
    Array choices;
    for (const auto& module : std::as_const(modules))
        if (completion_score(module, prefix) >= 0)
            choices.append(Obj{{"label", module}, {"kind", 9}, {"insertText", module}});
    return choices;
}
QJsonValue PythonLanguage::request(const QString& method, const QString& uri, const Obj& pos) {
    if (!ready_) {
        if (method == "diagnostic") {
            const Obj p{{"line", 0}, {"character", 0}};
            return Obj{
                {"kind", "full"},
                {"items", Array{Obj{{"range", Obj{{"start", p}, {"end", p}}},
                                    {"severity", 2},
                                    {"source", "ty"},
                                    {"message", ui("Python language server unavailable. Install ty "
                                                   "or restore the application runtime.")}}}}};
        }
        return {};
    }
    Obj params{{"textDocument", Obj{{"uri", paths_[uri]}}}};
    if (method == "inlayHint") {
        const auto source = sources_.value(uri);
        const Obj end{{"line", int(source.count('\n'))},
                      {"character", int(source.size() - source.lastIndexOf('\n') - 1)}};
        const Obj whole{{"start", Obj{{"line", 0}, {"character", 0}}}, {"end", end}};
        params["range"] = pos.contains("start") && pos.contains("end") ? pos : whole;
        return rpc("textDocument/inlayHint", params);
    }
    if (!pos.isEmpty() && method != "semanticTokens/full" && method != "diagnostic" &&
        method != "documentSymbol")
        params["position"] = pos;
    QString member_of;
    if (method == "completion")
        if (const auto imports = import_list(uri, pos, member_of))
            return *imports;
    auto result = rpc("textDocument/" + method, params);
    const auto resolved = [&](int row, int offset, bool type = false) {
        auto reply = rpc(type ? "textDocument/typeDefinition" : "textDocument/definition",
                         {{"textDocument", params.value("textDocument")},
                          {"position", Obj{{"line", row}, {"character", offset}}}});
        if (type)
            return reply;
        // Overloads may resolve to several declarations. Diagnose only
        // when all candidates agree, e.g. never treat complex.real as int.real.
        if (reply.isArray() && reply.toArray().size() > 1) {
            const auto owner = builtin_owner(reply[0]);
            for (const QJsonValue candidate : reply.toArray())
                if (candidate["uri"] != reply[0]["uri"] || builtin_owner(candidate) != owner)
                    return QJsonValue{};
        }
        return reply.isArray() ? reply[0] : reply;
    };
    if (method == "diagnostic" && result.isObject()) {
        auto report = result.toObject();
        auto issues = report["items"].toArray();
        const auto source = sources_.value(uri);
        // Confirm the binding with ty. An identically named local file,
        // parameter, string or comment must never be flagged as a host API.
        static const QRegularExpression candidates(
            R"(\b(?:typing|sys|os|json|turtle|matplotlib|time|io|cmath|struct|collections|itertools|array|gc|re|micropython|machine|enumerate|filter|reversed|frozenset|bytearray|memoryview|format|ascii|property|vars|help|compile|delattr|__future__)\b|(?<=\.)[a-z][a-z0-9_]*\b)");
        auto matches = candidates.globalMatch(source);
        int row = 0, start = 0;
        int budget = 128;
        while (matches.hasNext() && budget-- > 0) {
            const auto token = matches.next();
            const auto label = token.captured();
            if (math_member(label) || label == "math" ||
                (graph_modules_ && (label == "turtle" || label == "matplotlib")))
                continue;
            while (true) {
                const auto newline = source.indexOf('\n', start);
                if (newline < 0 || newline >= token.capturedStart())
                    break;
                start = int(newline) + 1;
                ++row;
            }
            const int offset = int(token.capturedStart()) - start;
            const auto location = resolved(row, offset);
            const auto path = location["uri"].toString();
            if (path.isEmpty() || path == paths_.value(uri))
                continue;
            const bool math = math_definition(path);
            const bool builtin = path.endsWith("/stdlib/builtins.pyi");
            const bool host = path.contains("/stdlib/") || path.contains("/lib/python") ||
                              path.contains("/Lib/", Qt::CaseInsensitive) ||
                              path.contains("/site-packages/");
            if (!math && !(host && (builtin || path.endsWith("/" + label + ".pyi") ||
                                    path.endsWith("/" + label + ".py") ||
                                    path.endsWith("/" + label + "/__init__.pyi"))))
                continue;
            auto previous = token.capturedStart();
            while (previous > start && source[previous - 1].isSpace())
                --previous;
            const bool member = previous > start && source[previous - 1] == '.';
            const auto owner = member && builtin ? builtin_owner(location) : QString{};
            if (!math && member && !unavailable_member(owner, label))
                continue;
            const Obj at{{"line", row}, {"character", offset}};
            const Obj end{{"line", row}, {"character", offset + int(label.size())}};
            issues.append(
                Obj{{"range", Obj{{"start", at}, {"end", end}}},
                    {"severity", 2},
                    {"source", "CASIO Python"},
                    {"code", "unavailable-api"},
                    {"message",
                     ui("%1 is available to the editor but absent from the calculator library.")
                         .arg(math     ? "math." + label
                              : member ? owner + "." + label
                                       : label)}});
        }
        report["items"] = issues;
        return report;
    }
    if (method == "signatureHelp" && result.isObject()) {
        auto reply = result.toObject();
        auto labels = reply["signatures"].toArray();
        if (labels.size() != 1)
            return result;
        auto item = labels.at(0).toObject();
        auto label = item["label"].toString();
        if (!label.endsWith(" -> Unknown"))
            return result;
        const auto source = sources_.value(uri);
        const int line = pos["line"].toInt();
        const auto before = source.section('\n', 0, line);
        const auto prefix = before.left(before.lastIndexOf('\n') + 1 + pos["character"].toInt());
        const auto [name, where] = hints::call_site(prefix);
        if (name.isEmpty())
            return result;
        const auto left = prefix.left(where);
        params["position"] = Obj{{"line", int(left.count('\n'))},
                                 {"character", int(left.size() - left.lastIndexOf('\n') - 1)}};
        apply_result(label, return_at(params));
        item["label"] = label;
        reply["signatures"] = Array{item};
        return reply;
    }
    if (method == "semanticTokens/full")
        return semantic(legend_, result["data"].toArray());
    if (method == "documentSymbol") {
        // ty reports function ranges in documentSymbol and parameter declarations
        // in semanticTokens. Include both in the client's symbol list.
        auto list = result.toArray();
        const auto tokens = rpc("textDocument/semanticTokens/full", params)["data"].toArray();
        const auto rows = sources_.value(uri).split('\n');
        int row = 0, col = 0;
        for (qsizetype i = 0; i + 4 < tokens.size(); i += 5) {
            row += tokens[i].toInt();
            col = (tokens[i].toInt() ? 0 : col) + tokens[i + 1].toInt();
            if (legend_.value(tokens[i + 3].toInt()) != "parameter" || !(tokens[i + 4].toInt() & 1))
                continue;
            const auto length = tokens[i + 2].toInt();
            const Obj range{{"start", Obj{{"line", row}, {"character", col}}},
                            {"end", Obj{{"line", row}, {"character", col + length}}}};
            list.append(Obj{{"name", rows.value(row).mid(col, length)},
                            {"kind", 13},
                            {"location", Obj{{"uri", uri}, {"range", range}}}});
        }
        return list;
    }
    if (method == "definition") {
        if (result.isArray() && result.toArray().isEmpty())
            return {};
        auto target = (result.isArray() ? result.toArray().at(0) : result).toObject();
        if (target.isEmpty())
            return {};
        // Windows may return a different drive-letter case or percent encoding.
        const auto destination = target["uri"].toString();
        const auto path = QUrl(destination).toLocalFile();
        for (auto it = paths_.cbegin(); it != paths_.cend(); ++it) {
            if (it.value() == destination ||
                (!path.isEmpty() && QFileInfo(path) == QFileInfo(QUrl(it.value()).toLocalFile()))) {
                target["uri"] = it.key();
                break;
            }
        }
        return target;
    }
    const auto line = pos["line"].toInt(), col = pos["character"].toInt();
    const auto text = sources_.value(uri).section('\n', line, line);
    const auto name = word_at(text, col, method == "completion");
    if (method == "completion") {
        const auto entries = result.isArray() ? result.toArray() : result["items"].toArray();
        Array exact, other;
        QList<QJsonValue> imports;
        static const QRegularExpression argument(R"((?:\(|,)\s*(?:\w+\s*=\s*)?$)");
        if (argument.match(text.left(col)).hasMatch())
            exact = literal_options(rpc("textDocument/signatureHelp", params));
        QSet<QString> local;
        const auto leading = text.left(col - name.size()).trimmed();
        const int dot = col - int(name.size()) - 1;
        const bool member = dot > 0 && leading.endsWith('.');
        const bool math = member_of == "math" ||
                          (member && math_definition(resolved(line, dot - 1)["uri"].toString()));
        QSet<QString> owners;
        if (member && !math) {
            const auto types = resolved(line, dot, true);
            const auto locations = types.isArray() ? types.toArray() : Array{types};
            for (const QJsonValue location : locations)
                if (!location["uri"].toString().endsWith("/stdlib/ty_extensions/_internal.pyi"))
                    owners.insert(builtin_owner(location));
            // A partial member on a call result can resolve to ty's Unknown.
            // Check the actual constructor binding before using its name.
            if (owners.isEmpty() && text[dot - 1] == ')') {
                const auto [callee, at] = hints::call_site(text.left(dot - 1));
                if (!callee.isEmpty() && callee == builtin_owner(resolved(line, at)))
                    owners.insert(callee);
            }
            // Literal receivers can lack a type location. In that case use
            // ty's bound receiver, never a variable name in the source.
            if (owners.isEmpty()) {
                static const QRegularExpression integer(R"(^bound method Literal\[-?\d+\]\.)");
                for (const QJsonValue entry : entries) {
                    const auto detail = entry["detail"].toString();
                    if (locations.isEmpty() && detail.startsWith("bound method range."))
                        owners.insert("range");
                    else if (detail.startsWith("bound method LiteralString.") ||
                             detail.startsWith("bound method Literal[\""))
                        owners.insert("str");
                    else if (detail.startsWith("bound method Literal[b\""))
                        owners.insert("bytes");
                    else if (integer.match(detail).hasMatch())
                        owners.insert("int");
                    if (!owners.isEmpty())
                        break;
                }
            }
        }
        const auto source = sources_.value(uri);
        static const QSet<QString> unsupported{
            "enumerate",  "filter",  "reversed", "frozenset", "bytearray", "memoryview",
            "format",     "ascii",   "property", "vars",      "help",      "compile",
            "breakpoint", "delattr", "exit",     "quit",      "aiter",     "anext"};
        for (const QJsonValue value : entries) {
            auto item = value.toObject();
            const auto label = item["label"].toString();
            if ((math && !math_member(label)) ||
                (!owners.isEmpty() &&
                 std::all_of(owners.cbegin(), owners.cend(),
                             [&](const auto& owner) { return unavailable_member(owner, label); })))
                continue;
            if (!name.startsWith('_') && label.startsWith('_') && leading.endsWith('.'))
                continue;
            if (!leading.endsWith('.') && unsupported.contains(label) && !source.contains(label))
                continue;
            const bool literal =
                item["kind"].toInt() == 12 && item["detail"].toString().startsWith("Literal[");
            if ((!literal && completion_score(label, name) < 0) || label.isEmpty())
                continue;
            if (!item["additionalTextEdits"].toArray().isEmpty())
                continue;
            local.insert(label);
            auto detail = item["detail"].toString();
            if (detail.endsWith(" -> Unknown") && !text.left(col - name.size()).endsWith('.')) {
                apply_result(detail, returns(paths_[uri]).by_name.value(label));
                item["detail"] = detail;
            }
            if (!detail.isEmpty() && !detail.contains(label))
                item["detail"] = label + " : " + detail;
            item["documentation"] = as_text(item.value("documentation"));
            (name == label ? exact : other).append(item);
        }
        for (const auto& it : std::as_const(other))
            exact.append(it);
        const auto prefix = text.left(col - name.size()).trimmed();
        static const QRegularExpression declaration(
            R"(^(?:import|from)\b|(?:^|\s)(?:class|def|as)$)");
        if (member_of.isEmpty() && name.size() >= 2 && !prefix.endsWith('.') &&
            !declaration.match(prefix).hasMatch() && !prefix.contains('#') &&
            !prefix.endsWith('"') && !prefix.endsWith('\'')) {
            static const QRegularExpression annotation(R"((?::|->)\s*[\w.,\[\] ]*$)");
            const auto suggestions = import_candidates(
                source, name, uri.endsWith(".pyi") && annotation.match(prefix).hasMatch());
            for (const QJsonValue item : suggestions)
                imports.append(item);
        }
        // Keep visible local names first. Among matching imports prefer
        // shorter names with a stable ordering across modules.
        std::ranges::stable_sort(imports, [](const QJsonValue& a, const QJsonValue& b) {
            const auto x = a["label"].toString(), y = b["label"].toString();
            return x.size() == y.size() ? x < y : x.size() < y.size();
        });
        for (const auto& item : std::as_const(imports)) {
            const auto label = item["label"].toString();
            if (!local.contains(label)) {
                exact.append(item);
                local.insert(label);
            }
        }
        // The protocol order is also consumed by non-Qt clients.
        if (!name.isEmpty()) {
            QList<QJsonValue> sorted;
            for (const QJsonValue candidate : std::as_const(exact))
                sorted.append(candidate);
            std::ranges::stable_sort(sorted, {}, [&](const QJsonValue& entry) {
                return completion_score(entry["label"].toString(), name);
            });
            exact = {};
            for (const auto& candidate : std::as_const(sorted))
                exact.append(candidate);
        }
        return exact;
    }
    if (method == "hover") {
        auto doc = as_text(result["contents"]);
        auto hint = programs::describe(name, true);
        static const QRegularExpression fence(
            R"(^```(?:python)?\s*([\s\S]*?)\s*```\s*(?:---)?\s*)");
        const auto code = fence.match(doc);
        if (code.hasMatch()) {
            hint.signature = code.captured(1);
            if (hint.signature.endsWith(" -> Unknown"))
                apply_result(hint.signature, return_at(params));
            doc.remove(0, code.capturedLength());
            if (!hint.signature.contains(name) && !name.isEmpty())
                hint.signature = name + " : " + hint.signature;
        }
        if (code.hasMatch() && !hint.description.isEmpty()) {
            const auto where = rpc("textDocument/definition", params);
            const auto first = where.isArray() ? where[0] : where;
            const auto path = QUrl(first["uri"].toString()).toLocalFile();
            if (path.endsWith(".py", Qt::CaseInsensitive)) {
                hint.description.clear();
                hint.example.clear();
            }
        }
        if (hint.description.isEmpty())
            hint.description = doc;
        if (hint.signature.isEmpty() && hint.description.isEmpty())
            return {};
        Array parts{Obj{{"language", "python"}, {"value", hint.signature}}};
        if (!hint.description.isEmpty())
            parts.append(hint.description);
        if (!hint.example.isEmpty())
            parts.append(Obj{{"language", "python"}, {"value", hint.example}});
        Obj hover{{"contents", parts}};
        if (result["range"].isObject())
            hover["range"] = result["range"];
        return hover;
    }
    return result;
}
} // namespace emu98::desktop
