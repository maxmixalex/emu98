#pragma once
#include <QHash>
#include <optional>
#include <QJsonArray>
#include <QJsonObject>
#include <QProcess>
#include <QTemporaryDir>
namespace emu98::desktop {
// One persistent Astral ty workspace for the open Python documents.
class PythonLanguage {
  public:
    PythonLanguage(const QString& uri, bool graph_modules);
    ~PythonLanguage();
    void sync(const QString& uri, const QString& text, int version);
    void close(const QString& uri);
    QJsonValue request(const QString& method, const QString& uri, const QJsonObject& pos);

  private:
    bool graph_modules_;
    QTemporaryDir scratch_;
    QProcess server_;
    QByteArray input_;
    int sequence_ = 0;
    bool ready_ = false;
    QHash<QString, QString> paths_, sources_;
    QHash<QString, qint64> timestamps_;
    QStringList legend_;
    QHash<QString, QJsonArray> members_;
    QHash<int, QString> builtin_owners_;
    QHash<QString, QJsonArray> raw_tokens_;
    QJsonArray raw_tokens(const QJsonObject& doc);
    QHash<QString, QJsonObject> desktop_builtins_;
    QString builtin_owner(const QJsonValue& location);
    QJsonArray module_members(const QString& module);
    QJsonArray import_candidates(const QString& source, const QString& prefix, bool annotation);
    std::optional<QJsonArray> import_list(const QString& uri, const QJsonObject& pos,
                                          QString& member_of) const;
    struct Results {
        QHash<int, QString> by_line;
        QHash<QString, QString> by_name;
    };
    QHash<QString, Results> inferred_;
    const Results& returns(const QString& file);
    QString return_at(const QJsonObject& params);
    void write(const QJsonObject& envelope);
    QJsonValue rpc(const QString& method, const QJsonObject& params, bool notification = false);
    void refresh_files(const QString& uri);
};
} // namespace emu98::desktop
