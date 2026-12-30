#include "editor_tools.hpp"
#include <QPainter>
#include <QPainterPath>
#include <QTextCharFormat>
namespace emu98::desktop {
void InkStyle::apply(QTextCharFormat& format) const {
    if (!family.isEmpty())
        format.setFontFamilies({family});
    format.setFontWeight(bold ? QFont::Bold : QFont::Normal);
    format.setFontItalic(italic);
    format.setFontUnderline(underline);
    format.setFontStrikeOut(strike);
}
void InkStyle::apply(QFont& font) const {
    if (!family.isEmpty())
        font.setFamily(family);
    font.setBold(bold);
    font.setItalic(italic);
    font.setUnderline(underline);
    font.setStrikeOut(strike);
}
QString InkStyle::css() const {
    QString value;
    if (!family.isEmpty()) {
        auto name = family;
        name.replace("\\", "\\\\").replace("\"", "\\\"");
        value += QStringLiteral("font-family:&quot;%1&quot;;")
                     .arg(name.toHtmlEscaped().replace('\'', "&#39;"));
    }
    if (bold)
        value += QStringLiteral("font-weight:bold;");
    if (italic)
        value += QStringLiteral("font-style:italic;");
    if (underline || strike) {
        value += QStringLiteral("text-decoration:");
        if (underline)
            value += QStringLiteral(" underline");
        if (strike)
            value += QStringLiteral(" line-through");
        value += QLatin1Char(';');
    }
    return value;
}

QIcon editor_icon(const QPalette& palette, ToolIcon kind) {
    QPixmap image(40, 40);
    image.fill(Qt::transparent);
    image.setDevicePixelRatio(2);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing);
    const auto ink = palette.color(QPalette::WindowText);
    const auto accent = palette.color(QPalette::Highlight);
    p.setPen(QPen(ink, 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    const auto color = [&] {
        p.setPen(QPen(accent, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    };
    switch (kind) {
    case ToolIcon::external:
        p.drawPolyline(QPolygonF{{9, 4}, {3, 4}, {3, 17}, {16, 17}, {16, 11}});
        color();
        p.drawPolyline(QPolygonF{{11, 3}, {17, 3}, {17, 9}});
        p.drawLine(9, 11, 17, 3);
        break;
    case ToolIcon::help: {
        p.drawEllipse(QPointF(10, 10), 8, 8);
        color();
        QPainterPath mark;
        mark.moveTo(7.5, 7.5);
        mark.cubicTo(7.5, 4.6, 12.5, 4.6, 12.5, 7.5);
        mark.cubicTo(12.5, 9.7, 10, 9.2, 10, 11.5);
        p.drawPath(mark);
        p.drawPoint(10, 14);
        break;
    }
    case ToolIcon::settings:
        p.translate(10, 10);
        p.drawEllipse(QPointF(), 6, 6);
        for (int i = 0; i < 8; ++i) {
            p.drawLine(0, 6, 0, 8);
            p.rotate(45);
        }
        color();
        p.drawEllipse(QPointF(), 2.2, 2.2);
        break;
    case ToolIcon::program:
        p.drawRoundedRect(QRectF(1.5, 2, 17, 16), 2, 2);
        p.drawLine(2, 6, 18, 6);
        color();
        p.drawPolyline(QPolygonF{{7, 9}, {4, 12}, {7, 15}});
        p.drawPolyline(QPolygonF{{13, 9}, {16, 12}, {13, 15}});
        p.drawLine(11, 9, 9, 15);
        break;
    case ToolIcon::macro:
        p.drawRoundedRect(QRectF(1, 4, 18, 12), 2, 2);
        for (int y : {7, 10})
            for (int x : {4, 7, 10, 13, 16})
                p.drawPoint(x, y);
        color();
        p.drawLine(6, 13, 14, 13);
        break;
    case ToolIcon::create:
        p.drawPolygon(QPolygonF{{4, 2}, {12, 2}, {16, 6}, {16, 18}, {4, 18}});
        p.drawPolyline(QPolygonF{{12, 2}, {12, 6}, {16, 6}});
        color();
        p.drawLine(7, 11, 13, 11);
        p.drawLine(10, 8, 10, 14);
        break;
    case ToolIcon::copy:
        p.drawRoundedRect(QRectF(3, 3, 10, 11), 1, 1);
        p.setBrush(palette.color(QPalette::Window));
        p.drawRoundedRect(QRectF(7, 6, 10, 11), 1, 1);
        break;
    case ToolIcon::open:
        p.drawPolyline(QPolygonF{{2, 16}, {2, 4}, {8, 4}, {10, 6}, {16, 6}, {16, 9}});
        color();
        p.drawPolygon(QPolygonF{{2, 16}, {5, 9}, {19, 9}, {16, 16}});
        break;
    case ToolIcon::wrap:
        p.drawLine(3, 4, 17, 4);
        p.drawLine(3, 10, 14, 10);
        p.drawLine(3, 16, 7, 16);
        color();
        p.drawArc(QRectF(11, 10, 6, 6), -90 * 16, 180 * 16);
        p.drawLine(14, 16, 10, 16);
        p.drawPolyline(QPolygonF{{12.5, 13.5}, {10, 16}, {12.5, 18.5}});
        break;
    case ToolIcon::find:
        p.drawEllipse(QRectF(2, 2, 11, 11));
        p.drawLine(12, 12, 17, 17);
        break;
    case ToolIcon::upload:
        p.drawPolyline(QPolygonF{{2, 12}, {2, 17}, {18, 17}, {18, 12}});
        color();
        p.drawPolyline(QPolygonF{{5, 8}, {10, 3}, {15, 8}});
        p.drawLine(10, 3, 10, 13);
        break;
    case ToolIcon::run:
        p.setBrush(QColor(0x39a85a));
        p.drawPolygon(QPolygonF{{5, 3}, {16, 10}, {5, 17}});
        break;
    case ToolIcon::stop:
        p.setBrush(QColor(0xe36457));
        p.drawRect(QRectF(4, 4, 12, 12));
        break;
    case ToolIcon::over:
        p.drawPoint(10, 15);
        color();
        p.drawArc(QRectF(3, 5, 14, 12), 0, 180 * 16);
        p.drawPolyline(QPolygonF{{13, 9}, {17, 11}, {19, 7}});
        break;
    case ToolIcon::into:
    case ToolIcon::out:
        if (kind == ToolIcon::out) {
            p.translate(0, 20);
            p.scale(1, -1);
        }
        p.drawLine(6, 17, 14, 17);
        color();
        p.drawLine(10, 2, 10, 13);
        p.drawPolyline(QPolygonF{{6, 9}, {10, 13}, {14, 9}});
        break;
    case ToolIcon::save:
    case ToolIcon::save_as:
        p.drawPolygon(QPolygonF{{3, 3}, {14, 3}, {17, 6}, {17, 17}, {3, 17}});
        p.drawRect(QRectF(6, 3, 6, 5));
        p.drawRect(QRectF(6, 12, 8, 5));
        if (kind == ToolIcon::save_as) {
            p.setPen(QPen(palette.color(QPalette::Window), 6));
            p.drawLine(11, 17, 17, 11);
            p.setPen(QPen(accent, 3));
            p.drawLine(11, 17, 17, 11);
        }
        break;
    case ToolIcon::undo:
    case ToolIcon::redo:
        if (kind == ToolIcon::redo) {
            p.translate(20, 0);
            p.scale(-1, 1);
        }
        p.drawPolyline(QPolygonF{{7, 3}, {3, 7}, {7, 11}});
        p.drawLine(3, 7, 12, 7);
        p.drawArc(QRect(7, 7, 10, 10), 90 * 16, -180 * 16);
        p.drawLine(12, 17, 8, 17);
        break;
    case ToolIcon::go_to:
        for (int y : {4, 10, 16})
            p.drawLine(10, y, 17, y);
        p.setPen(QPen(accent, 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawPolyline(QPolygonF{{3, 7}, {6, 10}, {3, 13}});
        break;
    }
    return QIcon(image);
}
} // namespace emu98::desktop
