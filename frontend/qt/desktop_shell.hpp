#pragma once
#include <QMargins>
#include <QRect>
#include <QStringList>

class QWidget;

namespace emu98::desktop {
// Rectangles are in physical screen pixels; the result is in Qt logical pixels.
QMargins fullscreen_overlap_margins(const QRect& client, const QRect& occluder, qreal dpr);
void initialize_desktop_identity();
void initialize_desktop_shell();
void configure_desktop_window(QWidget& window);
void clear_desktop_window(QWidget& window);
bool has_desktop_icons(QWidget& window);
void publish_recent_roms(const QStringList& paths, const QString& opened = {});
// Detect a visible taskbar above the fullscreen HWND, including secondary monitors.
QMargins fullscreen_taskbar_margins(QWidget& window);
} // namespace emu98::desktop
