#pragma once
#include <QString>

class QWidget;
namespace emu98::desktop {
void show_manual(QWidget* parent, const QString& topic, const QString& symbol = {});
void update_manual_colors();
void update_manual_skin(QWidget* parent);
} // namespace emu98::desktop
