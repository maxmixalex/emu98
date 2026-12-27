#pragma once
#include <QJsonObject>
#include <QString>
#include <QObject>
#include <QVariant>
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
QString localized_error(const char* message);
QString preferred_language();
QString active_language();
QString display_size(qulonglong bytes, int style = 0);
void save_language(const QString& code);
bool set_ui_language(const QString& code, bool persist = true);
void translate_object(QObject* object);
void retranslate_children(QObject* root);

template <class T> T* caption(T* object, const char* source) {
    object->setProperty("emu98-caption", QString::fromUtf8(source));
    translate_object(object);
    return object;
}
template <class T> T* hint(T* object, const char* source) {
    object->setProperty("emu98-hint", QString::fromUtf8(source));
    translate_object(object);
    return object;
}
template <class T> T* placeholder(T* object, const char* source) {
    object->setProperty("emu98-placeholder", QString::fromUtf8(source));
    translate_object(object);
    return object;
}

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
