#pragma once
#include <QIcon>
#include <QPainter>
#include <QPalette>

namespace emu98::desktop {
inline QIcon search_chevron(const QPalette& palette, Qt::ArrowType direction) {
    QPixmap image(40, 40);
    image.setDevicePixelRatio(2);
    image.fill(Qt::transparent);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(palette.windowText(), 1.7, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.translate(10, 10);
    if (direction == Qt::RightArrow)
        p.rotate(-90);
    else if (direction == Qt::UpArrow)
        p.rotate(180);
    p.drawPolyline(QPolygonF{{-5, -2.5}, {0, 2.5}, {5, -2.5}});
    return QIcon(image);
}
} // namespace emu98::desktop
