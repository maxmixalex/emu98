#pragma once
#include <QJsonObject>
#include <QHash>
#include <QTextCursor>
#include <memory>

namespace emu98::desktop {
class SourceModel;

// Both the embedded client and --lsp use this JSON-RPC dispatcher. Documents
// are synchronized as full text and positions are UTF-16 code units.
class LanguageServer {
  public:
    QJsonObject dispatch(const QJsonObject& message);
    bool exiting = false;

  private:
    bool initialized_ = false;
    bool shutdown_ = false;
    QHash<QString, std::shared_ptr<SourceModel>> files_;
};

class LanguageClient {
  public:
    LanguageClient();
    void open(const QString& language);
    QJsonValue query(const QString& feature, const QTextCursor& cursor);

  private:
    LanguageServer server_;
    QString language_;
    int id_ = 0, version_ = 0, revision_ = -1;
    QJsonObject send(const QString& method, const QJsonObject& params, bool notify = false);
};
int serve_language_requests();
} // namespace emu98::desktop
