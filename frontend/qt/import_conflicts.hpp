#pragma once
#include "emu98/program_archive.hpp"
#include <QStringList>
#include <QStyle>
#include <optional>
#include <span>

class QWidget;
class QPushButton;
class QTreeWidget;
class QVBoxLayout;

namespace emu98::desktop {
QPushButton* choice_link(QVBoxLayout* actions, const QString& id, QStyle::StandardPixmap icon,
                         const QString& text, const QString& description = {});
QTreeWidget* choice_files(QWidget* parent, bool show_status = false);
struct CopyName {
    QString name, origin;
    u64 bytes;
    bool folder = false;
};
struct CopyChoice {
    std::size_t index;
    QString name;
    std::optional<std::size_t> replace;
};
enum class NameRules : u8 { native, fat, fixed };
// Resolve one target directory. The replacement index identifies the
// original entry, including its exact spelling and approved byte count.
std::optional<std::vector<CopyChoice>> resolve_copy_names(QWidget& owner, NameRules rules,
                                                          std::span<const CopyName> incoming,
                                                          std::span<const CopyName> existing);
bool is_main_archive(const QString& path);
QString g1m_label(const G1mRecord& record);
QString g1m_category(const G1mRecord& record);
struct ImportPlan {
    std::vector<StorageFile> files;
    std::vector<std::string> replace;
    // Selected logical items, independent of the number of transfer archives.
    std::size_t items = 0;
};
// The caller keeps the guest paused until this plan has been submitted.
// A rejected dialog cancels even the files which had no conflict.
std::optional<ImportPlan> prepare_main_import(QWidget& owner, std::vector<StorageFile> files,
                                              const QStringList& paths,
                                              std::span<const StorageFile> current);
std::optional<ImportPlan> prepare_storage_import(QWidget& owner, std::vector<StorageFile> files,
                                                 const QStringList& paths, bool fat,
                                                 const std::string& directory,
                                                 std::span<const UsbEntry> current);
} // namespace emu98::desktop
