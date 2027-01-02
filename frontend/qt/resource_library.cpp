#include "resource_library.hpp"
#include <QDesktopServices>
#include <QUrl>
#include "emu98/types.hpp"

#include <QCoreApplication>
#include <QApplication>
#include <QStyle>
#include <QStyleFactory>
#include <QTemporaryFile>
#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include "localization.hpp"
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLockFile>
#include <QRegularExpression>
#include <QSaveFile>
#include "app_settings.hpp"
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QUuid>
#include <QVariant>

#include <array>
#include <algorithm>
#include <QMap>
#include <utility>

namespace emu98::desktop {
namespace {
constexpr qint64 archive_limit = 96 * 1024 * 1024;
constexpr qint64 file_limit = 8 * 1024 * 1024;
void check(bool valid, const char* message) {
    if (!valid)
        throw Fault(message);
}
QString suffix(const QString& category) {
    if (category == QStringLiteral("hotkey"))
        return QStringLiteral(".e98hotkey");
    if (category == QStringLiteral("editor"))
        return QStringLiteral(".e98editor");
    if (category == QStringLiteral("script"))
        return QStringLiteral(".lua");
    if (category == QStringLiteral("lcd"))
        return QStringLiteral(".e98lcd");
    if (category == QStringLiteral("skin"))
        return QStringLiteral(".e98skin");
    if (category == QStringLiteral("layout"))
        return QStringLiteral(".e98layout");
    throw Fault("Unknown personalization resource category");
}
bool safe_component(const QString& name) {
    // Portable across Windows/Unix, including Windows reserved device names.
    static const QRegularExpression reserved(
        QStringLiteral(R"(\A(?:CON|PRN|AUX|NUL|COM[1-9]|LPT[1-9])(?:\.|$))"),
        QRegularExpression::CaseInsensitiveOption);
    if (name.isEmpty() || name.size() > 120 || name.front() == QLatin1Char('.') ||
        name != name.trimmed() || reserved.match(name).hasMatch())
        return false;
    const auto forbidden = QStringLiteral("<>:\"/\\|?*");
    for (auto ch : name)
        if (!ch.isPrint() || forbidden.contains(ch))
            return false;
    return !name.endsWith(QLatin1Char('.'));
}
bool valid_name(const QString& name, const QString& category) {
    return safe_component(name) && name.endsWith(suffix(category), Qt::CaseInsensitive);
}
bool safe_data_path(const QString& path) {
    const auto parts = path.split(QLatin1Char('/'));
    return path.size() <= 512 && parts.size() <= 12 &&
           std::all_of(parts.begin(), parts.end(), safe_component);
}
QString data_root(bool builtin) {
    return QDir(builtin ? QCoreApplication::applicationDirPath() : personalization_root())
        .filePath(QStringLiteral("data"));
}
QString pending_path() {
    return QDir(personalization_root()).filePath(QStringLiteral("restore.e98data"));
}
QByteArray decode64(const QJsonValue& value, qint64 limit) {
    check(value.isString(), "Invalid personalization data");
    const auto encoded = value.toString().toLatin1();
    check(encoded.size() <= limit * 2, "Personalization data exceeds size limit");
    const auto result =
        QByteArray::fromBase64Encoding(encoded, QByteArray::AbortOnBase64DecodingErrors);
    check(bool(result) && result.decoded.size() <= limit, "Invalid personalization base64 data");
    return result.decoded;
}
// Use a bounded, explicit type vocabulary instead of deserializing arbitrary
// QVariant/QDataStream objects supplied by an untrusted archive.
QJsonObject encode_value(const QVariant& value, int depth = 0) {
    check(depth <= 12, "Settings nesting exceeds limit");
    const auto pair = [](const char* type, const QJsonValue& data) {
        return QJsonObject{{QStringLiteral("type"), QString::fromLatin1(type)},
                           {QStringLiteral("value"), data}};
    };
    switch (value.typeId()) {
    case QMetaType::Bool:
        return pair("bool", value.toBool());
    case QMetaType::Int:
        return pair("int", QString::number(value.toInt()));
    case QMetaType::UInt:
        return pair("uint", QString::number(value.toUInt()));
    case QMetaType::LongLong:
        return pair("int64", QString::number(value.toLongLong()));
    case QMetaType::ULongLong:
        return pair("uint64", QString::number(value.toULongLong()));
    case QMetaType::Double:
        return pair("double", value.toDouble());
    case QMetaType::QString:
        return pair("string", value.toString());
    case QMetaType::QByteArray:
        return pair("bytes", QString::fromLatin1(value.toByteArray().toBase64()));
    case QMetaType::QStringList:
        return pair("strings", QJsonArray::fromStringList(value.toStringList()));
    case QMetaType::QVariantList: {
        QJsonArray array;
        for (const auto& item : value.toList())
            array.append(encode_value(item, depth + 1));
        return pair("list", array);
    }
    case QMetaType::QVariantMap: {
        QJsonObject object;
        const auto map = value.toMap();
        for (auto it = map.cbegin(); it != map.cend(); ++it)
            object.insert(it.key(), encode_value(it.value(), depth + 1));
        return pair("map", object);
    }
    default:
        throw Fault("Unsupported settings value in personalization export");
    }
}
QVariant decode_value(const QJsonObject& object, int depth = 0) {
    check(depth <= 12, "Settings nesting exceeds limit");
    const auto type = object.value(QStringLiteral("type")).toString();
    const auto data = object.value(QStringLiteral("value"));
    bool ok = false;
    if (type == QStringLiteral("bool") && data.isBool())
        return data.toBool();
    if (type == QStringLiteral("int")) {
        const auto n = data.toString().toInt(&ok);
        if (ok)
            return n;
    }
    if (type == QStringLiteral("uint")) {
        const auto n = data.toString().toUInt(&ok);
        if (ok)
            return n;
    }
    if (type == QStringLiteral("int64")) {
        const auto n = data.toString().toLongLong(&ok);
        if (ok)
            return n;
    }
    if (type == QStringLiteral("uint64")) {
        const auto n = data.toString().toULongLong(&ok);
        if (ok)
            return n;
    }
    if (type == QStringLiteral("double") && data.isDouble())
        return data.toDouble();
    if (type == QStringLiteral("string") && data.isString())
        return data.toString();
    if (type == QStringLiteral("bytes"))
        return decode64(data, file_limit);
    if (type == QStringLiteral("strings") && data.isArray()) {
        QStringList list;
        for (const auto& item : data.toArray()) {
            check(item.isString(), "Invalid string list");
            list.append(item.toString());
        }
        return list;
    }
    if (type == QStringLiteral("list") && data.isArray()) {
        QVariantList list;
        for (const auto& item : data.toArray())
            list.append(decode_value(item.toObject(), depth + 1));
        return list;
    }
    if (type == QStringLiteral("map") && data.isObject()) {
        QVariantMap map;
        const auto entries = data.toObject();
        for (auto it = entries.begin(); it != entries.end(); ++it)
            map.insert(it.key(), decode_value(it.value().toObject(), depth + 1));
        return map;
    }
    throw Fault("Invalid settings value in personalization archive");
}
struct Personalization {
    QVariantMap settings;
    QMap<QString, QByteArray> files;
};
Personalization parse_archive(const QByteArray& bytes) {
    check(!bytes.isEmpty() && bytes.size() <= archive_limit,
          "Personalization archive exceeds size limit");
    QJsonParseError error;
    const auto doc = QJsonDocument::fromJson(bytes, &error);
    const auto root = doc.object();
    check(error.error == QJsonParseError::NoError &&
              root.value(QStringLiteral("format")).toString() == QStringLiteral("e98data") &&
              root.value(QStringLiteral("version")).toInt() == 1 &&
              root.value(QStringLiteral("settings")).isObject() &&
              root.value(QStringLiteral("files")).isArray(),
          "Invalid personalization archive");
    Personalization result;
    const auto settings = root.value(QStringLiteral("settings")).toObject();
    check(settings.size() <= 4096, "Too many settings entries");
    for (auto it = settings.begin(); it != settings.end(); ++it) {
        const auto key = it.key();
        check(!key.isEmpty() && key.size() <= 512 && !key.contains(QChar(0)) &&
                  !key.startsWith(QLatin1Char('/')) && !key.contains(QLatin1Char('\\')),
              "Invalid settings key");
        result.settings.insert(key, decode_value(it.value().toObject()));
    }
    const auto files = root.value(QStringLiteral("files")).toArray();
    QStringList folded;
    qint64 total = 0;
    for (const auto& item : files) {
        const auto object = item.toObject();
        const auto path = object.value(QStringLiteral("path")).toString();
        check(safe_data_path(path) && !folded.contains(path.toCaseFolded()),
              "Invalid or duplicate personalization file path");
        auto content = decode64(object.value(QStringLiteral("data")), file_limit);
        total += content.size();
        check(total <= 64 * 1024 * 1024 &&
                  QCryptographicHash::hash(content, QCryptographicHash::Sha256).toHex() ==
                      object.value(QStringLiteral("sha256")).toString().toLatin1(),
              "Personalization file checksum or size mismatch");
        folded.append(path.toCaseFolded());
        result.files.insert(path, content);
    }
    return result;
}
QVariantMap current_settings() {
    AppSettings settings;
    settings.setFallbacksEnabled(false);
    QVariantMap values;
    for (const auto& key : settings.allKeys())
        values.insert(key, settings.value(key));
    return values;
}
bool replace_settings(const QVariantMap& values) {
    AppSettings settings;
    settings.setFallbacksEnabled(false);
    settings.clear();
    for (auto it = values.cbegin(); it != values.cend(); ++it)
        settings.setValue(it.key(), it.value());
    settings.sync();
    return settings.status() == AppSettings::NoError;
}
} // namespace
QString file_dialog_directory() {
    const auto recent = AppSettings().value(QStringLiteral("recentBackups")).toStringList();
    for (const auto& path : recent) {
        const QFileInfo file(path);
        if (file.isAbsolute() && file.dir().exists())
            return file.absolutePath();
    }
    const auto docs = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    return !docs.isEmpty() && QDir(docs).exists() ? docs : QDir::homePath();
}

namespace {
QString active_path;
QString system_style;
QString default_path() {
#if defined(Q_OS_WIN) || defined(Q_OS_MACOS)
    return QDir(QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation))
        .filePath(QStringLiteral("Emu98.ini"));
#else
    return QSettings(QSettings::IniFormat, QSettings::UserScope,
                     QCoreApplication::organizationName(), QCoreApplication::applicationName())
        .fileName();
#endif
}
QString portable_root() {
    return QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("user"));
}
QString portable_marker() {
    return QDir(portable_root()).filePath(QStringLiteral(".portable"));
}
} // namespace

void initialize_preferences() {
    active_path = portable_after_restart()
                      ? QDir(portable_root()).filePath(QStringLiteral("Emu98.ini"))
                      : default_path();
    system_style = QApplication::style()->objectName();
}
QString preferences_path() {
    if (!active_path.isEmpty())
        return active_path;
    // The self tests redirect Qt to a private INI tree before creating a window.
    if (QSettings::defaultFormat() == QSettings::IniFormat)
        return QSettings().fileName();
    return default_path();
}
QString personalization_root() {
    return QFileInfo(preferences_path()).absolutePath();
}
bool portable_preferences() {
    return personalization_root() == portable_root();
}
bool portable_after_restart() {
    return QFileInfo(portable_marker()).isFile();
}
void switch_preferences_on_restart(bool portable, bool copy) {
    const auto target = portable ? portable_root() : QFileInfo(default_path()).absolutePath();
    const auto archive = QDir(target).filePath(QStringLiteral("restore.e98data"));
    check(!QFileInfo(target).isSymLink() && QDir().mkpath(target),
          "Cannot create the destination user folder");
    QTemporaryFile probe(QDir(target).filePath(QStringLiteral(".write-XXXXXX")));
    check(probe.open(), "Cannot write to the destination user folder");
    // Reuse the transactional import. It preserves the destination in a
    // recovery archive before replacing anything, including when switching back.
    if (copy) {
        check(!QFileInfo::exists(archive), "A settings import is already pending");
        write_resource(archive, export_personalization());
    }
    try {
        if (portable)
            write_resource(portable_marker(), QByteArrayLiteral("Emu98\n"));
        else
            check(QFile::remove(portable_marker()), "Cannot disable portable settings");
    } catch (...) {
        if (copy)
            (void)QFile::remove(archive);
        throw;
    }
}
void apply_saved_theme() {
    auto name = AppSettings().value("ui/theme").toString();
    if (name.isEmpty() || !QStyleFactory::keys().contains(name, Qt::CaseInsensitive))
        name = system_style;
    if (!name.isEmpty() && QApplication::style()->objectName().compare(name, Qt::CaseInsensitive))
        QApplication::setStyle(name);
}
QString resource_directory(const QString& category, bool builtin) {
    (void)suffix(category);
    return QDir(data_root(builtin)).filePath(category);
}
QStringList resource_files(const QString& category, bool builtin) {
    const QDir directory(resource_directory(category, builtin));
    QStringList result;
    if (QFileInfo(data_root(builtin)).isSymLink() || QFileInfo(directory.path()).isSymLink())
        return result;
    for (const auto& entry :
         directory.entryInfoList(QDir::Files | QDir::NoSymLinks, QDir::Name | QDir::IgnoreCase))
        if (valid_name(entry.fileName(), category) && entry.size() > 0 &&
            entry.size() <= file_limit)
            result.append(
                (builtin ? QStringLiteral("data:built-in/") : QStringLiteral("data:user/")) +
                category + QLatin1Char('/') + entry.fileName());
    return result;
}
QString resource_path(const QString& reference) {
    if (reference == QStringLiteral("builtin:variant/giis-sh3") ||
        reference == QStringLiteral("data:built-in/skin/giis-sh3.e98skin"))
        return resource_path(QStringLiteral("builtin:variant/gii-sh3"));
    // Pre-v5 selection IDs remain readable after the external resource migration.
    if (reference.startsWith(QStringLiteral("builtin:variant/")))
        return resource_path(QStringLiteral("data:built-in/skin/") + reference.mid(16) +
                             QStringLiteral(".e98skin"));
    if (reference == QStringLiteral(":/emu98/skins/fx9860gii.e98skin") ||
        reference == QStringLiteral(":/emu98/skins/fx9860gii-sd.e98skin"))
        return resource_path(QStringLiteral("data:built-in/skin/") +
                             QFileInfo(reference).fileName());
    const bool builtin = reference.startsWith(QStringLiteral("data:built-in/"));
    if (!builtin && !reference.startsWith(QStringLiteral("data:user/")))
        return reference;
    const auto parts = reference.mid(builtin ? 14 : 10).split(QLatin1Char('/'));
    check(parts.size() == 2 && valid_name(parts[1], parts[0]), "Invalid resource reference");
    const auto folder = resource_directory(parts[0], builtin);
    const auto path = QDir(folder).filePath(parts[1]);
    check(!QFileInfo(data_root(builtin)).isSymLink() && !QFileInfo(folder).isSymLink() &&
              !QFileInfo(path).isSymLink(),
          "Symlinked personalization resource");
    return path;
}
QByteArray read_resource(const QString& path, qint64 limit) {
    QFile file(resource_path(path));
    check(!QFileInfo(file.fileName()).isSymLink() && file.open(QIODevice::ReadOnly) &&
              file.size() > 0 && file.size() <= limit,
          "Cannot read personalization resource");
    const auto bytes = file.read(limit + 1);
    check(bytes.size() <= limit && file.atEnd() && file.error() == QFileDevice::NoError,
          "Incomplete personalization resource read");
    return bytes;
}
void write_resource(const QString& path, const QByteArray& bytes) {
    const auto resolved = resource_path(path);
    check(!path.startsWith(QStringLiteral("data:built-in/")) &&
              QDir().mkpath(QFileInfo(resolved).absolutePath()) && !QFileInfo(resolved).isSymLink(),
          "Cannot create personalization resource");
    QSaveFile output(resolved);
    check(output.open(QIODevice::WriteOnly) && output.write(bytes) == bytes.size() &&
              output.commit(),
          "Cannot save personalization resource");
}
QString copy_title(const QString& title, const QStringList& existing, int limit) {
    for (int i = 2;; ++i) {
        const auto suffix = QStringLiteral(" (%1)").arg(i);
        const auto candidate = title.left(limit - suffix.size()).trimmed() + suffix;
        if (!existing.contains(candidate, Qt::CaseInsensitive))
            return candidate;
    }
}
QString new_resource_path(const QString& category, const QString& name) {
    const auto folder = resource_directory(category);
    check(QDir().mkpath(folder), "Cannot create personalization resource directory");
    // Preserve international names while producing portable filenames.
    auto stem = name.normalized(QString::NormalizationForm_KC).trimmed().toLower();
    stem.replace(QRegularExpression(QStringLiteral("[^\\p{L}\\p{N}._-]+"),
                                    QRegularExpression::UseUnicodePropertiesOption),
                 QStringLiteral("-"));
    stem.replace(QRegularExpression(QStringLiteral("^[.\\-]+|[.\\-]+$")), QString{});
    stem = stem.left(100);
    if (!safe_component(stem))
        stem.prepend(QStringLiteral("resource-"));
    auto filename = stem + suffix(category);
    for (int number = 2; QFileInfo::exists(QDir(folder).filePath(filename)); ++number)
        filename = stem + QLatin1Char('-') + QString::number(number) + suffix(category);
    return QStringLiteral("data:user/") + category + QLatin1Char('/') + filename;
}
QString import_resource_file(const QString& source, const QString& category) {
    const auto info = QFileInfo(source);
    check(info.isFile() && !info.isSymLink() && valid_name(info.fileName(), category),
          "Invalid personalization resource file");
    const auto reference =
        QStringLiteral("data:user/") + category + QLatin1Char('/') + info.fileName();
    const auto path = resource_path(reference);
    if (info.absoluteFilePath() == QFileInfo(path).absoluteFilePath())
        return reference;
    check(QDir().mkpath(QFileInfo(path).absolutePath()) && !QFileInfo::exists(path),
          "A resource with this filename already exists");
    check(QFile::copy(source, path), "Cannot copy personalization resource");
    return reference;
}
bool resource_filename_allowed(const QString& category, const QString& name) {
    return valid_name(name + suffix(category), category);
}
QString rename_resource_file(const QString& reference, const QString& name) {
    check(reference.startsWith(QStringLiteral("data:user/")), "Cannot rename a built-in resource");
    const auto category = reference.mid(10).section(QLatin1Char('/'), 0, 0);
    const auto filename = name + suffix(category);
    check(valid_name(filename, category), "Invalid resource filename");
    auto target = QStringLiteral("data:user/") + category + QLatin1Char('/') + filename;
    if (target == reference)
        return reference;
    check(!QFileInfo::exists(resource_path(target)) &&
              QFile::rename(resource_path(reference), resource_path(target)),
          "Cannot rename personalization resource");
    return target;
}
void trash_resource(const QString& reference) {
    check(reference.startsWith(QStringLiteral("data:user/")), "Cannot delete a built-in resource");
    const auto path = resource_path(reference);
    check(QFile::moveToTrash(path), "Cannot move resource to the recycle bin");
}
void open_resource_directory(const QString& category) {
    const auto folder = resource_directory(category);
    check(!QFileInfo(data_root(false)).isSymLink() && !QFileInfo(folder).isSymLink() &&
              QDir().mkpath(folder) && QDesktopServices::openUrl(QUrl::fromLocalFile(folder)),
          "Cannot open resource directory");
}
QByteArray export_personalization() {
    QJsonObject settings;
    const auto values = current_settings();
    for (auto it = values.cbegin(); it != values.cend(); ++it)
        settings.insert(it.key(), encode_value(it.value()));
    QJsonArray files;
    qint64 total = 0;
    const QDir data(data_root(false));
    check(!QFileInfo(data.path()).isSymLink(), "Symlinked personalization directory");
    QDirIterator entries(
        data.path(), QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System,
        QDirIterator::Subdirectories);
    while (entries.hasNext()) {
        entries.next();
        const auto info = entries.fileInfo();
        const auto relative = data.relativeFilePath(info.filePath());
        check(!info.isSymLink() && safe_data_path(relative),
              "Unsafe path in personalization directory");
        if (info.isDir())
            continue;
        check(info.isFile() && info.size() <= file_limit,
              "Unsupported or oversized personalization file");
        QFile file(info.filePath());
        check(file.open(QIODevice::ReadOnly), "Cannot read personalization file");
        const auto bytes = file.read(file_limit + 1);
        total += bytes.size();
        check(bytes.size() <= file_limit && file.atEnd() && file.error() == QFileDevice::NoError &&
                  total <= 64 * 1024 * 1024,
              "Personalization library exceeds export limit");
        files.append(QJsonObject{
            {QStringLiteral("path"), relative},
            {QStringLiteral("data"), QString::fromLatin1(bytes.toBase64())},
            {QStringLiteral("sha256"),
             QString::fromLatin1(
                 QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex())}});
    }
    const auto bytes =
        QJsonDocument(QJsonObject{{QStringLiteral("format"), QStringLiteral("e98data")},
                                  {QStringLiteral("version"), 1},
                                  {QStringLiteral("settings"), settings},
                                  {QStringLiteral("files"), files}})
            .toJson(QJsonDocument::Compact);
    (void)parse_archive(bytes);
    return bytes;
}
void stage_personalization(const QByteArray& bytes) {
    (void)parse_archive(bytes);
    write_resource(pending_path(), bytes);
}
bool apply_pending_personalization() {
    if (!QFileInfo::exists(pending_path()))
        return false;
    QLockFile lock(QDir(personalization_root()).filePath(QStringLiteral("restore.lock")));
    check(lock.tryLock(), "Another Emu98 instance is restoring personalization");
    const auto archive = parse_archive(read_resource(pending_path(), archive_limit));
    const auto root = personalization_root();
    QTemporaryDir stage(QDir(root).filePath(QStringLiteral("data-restore-XXXXXX")));
    check(stage.isValid() && !QFileInfo(data_root(false)).isSymLink(),
          "Cannot stage personalization restore");
    for (auto it = archive.files.cbegin(); it != archive.files.cend(); ++it)
        write_resource(QDir(stage.path()).filePath(it.key()), it.value());
    const auto original = current_settings();
    // Keep a complete recovery archive before changing settings or the data tree.
    write_resource(QDir(root).filePath(QStringLiteral("before-restore.e98data")),
                   export_personalization());
    const auto old_data = QDir(root).filePath(QStringLiteral("data-before-restore-") +
                                              QUuid::createUuid().toString(QUuid::WithoutBraces));
    const auto data = data_root(false);
    const bool had_data = QFileInfo::exists(data);
    check(!had_data || QDir().rename(data, old_data), "Cannot preserve existing data directory");
    if (!QDir().rename(stage.path(), data)) {
        if (had_data)
            (void)QDir().rename(old_data, data);
        throw Fault("Cannot install restored data directory");
    }
    stage.setAutoRemove(false);
    if (!replace_settings(archive.settings)) {
        (void)QDir().rename(data, stage.path());
        if (had_data)
            (void)QDir().rename(old_data, data);
        (void)replace_settings(original);
        throw Fault("Cannot restore settings; existing data preserved");
    }
    check(QFile::remove(pending_path()),
          "Restored personalization but cannot remove pending archive");
    return true;
}
} // namespace emu98::desktop
