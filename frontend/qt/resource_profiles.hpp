#pragma once
#include <QString>
namespace emu98::desktop {
// Validate first and keep personal resources separate from the installed defaults.
QString import_profile(const QString& path, bool editor);
QString keyboard_layout_title(const QString& layout);
QString hotkey_layout(const QString& reference);
} // namespace emu98::desktop
