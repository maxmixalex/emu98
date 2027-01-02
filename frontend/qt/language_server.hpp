#pragma once
#include <QJsonObject>
#include <QHash>
#include <QTextCursor>
#include <memory>

namespace emu98::desktop {
struct SourceModel;
class PythonLanguage;
class LuaLanguage;

// Both the embedded client and --lsp use this JSON-RPC dispatcher. Documents
// are synchronized as full text and positions are UTF-16 code units.
class LanguageServer {
  public:
    QJsonObject dispatch(const QJsonObject& message);
    bool exiting = false;

  private:
    QString locale_;
    bool initialized_ = false;
    bool shutdown_ = false;
    QHash<QString, std::shared_ptr<SourceModel>> files_;
    std::shared_ptr<PythonLanguage> python_;
    std::shared_ptr<LuaLanguage> lua_;
};

class LanguageClient {
  public:
    LanguageClient();
    void open(const QString& language, const QString& file = {}, bool graph_modules = true);
    QString uri() const {
        return uri_;
    }
    QJsonValue query(const QString& feature, const QTextCursor& cursor);

  private:
    LanguageServer server_;
    bool graph_modules_ = true;
    QString language_, uri_, locale_;
    void initialize();
    int id_ = 0, version_ = 0, revision_ = -1;
    QJsonObject send(const QString& method, const QJsonObject& params, bool notify = false);
};
int serve_language_requests();
} // namespace emu98::desktop
