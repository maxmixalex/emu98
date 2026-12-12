#pragma once
#include <QColor>
#include <QString>

#include <vector>
#include <array>
#include <cstdint>

class QWidget;

namespace emu98::desktop {
struct LcdPalette {
    QString id;
    QString name;
    QColor foreground;
    QColor background;
    bool backlit = false;
};
struct DisplayPreferences {
    QString selected = QStringLiteral("green");
    QString unlit = QStringLiteral("green");
    std::vector<LcdPalette> custom;
    QColor skin_foreground = QColor(22, 30, 22);
    QColor skin_background = QColor(211, 220, 196);

    std::vector<LcdPalette> palettes() const;
    LcdPalette current() const;
    bool select(const QString& id);
    void toggle_backlight();
};
DisplayPreferences load_display_preferences();
void save_display_preferences(const DisplayPreferences& preferences, bool save_custom);
bool manage_display_palettes(QWidget* parent, DisplayPreferences& preferences,
                             const std::array<std::uint8_t, 1024>& frame);
} // namespace emu98::desktop
