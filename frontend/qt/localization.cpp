#include <QDialog>
#include <QPlainTextEdit>
#include "localization.hpp"

#include <QCoreApplication>
#include <QFile>
#include <QJsonDocument>
#include <QLocale>
#include "app_settings.hpp"
#include <QVariant>
#include <QAction>
#include <QAbstractButton>
#include <QDockWidget>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QToolBar>
#include <QWidget>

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

QString localized_error(const char* message) {
    const auto text = QString::fromUtf8(message);
    if (text.compare(QStringLiteral("Storage operation cancelled"), Qt::CaseInsensitive) == 0 ||
        text.compare(QStringLiteral("SD edit cancelled"), Qt::CaseInsensitive) == 0 ||
        text.compare(QStringLiteral("SD export cancelled"), Qt::CaseInsensitive) == 0)
        return ui("Storage operation cancelled");
    if (text == QLatin1String("Wrong snapshot flash baseline size") ||
        text == QLatin1String("Snapshot requires the exact original flash"))
        return ui("This state belongs to a different ROM. Open the original ROM and try again.");
    if (text ==
        QLatin1String("Snapshot requires the exact attached external SD image and access mode"))
        return ui("Insert the SD image used when saving this state, with the same contents and "
                  "read/write mode.");
    if (text == QLatin1String("Snapshot requires the exact read-only sparse SD image") ||
        text == QLatin1String("Snapshot requires the exact read-only SD image"))
        return ui("Insert the original read-only SD image and try again.");
    // Interpolate guest input only after translating the fixed text.
    // A key name or address must never become part of the catalog key.
    static constexpr std::pair<const char*, const char*> details[]{
        {"unknown key: ", "Unknown key %1"},
        {"unknown MMIO read: ", "Unknown MMIO read at %1"},
        {"unknown MMIO write: ", "Unknown MMIO write at %1"},
        {"unmapped memory read: ", "Unmapped memory read at %1"},
        {"unmapped memory write: ", "Unmapped memory write at %1"},
        {"Unsupported machine profile: ", "Unsupported machine profile: %1"},
        {"invalid/duplicate native storage file: ", "Invalid or duplicate file: %1"},
        {"native Bfile syscall timed out: ", "Bfile call timed out: %1"},
        {"Register assertion failed: ", "Register assertion failed: %1"},
        {"Memory assertion failed: ", "Memory assertion failed: %1"},
    };
    for (const auto& [prefix, pattern] : details) {
        const auto head = QLatin1String(prefix);
        if (text.startsWith(head, Qt::CaseInsensitive))
            return ui(pattern).arg(text.mid(head.size()));
    }
    return ui(message);
}

QString preferred_language() {
    const AppSettings settings;
    auto saved = settings.value(QStringLiteral("ui/language")).toString();
    if (known_language(saved))
        return saved;
    const auto system = QLocale::system().name();
    if (system == QStringLiteral("zh_CN") || system == QStringLiteral("zh_SG"))
        return QStringLiteral("zh_CN");
    const auto language = system.section(QLatin1Char('_'), 0, 0);
    return known_language(language) ? language : QStringLiteral("en");
}

QString display_size(qulonglong bytes, int style) {
    const QLocale locale(active_language());
    if (style == 2)
        return locale.toString(qulonglong(bytes)) + QStringLiteral(" B");
    if (bytes < (style == 1 ? 1000u : 1024u))
        return ui("%1 bytes").arg(locale.toString(qulonglong(bytes)));
    return locale.formattedDataSize(
        qint64(bytes), 2, style == 1 ? QLocale::DataSizeSIFormat : QLocale::DataSizeIecFormat);
}
QString active_language() {
    return QCoreApplication::instance()->property("emu98-language").toString();
}

void save_language(const QString& code) {
    if (!known_language(code))
        return;
    AppSettings settings;
    settings.setValue(QStringLiteral("ui/language"), code);
}

bool set_ui_language(const QString& code, bool persist) {
    auto* app = QCoreApplication::instance();
    if (!known_language(code) || !app)
        return false;
    auto* old = app->findChild<QTranslator*>(QStringLiteral("emu98-translator"),
                                             Qt::FindDirectChildrenOnly);
    auto* next = new UiTranslator(code);
    if (code != QStringLiteral("en") && next->isEmpty()) {
        delete next;
        return false;
    }
    next->setParent(app);
    next->setObjectName(QStringLiteral("emu98-translator"));
    app->setProperty("emu98-language", code);
    // Removing a translator emits LanguageChange synchronously. Avoid
    // rebuilding dynamic menus and trees in an intermediate English locale.
    if (!next->isEmpty())
        app->installTranslator(next);
    if (old) {
        app->removeTranslator(old);
        delete old;
    }
    if (persist)
        save_language(code);
    return true;
}

void translate_object(QObject* object) {
    const auto translated = [object](const char* property) {
        const auto source = object->property(property).toString();
        return source.isEmpty() ? QString{} : ui(source.toUtf8().constData());
    };
    if (const auto text = translated("emu98-caption"); !text.isEmpty()) {
        if (auto* action = qobject_cast<QAction*>(object))
            action->setText(text);
        else if (auto* menu = qobject_cast<QMenu*>(object))
            menu->setTitle(text);
        else if (auto* button = qobject_cast<QAbstractButton*>(object))
            button->setText(text);
        else if (auto* label = qobject_cast<QLabel*>(object))
            label->setText(text);
        else if (auto* dock = qobject_cast<QDockWidget*>(object))
            dock->setWindowTitle(text);
        else if (auto* dialog = qobject_cast<QDialog*>(object))
            dialog->setWindowTitle(text + " - Emu98");
        else if (auto* toolbar = qobject_cast<QToolBar*>(object))
            toolbar->setWindowTitle(text);
    }
    if (const auto text = translated("emu98-hint"); !text.isEmpty()) {
        if (auto* action = qobject_cast<QAction*>(object))
            action->setToolTip(text);
        else if (auto* widget = qobject_cast<QWidget*>(object))
            widget->setToolTip(text);
    }
    if (const auto text = translated("emu98-placeholder"); !text.isEmpty()) {
        if (auto* edit = qobject_cast<QLineEdit*>(object)) {
            edit->setPlaceholderText(text);
        } else if (auto* plain = qobject_cast<QPlainTextEdit*>(object)) {
            plain->setPlaceholderText(text);
        }
    }
}

void retranslate_children(QObject* root) {
    for (auto* object : root->findChildren<QObject*>())
        translate_object(object);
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
