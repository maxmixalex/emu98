#include "faceplate.hpp"

#include <QFontMetrics>
#include <QFontDatabase>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QRadialGradient>
#include <QResizeEvent>
#include <QStringList>

#include <algorithm>

namespace emu98::desktop {
namespace {
// Restrict font choices to the printed faceplate, not the host UI or guest LCD.
// These are installed-font preferences; no proprietary font data is bundled.
QFont printed_font(bool serif, bool bold, bool italic) {
    QFont font;
    if (serif) {
        font.setFamilies({QStringLiteral("Tinos"), QStringLiteral("Liberation Serif"),
                          QStringLiteral("Times New Roman"), QStringLiteral("Times")});
        font.setStyleHint(QFont::Serif);
    } else {
        font.setFamilies({QStringLiteral("Arimo"), QStringLiteral("Liberation Sans"),
                          QStringLiteral("Arial"), QStringLiteral("Helvetica")});
        font.setStyleHint(QFont::SansSerif);
    }
    font.setWeight(bold ? QFont::DemiBold : QFont::Normal);
    font.setItalic(italic);
    return font;
}
void text_at(QPainter& painter, const QRectF& area, const QString& text, const QColor& ink,
             int pixels, int alignment, bool bold = false, bool italic = false,
             bool serif = false) {
    auto font = printed_font(serif, bold, italic);
    font.setPixelSize(pixels);
    font.setStretch(100);
    // Original key legends are narrow, but digits and isolated symbols are not.
    // Fit width before shrinking height so adjacent legends retain a common baseline.
    if (!serif && text.size() > 1)
        font.setStretch(92);
    const auto available = area.width();
    const auto measured = QFontMetricsF(font).horizontalAdvance(text);
    if (measured > available && available > 0)
        font.setStretch(std::clamp(int(font.stretch() * available / measured), 75, 100));
    while (font.pixelSize() > 5 && QFontMetricsF(font).horizontalAdvance(text) > available)
        font.setPixelSize(font.pixelSize() - 1);
    painter.save();
    // Secondary legends must not spill into the neighbouring key or row.
    painter.setClipRect(area, Qt::IntersectClip);
    painter.setFont(font);
    painter.setPen(ink);
    painter.drawText(area, alignment, text);
    painter.restore();
}

QPainterPath key_shape(const QRectF& area, bool soft, bool refined, HousingStyle housing,
                       qreal soft_slant) {
    QPainterPath path;
    if (housing == HousingStyle::slim) {
        // Slim has low-profile rectangular caps with a small rounded edge.
        const qreal radius = area.height() * (soft ? 0.22 : 0.29);
        path.addRoundedRect(area, radius, radius);
        return path;
    }
    if (housing == HousingStyle::classic) {
        // First-generation 9860: horizontal oval function keys, pill-shaped
        // scientific keys and softly rounded numeric caps.
        if (soft)
            path.addEllipse(area);
        else
            path.addRoundedRect(area, area.height() * 0.31, area.height() * 0.31);
        return path;
    }
    if (housing == HousingStyle::compact) {
        if (!soft) {
            path.addRoundedRect(area, area.height() * 0.30, area.height() * 0.30);
        } else {
            const qreal x = area.x(), y = area.y(), w = area.width(), h = area.height();
            // Frontal entry keys lean towards the centre at both ends of
            // the F row; the lower tip is rounded, not a GII oval cap.
            const qreal shift = soft_slant * w * 0.13;
            path.moveTo(x + w * 0.12, y);
            path.quadTo(x + w * 0.50, y - h * 0.045, x + w * 0.88, y);
            path.quadTo(x + w, y, x + w * 0.98, y + h * 0.21);
            path.cubicTo(x + w * 0.95, y + h * 0.72, x + w * 0.70 + shift, y + h,
                         x + w * 0.50 + shift, y + h);
            path.cubicTo(x + w * 0.30 + shift, y + h, x + w * 0.05, y + h * 0.72, x + w * 0.02,
                         y + h * 0.21);
            path.quadTo(x, y, x + w * 0.12, y);
            path.closeSubpath();
        }
        return path;
    }
    if (!soft) {
        if (!refined) {
            const qreal radius = area.height() * 0.30;
            path.addRoundedRect(area, radius, radius);
            return path;
        }
        // Rounded, slightly bowed moulded keycaps, not rectangular GUI buttons.
        const qreal x = area.x(), y = area.y(), w = area.width(), h = area.height();
        path.moveTo(x + w * 0.23, y + h * 0.03);
        path.quadTo(x + w * 0.5, y - h * 0.025, x + w * 0.77, y + h * 0.03);
        path.cubicTo(x + w * 0.98, y + h * 0.05, x + w, y + h * 0.18, x + w, y + h * 0.49);
        path.cubicTo(x + w, y + h * 0.82, x + w * 0.91, y + h * 0.98, x + w * 0.73, y + h * 0.98);
        path.quadTo(x + w * 0.5, y + h * 1.02, x + w * 0.27, y + h * 0.98);
        path.cubicTo(x + w * 0.09, y + h * 0.98, x, y + h * 0.82, x, y + h * 0.49);
        path.cubicTo(x, y + h * 0.18, x + w * 0.02, y + h * 0.05, x + w * 0.23, y + h * 0.03);
        path.closeSubpath();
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
    explicit FaceKey(const SkinKey& key, bool refined, HousingStyle housing, QWidget* parent,
                     bool image = false, bool labels = false, const QString& family = {})
        : QPushButton(key.label, parent), fill_(key.fill), ink_(key.ink), role_(key.role),
          refined_(refined), housing_(housing), image_(image), labels_(labels), family_(family) {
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
        if (image_) {
            if (isDown() || underMouse()) {
                painter.fillRect(rect(),
                                 isDown() ? QColor(0, 0, 0, 60) : QColor(255, 255, 255, 40));
            }
            if (labels_) {
                auto font = printed_font(false, false, false);
                if (!family_.isEmpty())
                    font.setFamily(family_);
                font.setPixelSize(std::max(6, height() / 2));
                while (font.pixelSize() > 5 &&
                       QFontMetrics(font).horizontalAdvance(text()) > width())
                    font.setPixelSize(font.pixelSize() - 1);
                painter.setFont(font);
                painter.setPen(ink_);
                painter.drawText(rect(), Qt::AlignCenter, text());
            }
            return;
        }
        auto key_font = painter.font();
        key_font.setFamily(QStringLiteral("Arial"));
        key_font.setStyleHint(QFont::SansSerif);
        key_font.setWeight(QFont::Medium);
        painter.setFont(key_font);
        painter.setRenderHint(QPainter::Antialiasing);
        const QRectF key_area = QRectF(rect()).adjusted(1, 1, -1, -2);
        if (role_ == QStringLiteral("replay")) {
            if (isDown() || underMouse()) {
                painter.setPen(Qt::NoPen);
                painter.setBrush(isDown() ? QColor(0, 0, 0, 45) : QColor(255, 255, 255, 55));
                painter.drawRoundedRect(key_area, 5, 5);
            }
            const int arrow_size = housing_ == HousingStyle::slim ? std::max(8, height() / 2)
                                   : refined_                     ? std::max(6, height() / 3)
                                                                  : std::max(8, height() / 2);
            // Draw the direction glyph directly. The four-way pad must not
            // depend on font support for Unicode triangles.
            if (housing_ != HousingStyle::gii) {
                const auto c = key_area.center();
                const qreal a = arrow_size * 0.43;
                QPainterPath triangle;
                triangle.moveTo(c.x(), c.y() - a);
                triangle.lineTo(c.x() - a * 0.82, c.y() + a * 0.65);
                triangle.lineTo(c.x() + a * 0.82, c.y() + a * 0.65);
                triangle.closeSubpath();
                painter.save();
                painter.translate(c);
                painter.rotate(text() == QStringLiteral("▶")   ? 90
                               : text() == QStringLiteral("▼") ? 180
                               : text() == QStringLiteral("◀") ? 270
                                                               : 0);
                painter.translate(-c);
                painter.setPen(Qt::NoPen);
                painter.setBrush(ink_);
                painter.drawPath(triangle);
                painter.restore();
            } else {
                text_at(painter, key_area, text(), ink_, arrow_size, Qt::AlignCenter, !refined_);
            }
            return;
        }
        const bool soft = role_ == QStringLiteral("soft");
        const qreal soft_slant = soft && housing_ == HousingStyle::compact && text().size() == 2
                                     ? (3.5 - text().at(1).digitValue()) / 2.5
                                     : 0;
        const bool upright = housing_ == HousingStyle::compact || housing_ == HousingStyle::classic;
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(0, 0, 0, 95));
        painter.drawPath(
            key_shape(key_area.translated(0, 1), soft, refined_, housing_, soft_slant));
        const QColor tone = isDown()       ? fill_.darker(120)
                            : underMouse() ? fill_.lighter(110)
                                           : fill_;
        const QRectF surface = key_area.translated(0, isDown() ? 1 : 0);
        QLinearGradient gradient(surface.topLeft(), surface.bottomLeft());
        if (upright) {
            gradient.setColorAt(0, tone.lighter(124));
            gradient.setColorAt(0.27, tone.lighter(104));
            gradient.setColorAt(0.62, tone);
            gradient.setColorAt(1, tone.darker(130));
        } else {
            // Preserve the established GII keycap treatment.
            gradient.setColorAt(0, tone.lighter(refined_ ? 111 : 116));
            gradient.setColorAt(0.4, tone);
            gradient.setColorAt(1, tone.darker(refined_ ? 114 : 106));
        }
        painter.setPen(QPen(tone.darker(upright    ? 165
                                        : refined_ ? 128
                                                   : 150),
                            refined_ ? 0.65 : 0.8));
        painter.setBrush(gradient);
        painter.drawPath(key_shape(surface, soft, refined_, housing_, soft_slant));
        const qreal inset = surface.width() * 0.18;
        painter.setPen(QPen(QColor(255, 255, 255, refined_ ? 80 : 100), 0.7));
        painter.drawLine(surface.topLeft() + QPointF(inset, 1),
                         surface.topRight() + QPointF(-inset, 1));
        const bool large = role_ == QStringLiteral("number");
        const int percent =
            housing_ == HousingStyle::gii
                ? (refined_ ? (large && text().size() == 1 ? 65 : 46) : (large ? 66 : 51))
                : (large ? (text().size() == 1 ? 67 : 49) : (soft ? 45 : 55));
        if (text() == QStringLiteral("□/□")) {
            const auto centre = surface.center();
            const qreal side = std::max(qreal(2.5), surface.height() * 0.18);
            painter.setBrush(Qt::NoBrush);
            painter.setPen(QPen(ink_, std::max(qreal(0.8), side * 0.18)));
            painter.drawRect(QRectF(centre.x() - side / 2, centre.y() - side * 1.42, side, side));
            painter.drawLine(centre + QPointF(-side * 0.9, 0), centre + QPointF(side * 0.9, 0));
            painter.drawRect(QRectF(centre.x() - side / 2, centre.y() + side * 0.42, side, side));
        } else {
            text_at(painter, surface.adjusted(2, 0, -2, 0), text(), ink_,
                    std::max(7, height() * percent / 100), Qt::AlignCenter,
                    housing_ != HousingStyle::gii || (!large && !refined_));
        }
    }

  private:
    QColor fill_, ink_;
    QString role_;
    bool refined_;
    HousingStyle housing_;
    bool image_, labels_;
    QString family_;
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
QPainterPath refined_shell_path() {
    QPainterPath path;
    path.moveTo(31, 9);
    path.cubicTo(69, 1, 251, 1, 289, 9);
    path.cubicTo(307, 12, 318, 44, 319, 91);
    path.cubicTo(323, 176, 305, 255, 294, 315);
    path.cubicTo(290, 357, 292, 376, 292, 419);
    path.lineTo(292, 628);
    path.quadTo(292, 641, 280, 643);
    path.cubicTo(212, 652, 108, 652, 40, 643);
    path.quadTo(28, 641, 28, 628);
    path.lineTo(28, 419);
    path.cubicTo(28, 376, 30, 357, 26, 315);
    path.cubicTo(15, 255, -3, 176, 1, 91);
    path.cubicTo(2, 44, 13, 12, 31, 9);
    path.closeSubpath();
    return path;
}

QPainterPath inset_front_path() {
    QPainterPath path;
    path.moveTo(31, 12);
    path.cubicTo(74, 6, 246, 6, 289, 12);
    path.cubicTo(299, 16, 309, 51, 309, 96);
    path.cubicTo(313, 174, 295, 252, 285, 311);
    path.cubicTo(285, 352, 286, 385, 286, 420);
    path.lineTo(286, 629);
    path.quadTo(286, 638, 274, 640);
    path.cubicTo(212, 647, 108, 647, 46, 640);
    path.quadTo(34, 638, 34, 629);
    path.lineTo(34, 420);
    path.cubicTo(34, 385, 35, 352, 35, 311);
    path.cubicTo(25, 252, 7, 174, 11, 96);
    path.cubicTo(11, 51, 21, 16, 31, 12);
    path.closeSubpath();
    return path;
}

QPainterPath refined_panel_path() {
    QPainterPath path;
    path.moveTo(31, 47);
    path.cubicTo(65, 44, 255, 44, 289, 47);
    path.quadTo(300, 49, 302, 67);
    path.cubicTo(307, 168, 289, 254, 282, 311);
    path.lineTo(278, 360);
    path.quadTo(277, 377, 264, 377);
    path.lineTo(56, 377);
    path.quadTo(43, 377, 42, 360);
    path.lineTo(38, 311);
    path.cubicTo(31, 254, 13, 168, 18, 67);
    path.quadTo(20, 49, 31, 47);
    path.closeSubpath();
    return path;
}

void draw_refined_housing(QPainter& painter, const SkinDefinition& skin) {
    const auto outline = refined_shell_path();
    // The front cap and bottom lip are silver; only the side mouldings are dark.
    QLinearGradient rails(0, 0, 0, face_height);
    rails.setColorAt(0, skin.edge.lighter(120));
    rails.setColorAt(0.045, skin.shell.darker(105));
    rails.setColorAt(0.14, skin.side_rail.lighter(155));
    rails.setColorAt(0.55, skin.side_rail);
    rails.setColorAt(0.93, skin.side_rail.lighter(112));
    rails.setColorAt(1, skin.edge.lighter(122));
    painter.setPen(Qt::NoPen);
    painter.setBrush(rails);
    painter.drawPath(outline);

    QLinearGradient silver(0, 0, 0, 650);
    silver.setColorAt(0, skin.shell.lighter(104));
    silver.setColorAt(0.15, skin.shell);
    silver.setColorAt(0.58, skin.shell.darker(104));
    silver.setColorAt(0.60, skin.shell.lighter(105));
    silver.setColorAt(0.93, skin.shell.lighter(104));
    silver.setColorAt(1, skin.shell.darker(120));
    painter.setBrush(silver);
    painter.setPen(QPen(skin.edge, 0.7));
    painter.drawPath(inset_front_path());

    // The two model names are descriptive plain text, not imported logos or photographs.
    const QColor print = skin.shell.lightness() < 135 ? QColor(245, 245, 240) : QColor(42, 44, 45);
    text_at(painter, QRectF(160, 18, 122, 17), skin.model, print, 12,
            Qt::AlignRight | Qt::AlignVCenter, false, true, true);

    QLinearGradient panel(0, 45, 0, 377);
    panel.setColorAt(0, skin.panel.lighter(120));
    panel.setColorAt(0.055, skin.panel.darker(145));
    panel.setColorAt(0.40, skin.panel.darker(118));
    panel.setColorAt(0.55, skin.panel);
    panel.setColorAt(1, skin.panel.darker(113));
    painter.setBrush(panel);
    painter.setPen(QPen(skin.panel.darker(160), 1));
    painter.drawPath(refined_panel_path());
    // The real front has a deep display pocket, with a separate inner LCD seal.
    QLinearGradient recess(0, 62, 0, 220);
    recess.setColorAt(0, skin.panel.darker(220));
    recess.setColorAt(0.18, skin.panel.darker(156));
    recess.setColorAt(1, skin.panel.lighter(112));
    painter.setBrush(recess);
    painter.setPen(Qt::NoPen);
    painter.drawRoundedRect(QRectF(25, 64, 270, 157), 5, 5);
    painter.setBrush(QColor(skin.lcd_frame));
    painter.setPen(QPen(skin.panel.darker(170), 0.9));
    painter.drawRoundedRect(QRectF(refined_lcd).adjusted(-2, -2, 2, 2), 2, 2);
    text_at(painter, QRectF(70, 222, 180, 14), skin.display_marking, skin.panel_ink, 8,
            Qt::AlignCenter, false, true);

    const QRectF pad(refined_replay);
    QLinearGradient rim(pad.topLeft(), pad.bottomRight());
    rim.setColorAt(0, skin.replay.lighter(128));
    rim.setColorAt(0.52, skin.replay);
    rim.setColorAt(1, skin.replay.darker(136));
    painter.setPen(QPen(skin.panel.darker(175), 1.1));
    painter.setBrush(rim);
    painter.drawEllipse(pad);
    // A recessed centre and a narrow highlight mimic the concave four-way rocker.
    const auto dish = pad.adjusted(3, 3, -3, -3);
    QRadialGradient concave(dish.center(), dish.width() / 2, dish.center() + QPointF(0, -8));
    concave.setColorAt(0, skin.replay.darker(112));
    concave.setColorAt(0.75, skin.replay);
    concave.setColorAt(1, skin.replay.lighter(119));
    painter.setBrush(concave);
    painter.setPen(QPen(skin.replay.darker(112), 0.6));
    painter.drawEllipse(dish);
    text_at(painter, QRectF(218, 328, 42, 13), QStringLiteral("REPLAY"), skin.replay.darker(160), 8,
            Qt::AlignCenter);
}
// Front-view silhouettes traced independently from the 9750GII and the
// original 9860G reference. Coordinates follow physical rail widths and
// parting lines rather than a transformed GII outline.
QPainterPath entry_outline() {
    QPainterPath p;
    p.moveTo(37, 4);
    p.cubicTo(83, 0, 235, 0, 282, 4);
    p.cubicTo(300, 5, 308, 13, 312, 34);
    p.cubicTo(319, 58, 320, 93, 319, 130);
    p.cubicTo(319, 165, 313, 195, 307, 220);
    p.cubicTo(302, 246, 300, 270, 301, 320);
    p.cubicTo(301, 385, 304, 466, 303, 532);
    p.cubicTo(302, 570, 302, 606, 298, 623);
    p.cubicTo(295, 646, 285, 655, 261, 658);
    p.cubicTo(225, 662, 95, 662, 59, 658);
    p.cubicTo(35, 655, 25, 646, 22, 623);
    p.cubicTo(18, 606, 18, 570, 17, 532);
    p.cubicTo(16, 466, 19, 385, 19, 320);
    p.cubicTo(20, 270, 18, 246, 13, 220);
    p.cubicTo(7, 195, 1, 165, 1, 130);
    p.cubicTo(0, 93, 1, 58, 8, 34);
    p.cubicTo(12, 13, 20, 5, 37, 4);
    p.closeSubpath();
    return p;
}
// The white and raspberry 9750GII have a longer, more evenly tapered
// lower front, with a distinct narrow wraparound trim. Keep the front
// and back moulds independent from the navy and 7400-series cases.
QPainterPath colored_entry_outline(bool front) {
    QPainterPath p;
    if (front) {
        p.moveTo(38, 10);
        p.cubicTo(88, 5, 232, 5, 282, 10);
        p.cubicTo(302, 12, 305, 32, 309, 70);
        p.cubicTo(313, 123, 307, 181, 300, 225);
        p.cubicTo(295, 260, 293, 327, 293, 403);
        p.cubicTo(293, 486, 296, 580, 288, 625);
        p.cubicTo(285, 646, 268, 651, 251, 654);
        p.quadTo(160, 659, 69, 654);
        p.cubicTo(52, 651, 35, 646, 32, 625);
        p.cubicTo(24, 580, 27, 486, 27, 403);
        p.cubicTo(27, 327, 25, 260, 20, 225);
        p.cubicTo(13, 181, 7, 123, 11, 70);
        p.cubicTo(15, 32, 18, 12, 38, 10);
    } else {
        p.moveTo(36, 4);
        p.cubicTo(88, 0, 232, 0, 284, 4);
        p.cubicTo(309, 6, 314, 29, 317, 68);
        p.cubicTo(321, 124, 315, 185, 308, 225);
        p.cubicTo(302, 260, 300, 327, 300, 403);
        p.cubicTo(300, 486, 303, 580, 295, 628);
        p.cubicTo(290, 650, 273, 658, 253, 659);
        p.quadTo(160, 662, 67, 659);
        p.cubicTo(47, 658, 30, 650, 25, 628);
        p.cubicTo(17, 580, 20, 486, 20, 403);
        p.cubicTo(20, 327, 18, 260, 12, 225);
        p.cubicTo(5, 185, -1, 124, 3, 68);
        p.cubicTo(6, 29, 11, 6, 36, 4);
    }
    p.closeSubpath();
    return p;
}
QPainterPath navy_outline(bool front) {
    QPainterPath p;
    if (front) {
        p.moveTo(43, 9);
        p.cubicTo(94, 6, 226, 6, 277, 9);
        p.cubicTo(292, 10, 300, 20, 302, 39);
        p.cubicTo(309, 84, 307, 158, 302, 201);
        p.cubicTo(296, 235, 295, 268, 297, 320);
        p.cubicTo(298, 406, 309, 525, 305, 588);
        p.cubicTo(303, 630, 291, 644, 266, 648);
        p.cubicTo(205, 654, 115, 654, 54, 648);
        p.cubicTo(29, 644, 17, 630, 15, 588);
        p.cubicTo(11, 525, 22, 406, 23, 320);
        p.cubicTo(25, 268, 24, 235, 18, 201);
        p.cubicTo(13, 158, 11, 84, 18, 39);
        p.cubicTo(20, 20, 28, 10, 43, 9);
    } else {
        p.moveTo(41, 3);
        p.cubicTo(94, 0, 226, 0, 279, 3);
        p.cubicTo(298, 4, 306, 17, 311, 39);
        p.cubicTo(319, 84, 315, 158, 310, 201);
        p.cubicTo(304, 235, 303, 268, 305, 320);
        p.cubicTo(306, 406, 320, 525, 315, 588);
        p.cubicTo(313, 634, 299, 654, 270, 658);
        p.cubicTo(205, 662, 115, 662, 50, 658);
        p.cubicTo(21, 654, 7, 634, 5, 588);
        p.cubicTo(0, 525, 14, 406, 15, 320);
        p.cubicTo(17, 268, 16, 235, 10, 201);
        p.cubicTo(5, 158, 1, 84, 9, 39);
        p.cubicTo(14, 17, 22, 4, 41, 3);
    }
    p.closeSubpath();
    return p;
}
QPainterPath entry_face() {
    // The thin wraparound rail is a real separate piece. It follows the
    // edge, becoming a little wider around the bottom radius.
    QPainterPath p;
    p.moveTo(38, 10);
    p.cubicTo(91, 6, 229, 6, 282, 10);
    p.cubicTo(299, 11, 303, 22, 307, 44);
    p.cubicTo(315, 100, 312, 167, 301, 220);
    p.cubicTo(297, 254, 293, 285, 294, 321);
    p.cubicTo(293, 405, 298, 500, 295, 570);
    p.cubicTo(295, 615, 290, 644, 266, 650);
    p.cubicTo(225, 655, 95, 655, 54, 650);
    p.cubicTo(30, 644, 25, 615, 25, 570);
    p.cubicTo(22, 500, 27, 405, 26, 321);
    p.cubicTo(27, 285, 23, 254, 19, 220);
    p.cubicTo(8, 167, 5, 100, 13, 44);
    p.cubicTo(17, 22, 21, 11, 38, 10);
    p.closeSubpath();
    return p;
}
QPainterPath entry_display_cap(bool navy) {
    if (navy) {
        QPainterPath cap;
        cap.moveTo(44, 13);
        cap.cubicTo(94, 9, 226, 9, 276, 13);
        cap.cubicTo(294, 15, 299, 28, 302, 47);
        cap.cubicTo(308, 92, 307, 154, 299, 185);
        cap.quadTo(294, 205, 279, 208);
        cap.cubicTo(226, 218, 94, 218, 41, 208);
        cap.quadTo(26, 205, 21, 185);
        cap.cubicTo(13, 154, 12, 92, 18, 47);
        cap.cubicTo(21, 28, 26, 15, 44, 13);
        cap.closeSubpath();
        return cap;
    }
    // Raised, same-colour display cover, with the characteristic seam
    // below USB POWER GRAPHIC. No GII inset runs through the keypad.
    QPainterPath p;
    p.moveTo(42, 13);
    p.cubicTo(94, 9, 226, 9, 278, 13);
    p.cubicTo(294, 15, 298, 26, 301, 45);
    p.cubicTo(308, 94, 306, 167, 297, 207);
    p.quadTo(294, 223, 277, 226);
    p.cubicTo(224, 236, 96, 236, 43, 226);
    p.quadTo(26, 223, 23, 207);
    p.cubicTo(14, 167, 12, 94, 19, 45);
    p.cubicTo(22, 26, 26, 15, 42, 13);
    p.closeSubpath();
    return p;
}
// The classic upper cover is a silver moulding which meets the dark
// wraparound lower chassis at the sloping shoulders; it is not an insert
// inside a full-height GII bezel. The bottom has a deep, continuous lip.
QPainterPath classic_outline() {
    QPainterPath p;
    p.moveTo(28, 4);
    p.cubicTo(77, 0, 249, 0, 298, 4);
    p.cubicTo(318, 5, 324, 17, 325, 37);
    p.cubicTo(327, 88, 326, 154, 320, 209);
    p.cubicTo(317, 246, 314, 285, 313, 331);
    p.cubicTo(310, 415, 311, 526, 307, 607);
    p.cubicTo(306, 631, 299, 642, 278, 648);
    p.cubicTo(219, 658, 107, 658, 48, 648);
    p.cubicTo(27, 642, 20, 631, 19, 607);
    p.cubicTo(15, 526, 16, 415, 13, 331);
    p.cubicTo(12, 285, 9, 246, 6, 209);
    p.cubicTo(0, 154, -1, 88, 1, 37);
    p.cubicTo(2, 17, 8, 5, 28, 4);
    p.closeSubpath();
    return p;
}
QPainterPath classic_display_cap() {
    QPainterPath p;
    p.moveTo(28, 5);
    p.cubicTo(80, 1, 246, 1, 298, 5);
    p.cubicTo(317, 7, 321, 17, 323, 35);
    p.cubicTo(325, 83, 324, 160, 317, 216);
    // Sloping exposed shoulders seen in the original front moulding.
    p.cubicTo(315, 230, 308, 234, 304, 241);
    p.quadTo(303, 248, 298, 250);
    p.quadTo(163, 256, 28, 250);
    p.quadTo(23, 248, 22, 241);
    p.cubicTo(18, 234, 11, 230, 9, 216);
    p.cubicTo(2, 160, 1, 83, 3, 35);
    p.cubicTo(5, 17, 9, 7, 28, 5);
    p.closeSubpath();
    return p;
}
QPainterPath classic_keywell() {
    QPainterPath p;
    p.moveTo(26, 246);
    p.quadTo(163, 253, 300, 246);
    p.cubicTo(303, 324, 299, 482, 296, 599);
    p.cubicTo(295, 617, 288, 624, 266, 628);
    p.cubicTo(217, 638, 109, 638, 60, 628);
    p.cubicTo(38, 624, 31, 617, 30, 599);
    p.cubicTo(27, 482, 23, 324, 26, 246);
    p.closeSubpath();
    return p;
}
// These housings use the restrained moulded-plastic highlights of the real
// cases; avoid the exaggerated chrome rails shared by the earlier renderer.
void paint_satin(QPainter& p, const QPainterPath& path, const QColor& color, const QColor& edge,
                 bool silver = false) {
    const auto bounds = path.boundingRect();
    QLinearGradient surface(bounds.topLeft(), bounds.topRight());
    surface.setColorAt(0, color.darker(119));
    surface.setColorAt(0.055, color.lighter(silver ? 116 : 109));
    surface.setColorAt(0.22, color.lighter(103));
    surface.setColorAt(0.50, color);
    surface.setColorAt(0.88, color.lighter(103));
    surface.setColorAt(0.97, color.darker(106));
    surface.setColorAt(1, color.darker(126));
    p.setPen(QPen(edge, 0.85));
    p.setBrush(surface);
    p.drawPath(path);
}
void paint_moulding(QPainter& p, const QPainterPath& shape, const QColor& base, const QColor& edge,
                    bool metallic = false) {
    const auto bounds = shape.boundingRect();
    QLinearGradient surface(bounds.topLeft(), bounds.topRight());
    surface.setColorAt(0, base.darker(128));
    surface.setColorAt(0.035, base.lighter(metallic ? 141 : 121));
    surface.setColorAt(0.11, base.lighter(105));
    surface.setColorAt(0.47, base);
    surface.setColorAt(0.87, base.lighter(102));
    surface.setColorAt(0.965, base.darker(112));
    surface.setColorAt(1, base.darker(143));
    p.setBrush(surface);
    p.setPen(QPen(edge, 0.85));
    p.drawPath(shape);
}
void draw_lcd_pocket(QPainter& p, const SkinDefinition& s, const QRectF& surround, qreal corner,
                     qreal bevel) {
    // Four distinct surfaces: a shallow rim, the machined/sloped recess,
    // the sealing gasket, and the actual live LCD child widget.
    QLinearGradient rim(surround.topLeft(), surround.bottomRight());
    rim.setColorAt(0, s.hood.darker(125));
    rim.setColorAt(0.13, s.hood.lighter(125));
    rim.setColorAt(0.85, s.hood.darker(107));
    rim.setColorAt(1, s.hood.lighter(115));
    p.setBrush(rim);
    p.setPen(QPen(s.hood.darker(140), 0.8));
    p.drawRoundedRect(surround, corner, corner);
    const auto inner = surround.adjusted(bevel, bevel, -bevel, -bevel);
    QLinearGradient recess(inner.topLeft(), inner.bottomLeft());
    recess.setColorAt(0, s.panel.darker(170));
    recess.setColorAt(0.21, s.panel.darker(116));
    recess.setColorAt(0.80, s.panel);
    recess.setColorAt(1, s.panel.lighter(136));
    p.setBrush(recess);
    p.setPen(QPen(s.panel.darker(145), 1));
    p.drawRoundedRect(inner, std::max(qreal(1), corner - 2), std::max(qreal(1), corner - 2));
    const auto lcd = QRectF(s.display_bounds);
    p.setBrush(QColor(s.lcd_frame));
    p.setPen(QPen(s.panel.darker(145), 0.8));
    p.drawRoundedRect(lcd.adjusted(-2, -2, 2, 2), 1.8, 1.8);
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(s.panel.lighter(145), 0.65));
    p.drawLine(lcd.bottomLeft() + QPointF(-2, 3), lcd.bottomRight() + QPointF(2, 3));
}
void draw_round_replay(QPainter& p, const SkinDefinition& s) {
    const QRectF pad(s.replay_bounds);
    p.setPen(Qt::NoPen);
    p.setBrush(s.shell.darker(172));
    p.drawEllipse(pad.adjusted(-2, -1, 2, 3));
    QLinearGradient rim(pad.topLeft(), pad.bottomRight());
    rim.setColorAt(0, s.replay.lighter(145));
    rim.setColorAt(0.43, s.replay.lighter(112));
    rim.setColorAt(0.75, s.replay);
    rim.setColorAt(1, s.replay.darker(145));
    p.setBrush(rim);
    p.setPen(QPen(s.replay.darker(170), 0.85));
    p.drawEllipse(pad);
    const auto dish = pad.adjusted(3, 3, -3, -3);
    QRadialGradient centre(dish.center() + QPointF(0, 2), dish.width() * 0.57,
                           dish.center() + QPointF(-8, 5));
    centre.setColorAt(0, s.replay.darker(114));
    centre.setColorAt(0.65, s.replay);
    centre.setColorAt(1, s.replay.lighter(119));
    p.setPen(QPen(s.replay.darker(116), 0.7));
    p.setBrush(centre);
    p.drawEllipse(dish);
    text_at(p, QRectF(pad.center().x() - 23, pad.center().y() - 6, 46, 12),
            QStringLiteral("REPLAY"), s.replay.darker(145), 9, Qt::AlignCenter, false);
}
QColor case_print(const QColor& color) {
    return color.lightness() < 135 ? QColor(240, 240, 235) : QColor(39, 42, 47);
}
// The upright reference photos show a single narrow gasket, not the broad
// double rectangular recess used by the earlier generic skin. Keep the
// actual liquid crystal glass visible through the entire measured opening.
void draw_upright_glass(QPainter& p, const SkinDefinition& s, const QRectF& frame, bool classic) {
    const auto lcd = QRectF(s.display_bounds);
    QLinearGradient slope(frame.topLeft(), frame.bottomLeft());
    slope.setColorAt(0, s.panel.darker(168));
    slope.setColorAt(0.19, s.panel.darker(134));
    slope.setColorAt(0.82, s.panel);
    slope.setColorAt(1, s.panel.lighter(128));
    p.setPen(QPen(s.hood.darker(140), 0.8));
    p.setBrush(slope);
    p.drawRoundedRect(frame, classic ? 7 : 4, classic ? 7 : 4);
    const auto gasket = lcd.adjusted(-3, -3, 3, 3);
    p.setPen(QPen(s.panel.darker(190), 0.7));
    const bool pale_bezel = !classic && s.panel.lightness() > 160;
    p.setBrush(pale_bezel ? s.panel.darker(124) : s.panel.darker(170));
    p.drawRoundedRect(gasket, 2, 2);
    p.setPen(QPen(s.panel.lighter(146), 0.8));
    p.drawLine(lcd.bottomLeft() + QPointF(-2, 4), lcd.bottomRight() + QPointF(2, 4));
}
void draw_entry_housing(QPainter& p, const SkinDefinition& s) {
    const auto outline = s.entry_navy    ? navy_outline(false)
                         : s.entry_color ? colored_entry_outline(false)
                                         : entry_outline();
    auto face = s.entry_navy    ? navy_outline(true)
                : s.entry_color ? colored_entry_outline(true)
                                : entry_face();
    if (s.model == QStringLiteral("GRAPH 35+E")) {
        // The white French shell has a continuous, narrow teal surround
        // and a shallower lower moulding than the dark 9750 shell.
        face = QPainterPath();
        face.moveTo(36, 10);
        face.cubicTo(85, 5, 235, 5, 284, 10);
        face.cubicTo(301, 11, 309, 27, 311, 61);
        face.cubicTo(316, 115, 307, 184, 300, 225);
        face.cubicTo(295, 268, 296, 341, 295, 407);
        face.cubicTo(294, 487, 295, 587, 288, 628);
        face.quadTo(284, 651, 251, 654);
        face.quadTo(160, 659, 69, 654);
        face.quadTo(36, 651, 32, 628);
        face.cubicTo(25, 587, 26, 487, 25, 407);
        face.cubicTo(24, 341, 25, 268, 20, 225);
        face.cubicTo(13, 184, 4, 115, 9, 61);
        face.cubicTo(11, 27, 19, 11, 36, 10);
        face.closeSubpath();
    }
    paint_satin(p, outline, s.side_rail, s.edge);
    paint_satin(p, face, s.shell, s.shell.darker(136));
    // Slim border along the perimeter only; no separate dark keypad panel.
    p.save();
    p.setClipPath(face);
    QLinearGradient face_light(0, 230, 0, 655);
    face_light.setColorAt(0, QColor(0, 0, 0, 15));
    face_light.setColorAt(0.1, QColor(255, 255, 255, 6));
    face_light.setColorAt(0.83, QColor(0, 0, 0, 1));
    face_light.setColorAt(1, QColor(0, 0, 0, 33));
    p.fillRect(QRectF(0, 229, 320, 433), face_light);
    p.restore();
    paint_satin(p, entry_display_cap(s.entry_navy), s.hood, s.hood.darker(135));
    const auto glass = QRectF(s.display_bounds);
    draw_upright_glass(p, s, glass.adjusted(-10, -12, 10, 11), false);
    const auto ink = case_print(s.hood);
    text_at(p, QRectF(151, s.exam_top ? 25 : 27, 123, 18), s.model, ink, 14,
            Qt::AlignRight | Qt::AlignVCenter, true, true, true);
    if (s.exam_top)
        text_at(p, QRectF(164, 43, 110, 9), s.display_marking, ink, 8,
                Qt::AlignRight | Qt::AlignVCenter, true);
    else
        text_at(p, QRectF(55, s.entry_navy ? 193 : 210, 210, 16), s.display_marking, ink, 11,
                Qt::AlignCenter, true);
    // Side grip ridges are the visible edge of the rear cover. Render as
    // short, low-contrast strokes in the rail, not an extra side panel.
    p.setPen(QPen(s.side_rail.darker(124), 0.65));
    for (int y = 82; y <= 168; y += 6) {
        const qreal dx = 2 + (y - 125) * (y - 125) / 2100.0;
        p.drawLine(QPointF(dx, y), QPointF(dx + 3, y));
        p.drawLine(QPointF(320 - dx, y), QPointF(317 - dx, y));
    }
    draw_round_replay(p, s);
}
void draw_classic_housing(QPainter& p, const SkinDefinition& s) {
    paint_satin(p, classic_outline(), s.side_rail, s.edge);
    paint_satin(p, classic_keywell(), s.shell, s.shell.darker(152));
    // The original lower frame shows a distinct bottom lip and shallow
    // reflection just above it, with the cover's shoulders on top.
    p.setPen(QPen(s.shell.lighter(124), 0.75));
    QPainterPath lip;
    lip.moveTo(41, 620);
    lip.cubicTo(95, 638, 231, 638, 285, 620);
    p.drawPath(lip);
    paint_satin(p, classic_display_cap(), s.hood, s.hood.darker(128), true);
    draw_upright_glass(p, s, QRectF(19, 48, 288, 176), true);
    const auto ink = case_print(s.hood);
    text_at(p, QRectF(156, 20, 133, 19), s.model, ink, 14, Qt::AlignRight | Qt::AlignVCenter, true,
            true, true);
    text_at(p, QRectF(30, 226, 266, 20), s.display_marking, ink, 12, Qt::AlignCenter, true, true);
    draw_round_replay(p, s);
}
void draw_slim_rocker(QPainter& p, const SkinDefinition& s) {
    const QRectF pad(s.replay_bounds);
    QPainterPath outline;
    outline.addEllipse(pad.adjusted(-1, -1, 1, 1));
    paint_satin(p, outline, s.shell.darker(114), s.shell.darker(151));
    // The four caps occupy sectors of an oval, separated by a silver hub.
    // Preserve the existing rectangular accessible hit regions, but draw
    // the actual curved cap outlines and split lines.
    for (const auto& group : s.groups) {
        for (const auto& key : group.keys) {
            if (key.role != QStringLiteral("replay"))
                continue;
            QPainterPath hit;
            hit.addRoundedRect(QRectF(key.bounds).adjusted(1, 1, -1, -1), 5, 5);
            QPainterPath cap = outline.intersected(hit);
            const auto box = cap.boundingRect();
            QLinearGradient gradient(box.topLeft(), box.bottomLeft());
            gradient.setColorAt(0, s.replay.lighter(132));
            gradient.setColorAt(0.5, s.replay);
            gradient.setColorAt(1, s.replay.darker(125));
            p.setBrush(gradient);
            p.setPen(QPen(s.replay.darker(156), 0.8));
            p.drawPath(cap);
        }
    }
    const QRectF centre(47, 471, 50, 25);
    p.setPen(QPen(s.shell.darker(140), 0.7));
    p.setBrush(s.shell.lighter(115));
    p.drawRoundedRect(centre, 7, 7);
    text_at(p, centre.adjusted(2, 0, -2, 0), QStringLiteral("REPLAY"), QColor(60, 63, 69), 9,
            Qt::AlignCenter, true);
}
void draw_slim_housing(QPainter& p, const SkinDefinition& s) {
    // A flat, open clamshell: separate upper lid, hinge barrel and lower tray.
    QPainterPath base;
    base.moveTo(17, 266);
    base.lineTo(383, 266);
    base.quadTo(397, 270, 397, 293);
    base.lineTo(398, 520);
    base.quadTo(398, 538, 375, 539);
    base.lineTo(25, 539);
    base.quadTo(2, 538, 2, 520);
    base.lineTo(3, 293);
    base.quadTo(3, 270, 17, 266);
    base.closeSubpath();
    paint_moulding(p, base, s.side_rail, s.edge);
    QPainterPath tray;
    tray.addRoundedRect(QRectF(9, 284, 382, 248), 12, 12);
    paint_moulding(p, tray, s.shell, s.shell.darker(148), true);
    QPainterPath lid;
    lid.addRoundedRect(QRectF(3, 4, 394, 249), 14, 14);
    paint_moulding(p, lid, s.hood, s.edge, true);
    QPainterPath inset;
    inset.addRoundedRect(QRectF(18, 17, 364, 219), 8, 8);
    paint_moulding(p, inset, s.hood.lighter(105), s.hood.darker(132), true);
    p.setPen(QPen(s.hood.darker(175), 0.6));
    p.setBrush(s.hood.darker(130));
    p.drawRoundedRect(QRectF(10, 30, 5, 15), 2, 2);
    p.drawRoundedRect(QRectF(385, 30, 5, 15), 2, 2);
    draw_lcd_pocket(p, s, QRectF(60, 44, 284, 156), 7, 4);
    const auto ink = case_print(s.hood);
    text_at(p, QRectF(167, 25, 189, 17), s.display_marking, ink, 14,
            Qt::AlignRight | Qt::AlignVCenter, false, true);
    p.setBrush(s.hood.darker(111));
    p.setPen(QPen(s.hood.darker(152), 0.8));
    p.drawRoundedRect(QRectF(145, 202, 110, 19), 3, 3);
    text_at(p, QRectF(149, 202, 102, 19), s.model, ink, 13, Qt::AlignCenter, true, true, true);
    // Hinged joint, with the dark pivot gap and brushed cylindrical barrel.
    p.setPen(Qt::NoPen);
    p.setBrush(s.side_rail.darker(175));
    p.drawRoundedRect(QRectF(42, 244, 316, 31), 5, 5);
    const QRectF hinge(8, 247, 384, 48);
    QLinearGradient barrel(hinge.topLeft(), hinge.bottomLeft());
    barrel.setColorAt(0, s.hood.darker(156));
    barrel.setColorAt(0.17, s.hood.lighter(126));
    barrel.setColorAt(0.35, s.hood.lighter(147));
    barrel.setColorAt(0.66, s.hood);
    barrel.setColorAt(1, s.hood.darker(152));
    p.setBrush(barrel);
    p.setPen(QPen(s.hood.darker(150), 0.8));
    p.drawRoundedRect(hinge, 9, 9);
    p.setPen(QPen(s.hood.darker(154), 0.8));
    p.drawLine(QPointF(44, 250), QPointF(44, 293));
    p.drawLine(QPointF(356, 250), QPointF(356, 293));
    draw_slim_rocker(p, s);
    // Slim-only Help/Light keycaps are visual details. The active guest is
    // still the common GII key matrix: no unsupported key is injected.
    for (const auto& cap : {QRectF(132, 451, 30, 21), QRectF(132, 496, 30, 21)}) {
        QLinearGradient gradient(cap.topLeft(), cap.bottomLeft());
        gradient.setColorAt(0, s.replay.lighter(127));
        gradient.setColorAt(1, s.replay.darker(124));
        p.setPen(QPen(s.replay.darker(149), 0.7));
        p.setBrush(gradient);
        p.drawEllipse(cap);
    }
    text_at(p, QRectF(133, 451, 28, 21), QStringLiteral("HELP"), QColor(240, 240, 236), 10,
            Qt::AlignCenter, true);
    text_at(p, QRectF(128, 482, 38, 12), QStringLiteral("LIGHT"), ink, 9, Qt::AlignCenter);
    text_at(p, QRectF(133, 496, 28, 21), QStringLiteral("☼"), QColor(230, 243, 244), 15,
            Qt::AlignCenter);
}

} // namespace

Faceplate::Faceplate(const SkinDefinition& skin, QWidget* parent) : QWidget(parent), skin_(skin) {
    setObjectName(QStringLiteral("calculator-body"));
    setMinimumSize(skin_.housing == HousingStyle::slim ? QSize(320, 450) : QSize(248, 510));
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    QString family;
    if (!skin_.font_data.isEmpty()) {
        font_id_ = QFontDatabase::addApplicationFontFromData(skin_.font_data);
        const auto families = QFontDatabase::applicationFontFamilies(font_id_);
        if (!families.isEmpty())
            family = families.front();
    }
    for (const auto& group : skin_.groups)
        for (const auto& key : group.keys)
            buttons_.emplace_back(new FaceKey(key, skin_.refined, skin_.housing, this,
                                              !skin_.background.isNull(), skin_.image_labels,
                                              family),
                                  key.bounds);
}

Faceplate::~Faceplate() {
    if (font_id_ >= 0)
        QFontDatabase::removeApplicationFont(font_id_);
}

void Faceplate::attach_lcd(QWidget* lcd) {
    lcd_ = lcd;
    position_children();
}

void Faceplate::set_keypad_only(bool enabled) {
    keypad_only_ = enabled;
    setMinimumSize(skin_.housing == HousingStyle::slim
                       ? (enabled ? QSize(320, 220) : QSize(320, 450))
                       : (enabled ? QSize(248, 334) : QSize(248, 510)));
    updateGeometry();
    position_children();
    update();
}

QSize Faceplate::sizeHint() const {
    return {skin_.canvas.width() + 16,
            skin_.canvas.height() + 16 - (keypad_only_ ? skin_.keypad_top : 0)};
}

QRectF Faceplate::drawing_area() const {
    const int top = keypad_only_ ? skin_.keypad_top : 0;
    const int skin_width = skin_.canvas.width(), skin_height = skin_.canvas.height();
    const qreal scale = std::max(qreal(0.01), std::min(qreal(width() - 16) / skin_width,
                                                       qreal(height() - 16) / (skin_height - top)));
    const qreal w = skin_width * scale;
    const qreal h = skin_height * scale;
    return {(width() - w) / 2, (height() - (skin_height - top) * scale) / 2 - top * scale, w, h};
}

void Faceplate::position_children() {
    const QRectF area = drawing_area();
    const qreal scale = area.width() / skin_.canvas.width();
    const auto place = [&](QWidget* widget, const QRect& bounds) {
        widget->setGeometry(qRound(area.x() + bounds.x() * scale),
                            qRound(area.y() + bounds.y() * scale), qRound(bounds.width() * scale),
                            qRound(bounds.height() * scale));
    };
    if (lcd_)
        place(lcd_, skin_.display_bounds);
    for (const auto& [button, bounds] : buttons_)
        place(button, bounds);
}

void Faceplate::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
    position_children();
}

void Faceplate::set_exam_led(unsigned level) {
    if (exam_led_level_ == level)
        return;
    exam_led_level_ = level;
    if (skin_.exam)
        update();
}
void Faceplate::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const auto area = drawing_area();
    painter.translate(area.topLeft());
    painter.scale(area.width() / skin_.canvas.width(), area.height() / skin_.canvas.height());
    if (keypad_only_)
        painter.setClipRect(QRectF(0, skin_.keypad_top, skin_.canvas.width(),
                                   skin_.canvas.height() - skin_.keypad_top));
    if (!skin_.background.isNull()) {
        painter.drawImage(QPoint(0, 0), skin_.background);
        return;
    }
    if (skin_.housing == HousingStyle::compact) {
        draw_entry_housing(painter, skin_);
    } else if (skin_.housing == HousingStyle::classic) {
        draw_classic_housing(painter, skin_);
    } else if (skin_.housing == HousingStyle::slim) {
        draw_slim_housing(painter, skin_);
    } else if (skin_.refined) {
        draw_refined_housing(painter, skin_);
    } else {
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
        text_at(painter, QRectF(162, 17, 121, 26), skin_.model, QColor(37, 40, 43), 14,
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
        text_at(painter, QRectF(30, 218, 260, 17), skin_.display_marking, skin_.panel_ink, 10,
                Qt::AlignCenter, true, true);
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
        text_at(painter, QRectF(228, 342, 42, 14), QStringLiteral("REPLAY"),
                skin_.replay.darker(175), 9, Qt::AlignCenter, true);
    }
    if (!skin_.bottom_marking.isEmpty()) {
        const int offset = skin_.housing == HousingStyle::compact ? 36 : 20;
        text_at(painter, QRectF(12, skin_.canvas.height() - offset, skin_.canvas.width() - 24, 14),
                skin_.bottom_marking, QColor(162, 42, 42), 10, Qt::AlignCenter, true);
    }
    if (skin_.exam) {
        // Read-only presentation of the core's cycle-timed lamp envelope.
        const QRectF lens(skin_.canvas.width() - 61, 3, 15, 4);
        if (exam_led_level_) {
            QColor halo(255, 40, 28, 55 + int(exam_led_level_) * 35);
            painter.setPen(Qt::NoPen);
            painter.setBrush(halo);
            painter.drawRoundedRect(lens.adjusted(-2, -1, 2, 1), 3, 3);
        }
        painter.setPen(QPen(skin_.edge, 0.5));
        painter.setBrush(exam_led_level_ ? QColor(180 + int(exam_led_level_) * 25,
                                                  20 + int(exam_led_level_) * 12, 16)
                                         : QColor(146, 151, 151));
        painter.drawRoundedRect(lens, 1.5, 1.5);
    }
    for (const auto& group : skin_.groups) {
        for (const auto& key : group.keys) {
            const auto& bounds = key.bounds;
            const bool upper = skin_.housing != HousingStyle::slim &&
                               bounds.y() < (skin_.housing == HousingStyle::classic   ? 395
                                             : skin_.housing == HousingStyle::compact ? 353
                                             : skin_.refined                          ? 378
                                                                                      : 398);
            const QColor shift = upper ? skin_.shift_ink : skin_.lower_shift_ink;
            const QColor alpha = upper ? skin_.alpha_ink : skin_.lower_alpha_ink;
            const bool slim = skin_.housing == HousingStyle::slim;
            const int legend_pixels =
                skin_.housing == HousingStyle::gii ? (skin_.refined ? 8 : 10) : (slim ? 7 : 9);
            const bool bold = !skin_.refined;
            const QRectF label(bounds.x(), bounds.y() - (slim ? 9 : 12), bounds.width(),
                               slim ? 8 : 11);
            if (skin_.refined && key.shift_legend == QStringLiteral("☼ LIGHT")) {
                text_at(painter, label.adjusted(0, 0, -24, 0), QStringLiteral("☼"),
                        QColor(92, 174, 166), 9, Qt::AlignCenter);
                text_at(painter, label.adjusted(12, 0, 0, 0), QStringLiteral("LIGHT"), shift,
                        legend_pixels, Qt::AlignCenter);
            } else if (!key.shift_legend.isEmpty() && !key.alpha_legend.isEmpty()) {
                const qreal alpha_width = key.alpha_legend.size() > 1 ? 20 : 9;
                text_at(painter, label.adjusted(0, 0, -alpha_width - 1, 0), key.shift_legend, shift,
                        legend_pixels, Qt::AlignLeft | Qt::AlignVCenter, bold);
                text_at(painter, label.adjusted(label.width() - alpha_width, 0, 0, 0),
                        key.alpha_legend, alpha, legend_pixels, Qt::AlignRight | Qt::AlignVCenter,
                        bold);
            } else if (!key.shift_legend.isEmpty()) {
                text_at(painter, label, key.shift_legend, shift, legend_pixels, Qt::AlignCenter,
                        bold);
            } else if (!key.alpha_legend.isEmpty()) {
                text_at(painter, label, key.alpha_legend, alpha, legend_pixels,
                        Qt::AlignRight | Qt::AlignVCenter, bold);
            }
        }
    }
}
} // namespace emu98::desktop
