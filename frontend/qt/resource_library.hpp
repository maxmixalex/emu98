#pragma once
#include <QByteArray>
#include <QString>
#include <QStringList>

class QWidget;

namespace emu98::desktop {
// Both resource libraries use the same directory structure. QSettings stores
// preferences and selections, not the resource payloads themselves.
QString personalization_root();
QString file_dialog_directory();
void migrate_workspace_resources();
QString resource_directory(const QString& category, bool builtin = false);
QStringList resource_files(const QString& category, bool builtin = false);
QString resource_path(const QString& reference);
QByteArray read_resource(const QString& path, qint64 limit);
void write_resource(const QString& path, const QByteArray& bytes);
QString new_resource_path(const QString& category, const QString& name);
QString copy_title(const QString& title, const QStringList& existing, int limit);
QString import_resource_file(const QString& source, const QString& category);
bool resource_filename_allowed(const QString& category, const QString& name);
QString rename_resource_file(const QString& reference, const QString& name);
void trash_resource(const QString& reference);
void open_resource_directory(const QString& category);
// The archive contains only the personal data tree and application settings.
QByteArray export_personalization();
void stage_personalization(const QByteArray& bytes);
bool apply_pending_personalization();
} // namespace emu98::desktop
