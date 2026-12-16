#pragma once
#include "emu98/machine.hpp"

#include <QString>
#include <memory>
#include <optional>
#include <span>

class QWidget;

namespace emu98::desktop {
// Shared bounded file operations for the desktop.
std::vector<u8> load_bytes(const QString& path, qint64 maximum, bool exact = false);
void write_new(const QString& path, std::span<const u8> bytes);

struct RomSelection {
    QString path;
    std::unique_ptr<Machine> machine;
};
std::optional<RomSelection> open_rom_path(QWidget* parent, const QString& path);
std::optional<RomSelection> open_rom_file(QWidget* parent, bool create_unit = false);
std::optional<RomSelection> select_rom(QWidget* parent, bool test_mode = false);
void show_rom_information(QWidget* parent, const RomIdentity& identity, const QString& path,
                          const MachineProfile* running_profile = nullptr);
void show_about(QWidget* parent);
} // namespace emu98::desktop
