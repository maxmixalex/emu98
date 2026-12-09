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
QString identity_summary(const RomIdentity& identity);
std::optional<RomSelection> select_rom(QWidget* parent);
void show_rom_information(QWidget* parent, const RomIdentity& identity);
void show_about(QWidget* parent);
} // namespace emu98::desktop
