#pragma once
#include "emu98/program_archive.hpp"
#include <QPixmap>
#include <QStringList>
#include <optional>
#include <span>

class QWidget;

namespace emu98::desktop {
QPixmap basic_program_icon(const QWidget& owner);
struct ImportPlan {
    std::vector<StorageFile> files;
    std::vector<std::string> replace;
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
