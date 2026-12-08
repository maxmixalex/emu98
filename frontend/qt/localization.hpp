#pragma once
#include <QJsonObject>
#include <QString>
#include <QTranslator>

#include <array>

namespace emu98::desktop {
struct UiLanguage {
    const char* code;
    const char* name;
};
inline constexpr std::array<UiLanguage, 7> ui_languages{{
    {"en", "English"},
    {"es", "Español"},
    {"de", "Deutsch"},
    {"fr", "Français"},
    {"pt", "Português"},
    {"zh_CN", "简体中文"},
    {"ja", "日本語"},
}};
QString ui(const char* text);
QString preferred_language();
QString active_language();
void save_language(const QString& code);

// Embedded, source-keyed catalogs avoid a runtime dependency on Qt Linguist.
class UiTranslator final : public QTranslator {
  public:
    explicit UiTranslator(const QString& language);
    QString translate(const char* context, const char* source_text, const char* disambiguation,
                      int n) const override;
    bool isEmpty() const override;

  private:
    QJsonObject messages_;
};
} // namespace emu98::desktop
