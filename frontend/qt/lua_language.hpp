#pragma once
#include "language_process.hpp"
#include <QTemporaryDir>
#include <QHash>
namespace emu98::desktop {
class LuaLanguage : private LanguageProcess {
  public:
    explicit LuaLanguage(const QString& locale);
    void sync(const QString& uri, const QString& text, int version);
    void close(const QString& uri);
    QJsonValue request(const QString& method, const QString& uri, const QJsonObject& where);

  private:
    QTemporaryDir scratch_;
    QHash<QString, QString> paths_;
    QStringList legend_;
    int next_ = 0;
};
} // namespace emu98::desktop
