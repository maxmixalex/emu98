#pragma once
#include <QString>
#include <memory>
class QComboBox;
class QWidget;
namespace emu98::desktop {
// Validate first and keep personal resources separate from the installed defaults.
QString import_profile(const QString& path, bool editor);
QString keyboard_layout_title(const QString& layout);
// One draft per Preferences dialog, shared by all keyboard layouts.
class HotkeyDraft {
    struct Data;
    std::unique_ptr<Data> data_;

  public:
    explicit HotkeyDraft(QComboBox* choices);
    ~HotkeyDraft();
    void populate(const QString& layout, const QString& reference);
    void manage(QWidget* parent);
    // Reload edited bindings even when their profile ID is unchanged.
    bool save(bool remember);
};
QString hotkey_layout(const QString& reference);
} // namespace emu98::desktop
