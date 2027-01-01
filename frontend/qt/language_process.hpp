#pragma once
#include <QProcess>
#include <QJsonObject>
namespace emu98::desktop {
// Shared JSON-RPC framing, server lifetime and timeouts for ty and EmmyLua.
class LanguageProcess {
  protected:
    ~LanguageProcess();
    QProcess server_;
    bool ready_ = false;
    QJsonValue receive(bool indexing);
    QJsonValue rpc(const QString& method, const QJsonObject& params, bool notification = false);

  private:
    QByteArray input_;
    int sequence_ = 0;
    void write(const QJsonObject& envelope);
};
} // namespace emu98::desktop
