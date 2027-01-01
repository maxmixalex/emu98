#pragma once
#include "pixel_scaling.hpp"
#include <QColor>
#include <QByteArray>
#include <QString>

#include <vector>
#include <array>
#include <cstdint>

class QWidget;
class QIcon;

namespace emu98::desktop {
struct LcdPalette {
    QString id;
    QString name;
    QColor foreground;
    QColor background;
    bool backlit = false;
    QColor backlight = QColor(165, 213, 250);
    bool follow_skin = false;
    QString resource{};
};
struct DisplayPreferences {
    QString selected = QStringLiteral("green");
    bool backlight_enabled = false;
    std::vector<LcdPalette> custom;
    QColor skin_foreground = QColor(22, 30, 22);
    QColor skin_background = QColor(211, 220, 196);

    std::vector<LcdPalette> palettes() const;
    LcdPalette current() const;
    bool select(const QString& id);
    void toggle_backlight();
};
QIcon lcd_swatch(const QColor& ink_color, const QColor& paper_color);
QByteArray export_lcd_palettes(const DisplayPreferences& preferences);
// All-or-nothing import; the bundle replaces the user library, never built-ins.
bool import_lcd_palettes(DisplayPreferences& preferences, const QByteArray& bytes);
LcdPalette import_lcd_resource(DisplayPreferences& preferences, const QString& path);
DisplayPreferences load_display_preferences();
void save_display_preferences(const DisplayPreferences& preferences, bool save_custom);
bool manage_display_palettes(QWidget* parent, DisplayPreferences& preferences,
                             const std::array<std::uint8_t, 1024>& frame,
                             pixels::Filter mode = pixels::filter());
} // namespace emu98::desktop
