#include "lua_language.hpp"
#include "localization.hpp"
#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QStandardPaths>
#include <QUrl>
#include <QSet>

namespace emu98::desktop {
namespace {
using Obj = QJsonObject;
using Array = QJsonArray;
// The declarations stay identical in every locale. Only translate the
// prose in LuaCATS comments, before EmmyLua indexes the workspace.
bool write_declarations(const QString& target, const QString& locale) {
    QFile stub(":/types/emu98.lua"), out(target);
    if (!stub.open(QIODevice::ReadOnly) || !out.open(QIODevice::WriteOnly))
        return false;
    // Resource files retain checkout line endings. A trailing CR changes the
    // catalog key and makes every translated hover fall back to English.
    auto lines = QString::fromUtf8(stub.readAll()).replace("\r\n", "\n").split('\n');
    const auto language = locale.left(2).toLower();
    QFile translations(":/types/lua_api.json");
    if (!language.isEmpty() && language != "en" && translations.open(QIODevice::ReadOnly)) {
        const auto catalog = QJsonDocument::fromJson(translations.readAll()).object();
        for (auto& line : lines) {
            if (!line.startsWith("---"))
                continue;
            qsizetype start = 3;
            if (line.startsWith("---@field ")) {
                const auto name_end = line.indexOf(' ', 10);
                if (name_end < 0)
                    continue;
                start = line.indexOf(' ', name_end + 1) + 1;
                if (!start)
                    continue;
            } else if (line.startsWith("---@"))
                continue;
            const auto localized =
                catalog.value(line.mid(start)).toObject().value(language).toString();
            if (!localized.isEmpty())
                line = line.left(start) + localized;
        }
    }
    const auto data = lines.join('\n').toUtf8();
    return out.write(data) == data.size() && out.flush();
}
QString uri_of(const QString& file) {
    return QUrl::fromLocalFile(file).toString(QUrl::FullyEncoded);
}
Array tokens(const Array& data, const QStringList& legend) {
    static const QStringList kinds{"variable", "function",   "parameter", "property",
                                   "class",    "namespace",  "keyword",   "number",
                                   "string",   "enumMember", "method"};
    int line = 0, col = 0, last_line = 0, last_col = 0;
    Array out;
    for (qsizetype i = 0; i + 4 < data.size(); i += 5) {
        line += data[i].toInt();
        col = (data[i].toInt() ? 0 : col) + data[i + 1].toInt();
        auto type = legend.value(data[i + 3].toInt());
        if (type == "type")
            type = "class";
        int role = int(kinds.indexOf(type));
        if (role < 0)
            continue;
        out.append(line - last_line);
        out.append(line == last_line ? col - last_col : col);
        out.append(data[i + 2]);
        out.append(role);
        out.append((data[i + 4].toInt() & 512) ? 1 : 0);
        last_line = line;
        last_col = col;
    }
    return out;
}
} // namespace
LuaLanguage::LuaLanguage(const QString& locale) {
    if (!scratch_.isValid())
        return;
    auto exe = QCoreApplication::applicationDirPath() + "/runtime/emmylua_ls";
#ifdef Q_OS_WIN
    exe += ".exe";
#endif
    if (!QFileInfo::exists(exe))
        exe = QStandardPaths::findExecutable("emmylua_ls");
    QFile config(scratch_.filePath(".emmyrc.json"));
    if (exe.isEmpty() || !write_declarations(scratch_.filePath("emu98.lua"), locale) ||
        !config.open(QIODevice::WriteOnly))
        return;
    // Host fields such as emu.cycles and calc.cpu.r0 are live observations.
    // Replacing a second read with a saved local changes the result after run().
    config.write(
        R"({"runtime":{"version":"Lua5.4"},"diagnostics":{"disable":["preferred-local-alias"]}})");
    config.close();
    server_.setWorkingDirectory(scratch_.path());
    server_.setStandardErrorFile(QProcess::nullDevice());
    server_.start(exe, {"--resources-path", "none", "--log-path", "none"});
    if (!server_.waitForStarted(2500))
        return;
    const auto root = uri_of(scratch_.path());
    const Obj semantic{{"requests", Obj{{"full", true}}},
                       {"tokenTypes", Array{}},
                       {"tokenModifiers", Array{}},
                       {"formats", Array{"relative"}}};
    const Obj doc{{"diagnostic", Obj{}},
                  {"hover", Obj{{"contentFormat", Array{"markdown"}}}},
                  {"semanticTokens", semantic}};
    const auto caps =
        rpc("initialize", {{"processId", QCoreApplication::applicationPid()},
                           {"rootUri", root},
                           {"locale", locale},
                           {"workspaceFolders", Array{Obj{{"name", "Emu98"}, {"uri", root}}}},
                           {"capabilities", Obj{{"workspace", Obj{}},
                                                {"window", Obj{{"workDoneProgress", true}}},
                                                {"textDocument", doc}}}})["capabilities"];
    if (!caps.isObject())
        return;
    for (const auto& k : caps["semanticTokensProvider"]["legend"]["tokenTypes"].toArray())
        legend_.append(k.toString());
    rpc("initialized", {}, true);
    // Startup indexing is asynchronous and replaces the open-file map.
    // Await its end notification before sending any unsaved buffers.
    if (!receive(true).toBool())
        return;
    ready_ = true;
}
void LuaLanguage::sync(const QString& uri, const QString& text, int version) {
    if (!ready_)
        return;
    const bool fresh = !paths_.contains(uri);
    if (fresh)
        paths_[uri] = uri_of(scratch_.filePath(QString::number(++next_) + ".lua"));
    Obj doc{{"uri", paths_.value(uri)}, {"version", version}};
    if (fresh) {
        doc["languageId"] = "lua";
        doc["text"] = text;
        rpc("textDocument/didOpen", {{"textDocument", doc}}, true);
        // EmmyLua handles didOpen asynchronously. Until the file is in its
        // analysis database a query returns null, not an empty token list.
        const Obj identity{{"textDocument", Obj{{"uri", paths_.value(uri)}}}};
        for (int attempt = 0; ready_ && attempt < 12; ++attempt) {
            if (rpc("textDocument/semanticTokens/full", identity).isObject())
                break;
        }
    } else
        rpc("textDocument/didChange",
            {{"textDocument", doc}, {"contentChanges", Array{Obj{{"text", text}}}}}, true);
}
void LuaLanguage::close(const QString& uri) {
    if (paths_.contains(uri))
        rpc("textDocument/didClose", {{"textDocument", Obj{{"uri", paths_.take(uri)}}}}, true);
}
QJsonValue LuaLanguage::request(const QString& method, const QString& uri, const Obj& where) {
    if (!ready_) {
        if (method == "diagnostic") {
            const Obj zero{{"line", 0}, {"character", 0}};
            return Obj{
                {"items", Array{Obj{{"range", Obj{{"start", zero}, {"end", zero}}},
                                    {"severity", 2},
                                    {"message", ui("EmmyLua language server unavailable.")}}}}};
        }
        return {};
    }
    Obj params{{"textDocument", Obj{{"uri", paths_.value(uri)}}}};
    if (!where.isEmpty())
        params["position"] = where;
    auto result = rpc("textDocument/" + method, params);
    if (method == "documentSymbol")
        return result.toArray();
    if (method == "semanticTokens/full")
        return Obj{{"data", tokens(result["data"].toArray(), legend_)}};
    if (method == "completion") {
        static const QSet<QString> excluded{
            "os",        "io",       "debug",          "package", "require",      "load",
            "dofile",    "loadfile", "collectgarbage", "warn",    "setmetatable", "rawset",
            "coroutine", "dump"};
        Array out;
        const auto items = result.isArray() ? result.toArray() : result["items"].toArray();
        for (const auto& item : items)
            if (!excluded.contains(item.toObject()["label"].toString()))
                out.append(item);
        return out;
    }
    if (method == "definition") {
        if (result.isArray() && result.toArray().isEmpty())
            return {};
        auto dest = (result.isArray() ? result.toArray().first() : result).toObject();
        const auto mapped = paths_.key(dest["uri"].toString());
        if (mapped.isEmpty())
            return {};
        dest["uri"] = mapped;
        return dest;
    }
    if (method == "hover" && result["contents"].isObject()) {
        auto item = result.toObject();
        item["contents"] = Array{result["contents"]};
        return item;
    }
    return result;
}
} // namespace emu98::desktop
