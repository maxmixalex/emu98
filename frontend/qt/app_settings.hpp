#pragma once
#include <QSettings>

namespace emu98::desktop {
void initialize_preferences();
QString preferences_path();
bool portable_preferences();
bool portable_after_restart();
void switch_preferences_on_restart(bool portable, bool copy);
void apply_saved_theme();

// A single INI for the whole process. A pending move never redirects a live
// editor, autosave or another window to a partially populated user folder.
class AppSettings final : public QSettings {
  public:
    AppSettings() : QSettings(preferences_path(), QSettings::IniFormat) {
        setFallbacksEnabled(false);
    }
};
} // namespace emu98::desktop
