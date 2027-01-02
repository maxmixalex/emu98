#include "language_server.hpp"
#include "basic_language.hpp"
#include "lua_language.hpp"
#include "localization.hpp"
#include "python_language.hpp"
#include <QJsonArray>
#include <QJsonDocument>
#include <QUrl>
#include <cstdio>
#ifdef Q_OS_WIN
#include <fcntl.h>
#include <io.h>
#endif

namespace emu98::desktop {
namespace {
using Obj = QJsonObject;
using Array = QJsonArray;
Obj point(int line, int column) {
    return {{"line", line}, {"character", column}};
}

} // namespace
struct SourceModel {
    QString language;
    int version = 0;
    std::unique_ptr<basic::LanguageModel> basic;
    std::shared_ptr<LuaLanguage> lua;
    std::shared_ptr<PythonLanguage> python;
    QJsonValue request(const QString& method, const QString& uri, const Obj& where) const {
        if (basic)
            return basic->request(method, uri, where);
        if (lua)
            return lua->request(method, uri, where);
        if (python)
            return python->request(method, uri, where);
        return QJsonValue(QJsonValue::Undefined);
    }
};
Obj LanguageServer::dispatch(const Obj& message) {
    const auto method = message["method"].toString();
    const auto params = message["params"].toObject();
    const auto id = message.value("id");
    const auto error = [&](int code, const QString& text) -> Obj {
        if (id.isUndefined())
            return {};
        return {{"jsonrpc", "2.0"}, {"id", id}, {"error", Obj{{"code", code}, {"message", text}}}};
    };
    const auto ok = [&](const QJsonValue& result) -> Obj {
        if (id.isUndefined())
            return {};
        return {{"jsonrpc", "2.0"}, {"id", id}, {"result", result}};
    };
    if (method == "exit") {
        exiting = true;
        return {};
    }
    if (shutdown_)
        return error(-32600, "Server shut down");
    if (method == "initialize") {
        initialized_ = true;
        locale_ = params["locale"].toString("en");
        const Obj features{
            {"textDocumentSync", 1},
            {"hoverProvider", true},
            {"inlayHintProvider", true},
            {"semanticTokensProvider",
             Obj{{"full", true},
                 {"legend", Obj{{"tokenTypes", Array{"variable", "function", "parameter",
                                                     "property", "class", "namespace", "keyword",
                                                     "number", "string", "enumMember", "method"}},
                                {"tokenModifiers", Array{"defaultLibrary"}}}}}},
            {"definitionProvider", true},
            {"completionProvider", Obj{{"triggerCharacters", Array{"."}}}},
            {"documentSymbolProvider", true},
            {"signatureHelpProvider", Obj{{"triggerCharacters", Array{"(", ","}}}},
            {"diagnosticProvider",
             Obj{{"interFileDependencies", true}, {"workspaceDiagnostics", false}}}};
        return ok(Obj{{"capabilities", features}, {"serverInfo", Obj{{"name", "Emu98"}}}});
    }
    if (!initialized_)
        return error(-32002, "Server not initialized");
    if (method == "shutdown") {
        shutdown_ = true;
        return ok({});
    }
    if (!method.startsWith("textDocument/"))
        return error(-32601, "Unknown method");
    auto doc = params["textDocument"].toObject();
    const auto uri = doc["uri"].toString();
    if (uri.isEmpty())
        return error(-32602, "Missing URI");
    if (method == "textDocument/didClose") {
        auto previous = files_.take(uri);
        if (previous && previous->lua)
            previous->lua->close(uri);
        if (previous && previous->python) {
            previous->python->close(uri);
            previous.reset();
            if (python_.use_count() == 1)
                python_.reset();
        }
        return {};
    }
    if (method == "textDocument/didOpen" || method == "textDocument/didChange") {
        bool change = method.endsWith("Change");
        auto file = files_.value(uri);
        if (change && (!file || doc["version"].toInt() <= file->version))
            return {};
        const auto edits = params["contentChanges"].toArray();
        if (change && edits.empty())
            return {};
        QString text = change ? edits.last()["text"].toString() : doc["text"].toString();
        text.replace("\r\n", "\n");
        if (text.size() > 1024 * 1024) {
            files_.remove(uri);
            return {};
        }
        const auto lang = change ? file->language : doc["languageId"].toString();
        auto model = std::make_shared<SourceModel>();
        model->language = lang;
        model->version = doc["version"].toInt();
        if (lang == "casio-basic")
            model->basic = std::make_unique<basic::LanguageModel>(text);
        else if (lang == "lua") {
            if (!lua_)
                lua_ = std::make_shared<LuaLanguage>(locale_);
            model->lua = lua_;
            lua_->sync(uri, text, model->version);
        } else if (lang == "casio-python" || lang == "python") {
            if (!python_)
                python_ = std::make_shared<PythonLanguage>(uri, doc["graphModules"].toBool(true));
            model->python = python_;
            python_->sync(uri, text, model->version);
        }
        files_[uri] = std::move(model);
        return {};
    }
    if (auto docModel = files_.value(uri)) {
        const auto value =
            method == "textDocument/inlayHint"
                ? (docModel->python
                       ? docModel->python->request("inlayHint", uri, params["range"].toObject())
                       : QJsonValue(Array{}))
                : docModel->request(method.mid(13), uri, params["position"].toObject());
        if (!value.isUndefined())
            return ok(value);
        return error(-32601, "Unknown request");
    }
    return error(-32602, "Unknown document");
}

LanguageClient::LanguageClient() {
    initialize();
}
void LanguageClient::initialize() {
    locale_ = active_language();
    send("initialize",
         Obj{{"processId", QJsonValue()}, {"locale", locale_}, {"capabilities", Obj{}}});
    send("initialized", {}, true);
}
Obj LanguageClient::send(const QString& method, const Obj& params, bool notify) {
    Obj msg{{"jsonrpc", "2.0"}, {"method", method}, {"params", params}};
    if (!notify)
        msg["id"] = ++id_;
    return server_.dispatch(msg);
}
void LanguageClient::open(const QString& language, const QString& file, bool graph_modules) {
    graph_modules_ = graph_modules;
    if (version_)
        send("textDocument/didClose", Obj{{"textDocument", Obj{{"uri", uri_}}}}, true);
    version_ = 0;
    revision_ = -1;
    language_ = language;
    uri_ = file.isEmpty() ? QStringLiteral("untitled:emu98")
                          : QUrl::fromLocalFile(file).toString(QUrl::FullyEncoded);
}
QJsonValue LanguageClient::query(const QString& feature, const QTextCursor& cursor) {
    if (language_.isEmpty() || cursor.isNull())
        return {};
    if (language_ == "lua" && locale_ != active_language()) {
        server_ = {};
        version_ = 0;
        revision_ = -1;
        initialize();
    }
    const Obj doc{{"uri", uri_}};
    if (revision_ != cursor.document()->revision()) {
        revision_ = cursor.document()->revision();
        const auto text = cursor.document()->toPlainText();
        if (!version_) {
            send("textDocument/didOpen",
                 Obj{{"textDocument", Obj{{"uri", uri_},
                                          {"version", ++version_},
                                          {"languageId", language_},
                                          {"graphModules", graph_modules_},
                                          {"text", text}}}},
                 true);
        } else {
            send("textDocument/didChange",
                 Obj{{"textDocument", Obj{{"uri", uri_}, {"version", ++version_}}},
                     {"contentChanges", Array{Obj{{"text", text}}}}},
                 true);
        }
    }
    return send("textDocument/" + feature,
                Obj{{"textDocument", doc},
                    {"position", point(cursor.blockNumber(), cursor.positionInBlock())}})["result"];
}

int serve_language_requests() {
#ifdef Q_OS_WIN
    _setmode(_fileno(stdin), _O_BINARY);
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    LanguageServer server;
    while (!server.exiting) {
        int count = 0;
        char header[1024];
        while (true) {
            if (!std::fgets(header, sizeof(header), stdin))
                return 0;
            const auto line = QByteArray(header).trimmed();
            if (line.isEmpty())
                break;
            if (line.toLower().startsWith("content-length:"))
                count = line.mid(15).trimmed().toInt();
        }
        if (count <= 0 || count > 8 * 1024 * 1024)
            return 1;
        QByteArray body(count, Qt::Uninitialized);
        if (std::fread(body.data(), 1, size_t(count), stdin) != size_t(count))
            return 1;
        const auto json = QJsonDocument::fromJson(body);
        const auto reply = json.isObject()
                               ? server.dispatch(json.object())
                               : Obj{{"jsonrpc", "2.0"},
                                     {"id", QJsonValue()},
                                     {"error", Obj{{"code", -32700}, {"message", "Parse error"}}}};
        if (reply.isEmpty())
            continue;
        const auto out = QJsonDocument(reply).toJson(QJsonDocument::Compact);
        std::fprintf(stdout, "Content-Length: %d\r\n\r\n", int(out.size()));
        std::fwrite(out.constData(), 1, size_t(out.size()), stdout);
        std::fflush(stdout);
    }
    return 0;
}
} // namespace emu98::desktop
