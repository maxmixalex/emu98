#include "localization.hpp"

#include <QCoreApplication>
#include <QFile>
#include <QJsonDocument>
#include <QLocale>
#include <QSettings>
#include <QVariant>

#include <algorithm>

namespace emu98::desktop {
namespace {
bool known_language(const QString& code) {
    return std::any_of(ui_languages.begin(), ui_languages.end(), [&code](const auto& language) {
        return code == QString::fromLatin1(language.code);
    });
}
} // namespace

QString ui(const char* text) {
    return QCoreApplication::translate("Emu98", text);
}

QString preferred_language() {
    const QSettings settings;
    const auto saved = settings.value(QStringLiteral("ui/language")).toString();
    if (known_language(saved))
        return saved;
    const auto system = QLocale::system().name();
    if (system == QStringLiteral("zh_CN") || system == QStringLiteral("zh_SG"))
        return QStringLiteral("zh_CN");
    const auto language = system.section(QLatin1Char('_'), 0, 0);
    return known_language(language) ? language : QStringLiteral("en");
}

QString active_language() {
    return QCoreApplication::instance()->property("emu98-language").toString();
}

void save_language(const QString& code) {
    if (!known_language(code))
        return;
    QSettings settings;
    settings.setValue(QStringLiteral("ui/language"), code);
}

UiTranslator::UiTranslator(const QString& language) {
    if (!known_language(language) || language == QStringLiteral("en"))
        return;
    QFile file(QStringLiteral(":/emu98/i18n/") + language + QStringLiteral(".json"));
    if (file.open(QIODevice::ReadOnly) && file.size() <= 256 * 1024)
        messages_ = QJsonDocument::fromJson(file.readAll()).object();
}

QString UiTranslator::translate(const char* context, const char* source_text, const char*,
                                int) const {
    // Only our frontend and common Qt dialog controls, not guest or debugger data.
    const auto scope = QByteArray(context);
    if (scope != "Emu98" && scope != "QPlatformTheme" && scope != "QDialogButtonBox" &&
        scope != "QMessageBox" && scope != "QFileDialog" && scope != "QColorDialog" &&
        scope != "QInputDialog")
        return {};
    return messages_.value(QString::fromUtf8(source_text)).toString();
}

bool UiTranslator::isEmpty() const {
    return messages_.isEmpty();
}
} // namespace emu98::desktop
