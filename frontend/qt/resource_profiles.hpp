#pragma once
#include <QString>
#include <memory>
class QComboBox;
class QWidget;
class QFormLayout;
class QPushButton;
class QHBoxLayout;
class QCheckBox;
namespace emu98::desktop {
// Validate first and keep personal resources separate from the installed defaults.
QString import_profile(const QString& path, bool editor);
QString keyboard_layout_title(const QString& layout);
QPushButton* manager_button(QWidget* parent, const QString& name, const QString& title);
QHBoxLayout* managed_choice(QComboBox* choice, QPushButton* manager, QCheckBox* option = nullptr);
// One draft per Preferences dialog, shared by all keyboard layouts.
class HotkeyDraft {
    struct Data;
    std::unique_ptr<Data> data_;

  public:
    HotkeyDraft(QFormLayout* form, const QString& active, const QString& reference);
    ~HotkeyDraft();
    void highlight(const QString& layout);
    // Return the profile to activate after the window switches skins.
    QString save(const QString& layout, bool remember);
};
QString hotkey_layout(const QString& reference);
} // namespace emu98::desktop
