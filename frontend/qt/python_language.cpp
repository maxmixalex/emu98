#include "python_language.hpp"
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
PythonLanguage::PythonLanguage(const QString& uri) {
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
    if (!QDir().mkpath(stubs) || !QFile::copy(":/types/casioplot.pyi", stubs + "/casioplot.pyi"))
        return;
    server_.setWorkingDirectory(root);
    server_.setStandardErrorFile(QProcess::nullDevice());
    server_.start(exe, {"server"});
    if (!server_.waitForStarted(2500))
        return;
    const Obj semanticTokens{{"requests", Obj{{"full", true}}},
                             {"tokenTypes", Array{}},
                             {"tokenModifiers", Array{}},
                             {"formats", Array{"relative"}}};
    const Obj doc{{"hover", Obj{{"contentFormat", Array{"markdown", "plaintext"}}}},
                  {"diagnostic", Obj{}},
                  {"semanticTokens", semanticTokens}};
    const Obj env{{"extra-paths", Array{stubs}}};
    const Obj settings{{"configuration", Obj{{"environment", env}}},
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
    sources_.remove(uri);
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
    if (!pos.isEmpty() && method != "semanticTokens/full" && method != "diagnostic" &&
        method != "documentSymbol")
        params["position"] = pos;
    auto result = rpc("textDocument/" + method, params);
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
        for (const QJsonValue value : entries) {
            auto item = value.toObject();
            const auto label = item["label"].toString();
            if (!label.startsWith(name) || label.isEmpty())
                continue;
            const auto detail = item["detail"].toString();
            if (!detail.isEmpty() && !detail.contains(label))
                item["detail"] = label + " : " + detail;
            item["documentation"] = as_text(item.value("documentation"));
            (name == label ? exact : other).append(item);
        }
        for (const auto& it : std::as_const(other))
            exact.append(it);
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
