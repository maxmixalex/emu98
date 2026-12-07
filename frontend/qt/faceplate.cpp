#include "faceplate.hpp"

#include <QFontMetrics>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QResizeEvent>
#include <QStringList>

#include <algorithm>

namespace emu98::desktop {
namespace {
void text_at(QPainter& painter, const QRectF& area, const QString& text, const QColor& ink,
             int pixels, int alignment, bool bold = false, bool italic = false) {
    auto font = painter.font();
    font.setBold(bold);
    font.setItalic(italic);
    font.setPixelSize(pixels);
    while (font.pixelSize() > 5 && QFontMetrics(font).horizontalAdvance(text) > area.width())
        font.setPixelSize(font.pixelSize() - 1);
    painter.setFont(font);
    painter.setPen(ink);
    painter.drawText(area, alignment, text);
}

QPainterPath key_shape(const QRectF& area, bool soft) {
    QPainterPath path;
    if (!soft) {
        const qreal radius = area.height() * 0.30;
        path.addRoundedRect(area, radius, radius);
        return path;
    }
    // The six function keys taper towards a rounded lower edge.
    const qreal x = area.x(), y = area.y(), w = area.width(), h = area.height();
    path.moveTo(x + w * 0.17, y);
    path.lineTo(x + w * 0.83, y);
    path.quadTo(x + w, y, x + w, y + h * 0.23);
    path.cubicTo(x + w * 0.95, y + h * 0.72, x + w * 0.72, y + h, x + w * 0.5, y + h);
    path.cubicTo(x + w * 0.28, y + h, x + w * 0.05, y + h * 0.72, x, y + h * 0.23);
    path.quadTo(x, y, x + w * 0.17, y);
    path.closeSubpath();
    return path;
}

class FaceKey final : public QPushButton {
  public:
    explicit FaceKey(const SkinKey& key, QWidget* parent)
        : QPushButton(key.label, parent), fill_(key.fill), ink_(key.ink), role_(key.role) {
        setObjectName(QStringLiteral("key-") + key.key);
        setAccessibleName(key.key);
        setFocusPolicy(Qt::NoFocus);
        setCursor(Qt::PointingHandCursor);
        QStringList tip{key.key};
        if (!key.shift_legend.isEmpty())
            tip.append(QStringLiteral("SHIFT: ") + key.shift_legend);
        if (!key.alpha_legend.isEmpty())
            tip.append(QStringLiteral("ALPHA: ") + key.alpha_legend);
        if (!key.legend.isEmpty())
            tip.append(key.legend);
        setToolTip(tip.join(QLatin1Char('\n')).toHtmlEscaped());
    }

  protected:
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const QRectF key_area = QRectF(rect()).adjusted(1, 1, -1, -2);
        if (role_ == QStringLiteral("replay")) {
            if (isDown() || underMouse()) {
                painter.setPen(Qt::NoPen);
                painter.setBrush(isDown() ? QColor(0, 0, 0, 45) : QColor(255, 255, 255, 55));
                painter.drawRoundedRect(key_area, 5, 5);
            }
            text_at(painter, key_area, text(), ink_, std::max(8, height() / 2), Qt::AlignCenter,
                    true);
            return;
        }
        const bool soft = role_ == QStringLiteral("soft");
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(0, 0, 0, 95));
        painter.drawPath(key_shape(key_area.translated(0, 1), soft));
        const QColor tone = isDown()       ? fill_.darker(120)
                            : underMouse() ? fill_.lighter(110)
                                           : fill_;
        const QRectF surface = key_area.translated(0, isDown() ? 1 : 0);
        QLinearGradient gradient(surface.topLeft(), surface.bottomLeft());
        gradient.setColorAt(0, tone.lighter(116));
        gradient.setColorAt(0.36, tone);
        gradient.setColorAt(1, tone.darker(106));
        painter.setPen(QPen(tone.darker(150), 0.8));
        painter.setBrush(gradient);
        painter.drawPath(key_shape(surface, soft));
        const qreal inset = surface.width() * 0.18;
        painter.setPen(QPen(QColor(255, 255, 255, 100), 0.7));
        painter.drawLine(surface.topLeft() + QPointF(inset, 1),
                         surface.topRight() + QPointF(-inset, 1));
        const bool large = role_ == QStringLiteral("number");
        text_at(painter, surface.adjusted(2, 0, -2, 0), text(), ink_,
                std::max(7, height() * (large ? 66 : 51) / 100), Qt::AlignCenter, !large);
    }

  private:
    QColor fill_, ink_;
    QString role_;
};

QPainterPath shell_path() {
    QPainterPath path;
    path.moveTo(47, 4);
    path.cubicTo(18, 4, 8, 15, 5, 46);
    path.cubicTo(0, 98, 8, 177, 13, 240);
    path.cubicTo(19, 300, 25, 351, 22, 402);
    path.lineTo(17, 622);
    path.cubicTo(16, 643, 25, 650, 51, 651);
    path.cubicTo(123, 656, 197, 656, 269, 651);
    path.cubicTo(295, 650, 304, 643, 303, 622);
    path.lineTo(298, 402);
    path.cubicTo(295, 351, 301, 300, 307, 240);
    path.cubicTo(312, 177, 320, 98, 315, 46);
    path.cubicTo(312, 15, 302, 4, 273, 4);
    path.closeSubpath();
    return path;
}
} // namespace

Faceplate::Faceplate(const SkinDefinition& skin, QWidget* parent) : QWidget(parent), skin_(skin) {
    setObjectName(QStringLiteral("calculator-body"));
    setMinimumSize(248, 510);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    for (const auto& group : skin_.groups)
        for (const auto& key : group.keys)
            buttons_.emplace_back(new FaceKey(key, this), key.bounds);
}

void Faceplate::attach_lcd(QWidget* lcd) {
    lcd_ = lcd;
    position_children();
}

QSize Faceplate::sizeHint() const {
    return {face_width + 16, face_height + 16};
}

QRectF Faceplate::drawing_area() const {
    const qreal scale =
        std::min(qreal(width() - 16) / face_width, qreal(height() - 16) / face_height);
    const qreal w = face_width * scale;
    const qreal h = face_height * scale;
    return {(width() - w) / 2, (height() - h) / 2, w, h};
}

void Faceplate::position_children() {
    const QRectF area = drawing_area();
    const qreal scale = area.width() / face_width;
    const auto place = [&](QWidget* widget, const QRect& bounds) {
        widget->setGeometry(qRound(area.x() + bounds.x() * scale),
                            qRound(area.y() + bounds.y() * scale), qRound(bounds.width() * scale),
                            qRound(bounds.height() * scale));
    };
    if (lcd_)
        place(lcd_, face_lcd);
    for (const auto& [button, bounds] : buttons_)
        place(button, bounds);
}

void Faceplate::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
    position_children();
}

void Faceplate::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const auto area = drawing_area();
    painter.translate(area.topLeft());
    painter.scale(area.width() / face_width, area.height() / face_height);
    const auto outline = shell_path();
    QLinearGradient shell(0, 0, face_width, 0);
    shell.setColorAt(0, skin_.shell.darker(112));
    shell.setColorAt(0.10, skin_.shell.lighter(115));
    shell.setColorAt(0.5, skin_.shell);
    shell.setColorAt(0.92, skin_.shell.lighter(108));
    shell.setColorAt(1, skin_.edge);
    painter.setBrush(shell);
    painter.setPen(QPen(skin_.edge, 1.4));
    painter.drawPath(outline);
    // No OEM raster assets or logo: the model designation is plain text.
    text_at(painter, QRectF(35, 17, 110, 26), QStringLiteral("Emu98"), QColor(37, 40, 43), 19,
            Qt::AlignLeft | Qt::AlignVCenter, true);
    text_at(painter, QRectF(162, 17, 121, 26), QStringLiteral("fx-9860GII"), QColor(37, 40, 43), 14,
            Qt::AlignRight | Qt::AlignVCenter, true, true);
    QPainterPath panel;
    panel.moveTo(31, 51);
    panel.cubicTo(19, 51, 13, 60, 14, 81);
    panel.cubicTo(16, 202, 22, 263, 28, 363);
    panel.cubicTo(29, 387, 30, 397, 46, 397);
    panel.lineTo(274, 397);
    panel.cubicTo(290, 397, 291, 387, 292, 363);
    panel.cubicTo(298, 263, 304, 202, 306, 81);
    panel.cubicTo(307, 60, 301, 51, 289, 51);
    panel.closeSubpath();
    QLinearGradient black(0, 51, 0, 397);
    black.setColorAt(0, skin_.panel.darker(120));
    black.setColorAt(0.57, skin_.panel);
    black.setColorAt(1, skin_.panel.darker(114));
    painter.setBrush(black);
    painter.setPen(QPen(skin_.edge.darker(140), 1));
    painter.drawPath(panel);
    painter.setBrush(QColor(skin_.lcd_frame));
    painter.setPen(QPen(skin_.panel.darker(170), 1.5));
    painter.drawRoundedRect(QRectF(face_lcd).adjusted(-5, -6, 5, 6), 4, 4);
    text_at(painter, QRectF(30, 218, 260, 17), QStringLiteral("USB POWER GRAPHIC 2"),
            skin_.panel_ink, 10, Qt::AlignCenter, true, true);
    const QRectF pad(face_replay);
    QLinearGradient replay(pad.topLeft(), pad.bottomRight());
    replay.setColorAt(0, skin_.replay.lighter(127));
    replay.setColorAt(0.60, skin_.replay);
    replay.setColorAt(1, skin_.replay.darker(122));
    painter.setBrush(replay);
    painter.setPen(QPen(skin_.edge.darker(120), 1.4));
    painter.drawEllipse(pad);
    painter.setPen(QPen(skin_.replay.lighter(140), 1.3));
    painter.setBrush(Qt::NoBrush);
    painter.drawEllipse(pad.adjusted(3, 3, -3, -3));
    text_at(painter, QRectF(228, 342, 42, 14), QStringLiteral("REPLAY"), skin_.replay.darker(175),
            9, Qt::AlignCenter, true);
    for (const auto& group : skin_.groups) {
        for (const auto& key : group.keys) {
            const auto& bounds = key.bounds;
            const bool upper = bounds.y() < 398;
            const QColor shift = upper ? skin_.shift_ink : skin_.lower_shift_ink;
            const QColor alpha = upper ? skin_.alpha_ink : skin_.lower_alpha_ink;
            const QRectF label(bounds.x(), bounds.y() - 13, bounds.width(), 12);
            if (!key.shift_legend.isEmpty() && !key.alpha_legend.isEmpty()) {
                const qreal alpha_width = key.alpha_legend.size() > 1 ? 20 : 10;
                text_at(painter, label.adjusted(0, 0, -alpha_width - 2, 0), key.shift_legend,
                        shift, 10, Qt::AlignLeft | Qt::AlignVCenter, true);
                text_at(painter, label.adjusted(label.width() - alpha_width, 0, 0, 0),
                        key.alpha_legend, alpha, 10, Qt::AlignRight | Qt::AlignVCenter, true);
            } else if (!key.shift_legend.isEmpty()) {
                text_at(painter, label, key.shift_legend, shift, 10, Qt::AlignCenter, true);
            } else if (!key.alpha_legend.isEmpty()) {
                text_at(painter, label, key.alpha_legend, alpha, 10,
                        Qt::AlignRight | Qt::AlignVCenter, true);
            }
        }
    }
}
} // namespace emu98::desktop
