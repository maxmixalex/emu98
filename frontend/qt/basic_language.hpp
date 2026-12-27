#pragma once
#include <QJsonObject>
#include <memory>
namespace emu98::desktop::basic {
class LanguageModel {
  public:
    explicit LanguageModel(const QString& text);
    QJsonValue request(const QString& method, const QString& uri,
                       const QJsonObject& position) const;

  private:
    struct Data;
    std::shared_ptr<Data> data;
};
} // namespace emu98::desktop::basic
