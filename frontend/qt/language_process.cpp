#include "language_process.hpp"
#include <QElapsedTimer>
#include <QJsonDocument>
namespace emu98::desktop {
using Obj = QJsonObject;
LanguageProcess::~LanguageProcess() {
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
void LanguageProcess::write(const Obj& envelope) {
    const auto payload = QJsonDocument(envelope).toJson(QJsonDocument::Compact);
    server_.write("Content-Length: " + QByteArray::number(payload.size()) + "\r\n\r\n" + payload);
}
QJsonValue LanguageProcess::rpc(const QString& method, const Obj& params, bool notification) {
    if (server_.state() != QProcess::Running)
        return {};
    Obj envelope{{"jsonrpc", "2.0"}, {"method", method}, {"params", params}};
    if (!notification)
        envelope["id"] = ++sequence_;
    write(envelope);
    if (notification)
        return {};
    return receive(false);
}
QJsonValue LanguageProcess::receive(bool indexing) {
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
                    if (indexing && reply["method"] == "$/progress" &&
                        reply["params"]["value"]["kind"] == "end")
                        return true;
                    if (reply.contains("id"))
                        write({{"jsonrpc", "2.0"}, {"id", reply["id"]}, {"result", QJsonValue()}});
                    continue;
                }
                if (!indexing && reply["id"].toInt() == sequence_)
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
} // namespace emu98::desktop
