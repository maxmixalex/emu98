#pragma once
#include <QString>
#include <QHash>
#include <QImage>

class QWidget;
namespace emu98::desktop {
QHash<QString, QImage> skin_key_images(QWidget* window);
void show_manual(QWidget* parent, const QString& topic, const QString& symbol = {});
void update_manual_colors();
void update_manual_skin(QWidget* parent);
} // namespace emu98::desktop
