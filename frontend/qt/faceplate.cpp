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

QPainterPath key_shape(const QRectF& area, bool soft, bool refined, HousingStyle housing) {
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
            // Entry-range soft keys have a shallow rounded trapezoid, rather
            // than the long teardrop used by the GII function bank.
            path.moveTo(x + w * 0.14, y);
            path.quadTo(x + w * 0.5, y - h * 0.035, x + w * 0.86, y);
            path.quadTo(x + w, y + h * 0.02, x + w * 0.95, y + h * 0.30);
            path.cubicTo(x + w * 0.93, y + h * 0.78, x + w * 0.76, y + h, x + w * 0.51, y + h);
            path.cubicTo(x + w * 0.23, y + h, x + w * 0.06, y + h * 0.78, x + w * 0.05,
                         y + h * 0.30);
            path.quadTo(x, y + h * 0.02, x + w * 0.14, y);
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
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(0, 0, 0, 95));
        painter.drawPath(key_shape(key_area.translated(0, 1), soft, refined_, housing_));
        const QColor tone = isDown()       ? fill_.darker(120)
                            : underMouse() ? fill_.lighter(110)
                                           : fill_;
        const QRectF surface = key_area.translated(0, isDown() ? 1 : 0);
        QLinearGradient gradient(surface.topLeft(), surface.bottomLeft());
        gradient.setColorAt(0, tone.lighter(refined_ ? 111 : 116));
        gradient.setColorAt(0.4, tone);
        gradient.setColorAt(1, tone.darker(refined_ ? 114 : 106));
        painter.setPen(QPen(tone.darker(refined_ ? 128 : 150), refined_ ? 0.65 : 0.8));
        painter.setBrush(gradient);
        painter.drawPath(key_shape(surface, soft, refined_, housing_));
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
// The entry-level range has its own full-height coloured face and thin
// wraparound moulding. The lid of the display pocket is a separate part of
// the same colour, not the dark upper keypad insert of the GII.
// The 7400/9750 case: nearly vertical lower rails, a short shoulder below
// the display, thin wraparound trim and a very broad bottom corner radius.
// The reference silhouettes were sampled separately from the official front
// views. Coordinates are in the 320 x 660 entry canvas, not GII coordinates.
QPainterPath entry_outline(bool inset) {
    QPainterPath path;
    path.moveTo(29, 5);
    path.cubicTo(79, 1, 241, 1, 291, 5);
    path.cubicTo(308, 7, 313, 16, 315, 39);
    path.cubicTo(321, 84, 319, 133, 314, 177);
    path.cubicTo(312, 198, 308, 215, 304, 240);
    path.cubicTo(300, 271, 300, 321, 300, 367);
    path.lineTo(299, 600);
    path.cubicTo(299, 630, 292, 646, 267, 651);
    path.cubicTo(232, 659, 88, 659, 53, 651);
    path.cubicTo(28, 646, 21, 630, 21, 600);
    path.lineTo(20, 367);
    path.cubicTo(20, 321, 20, 271, 16, 240);
    path.cubicTo(12, 215, 8, 198, 6, 177);
    path.cubicTo(1, 133, -1, 84, 5, 39);
    path.cubicTo(7, 16, 12, 7, 29, 5);
    path.closeSubpath();
    if (inset) {
        QTransform transform;
        transform.translate(5, 5);
        transform.scale(310.0 / 320.0, 648.0 / 660.0);
        return transform.map(path);
    }
    return path;
}
QPainterPath entry_display_cap() {
    QPainterPath path;
    path.moveTo(32, 12);
    path.cubicTo(88, 7, 232, 7, 288, 12);
    path.quadTo(305, 13, 307, 42);
    path.cubicTo(311, 89, 307, 151, 301, 194);
    path.quadTo(299, 221, 282, 225);
    path.cubicTo(220, 235, 100, 235, 38, 225);
    path.quadTo(21, 221, 19, 194);
    path.cubicTo(13, 151, 9, 89, 13, 42);
    path.quadTo(15, 13, 32, 12);
    path.closeSubpath();
    return path;
}
// First-generation 9860: independently sampled 326 x 662 silhouette.
// A rectangular silver lid sits over a dark base, with a short step at the
// lid/base junction. The base tapers gently all the way to a broad curved
// bottom bumper; there is no GII-style waist or full-height inset cap.
QPainterPath classic_outline() {
    QPainterPath path;
    path.moveTo(24, 4);
    path.cubicTo(77, 0, 249, 0, 302, 4);
    path.quadTo(323, 4, 324, 30);
    path.cubicTo(328, 83, 324, 159, 320, 214);
    path.cubicTo(318, 237, 316, 251, 315, 270);
    path.cubicTo(311, 348, 310, 467, 309, 609);
    path.quadTo(308, 640, 282, 647);
    path.cubicTo(227, 664, 99, 664, 44, 647);
    path.quadTo(18, 640, 17, 609);
    path.cubicTo(16, 467, 15, 348, 11, 270);
    path.cubicTo(10, 251, 8, 237, 6, 214);
    path.cubicTo(2, 159, -2, 83, 2, 30);
    path.quadTo(3, 4, 24, 4);
    path.closeSubpath();
    return path;
}
QPainterPath classic_display_cap() {
    QPainterPath path;
    path.moveTo(25, 7);
    path.cubicTo(87, 3, 239, 3, 301, 7);
    path.quadTo(319, 8, 320, 32);
    path.cubicTo(323, 88, 319, 169, 315, 212);
    path.quadTo(314, 229, 306, 239);
    path.lineTo(306, 248);
    path.quadTo(163, 257, 20, 248);
    path.lineTo(20, 239);
    path.quadTo(12, 229, 11, 212);
    path.cubicTo(7, 169, 3, 88, 6, 32);
    path.quadTo(7, 8, 25, 7);
    path.closeSubpath();
    return path;
}
QPainterPath classic_keywell() {
    QPainterPath path;
    path.moveTo(21, 238);
    path.quadTo(163, 246, 305, 238);
    path.cubicTo(306, 322, 303, 458, 300, 604);
    path.quadTo(299, 621, 277, 626);
    path.cubicTo(219, 638, 107, 638, 49, 626);
    path.quadTo(27, 621, 26, 604);
    path.cubicTo(23, 458, 20, 322, 21, 238);
    path.closeSubpath();
    return path;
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
void draw_entry_housing(QPainter& p, const SkinDefinition& s) {
    paint_satin(p, entry_outline(false), s.side_rail, s.edge);
    paint_satin(p, entry_outline(true), s.shell, s.shell.darker(125));
    // Single broad, gently curved keypad insert; the seam begins at the
    // base of the screen cap and follows the almost straight side rails.
    QPainterPath well;
    well.moveTo(24, 226);
    well.quadTo(160, 242, 296, 226);
    well.cubicTo(293, 292, 293, 341, 293, 395);
    well.lineTo(291, 612);
    well.quadTo(290, 633, 267, 640);
    well.quadTo(160, 650, 53, 640);
    well.quadTo(30, 633, 29, 612);
    well.lineTo(27, 395);
    well.cubicTo(27, 341, 27, 292, 24, 226);
    well.closeSubpath();
    paint_satin(p, well, s.shell.darker(106), s.shell.darker(122));
    paint_satin(p, entry_display_cap(), s.hood, s.hood.darker(126));
    draw_lcd_pocket(p, s, QRectF(34, 53, 252, 155), 5, 4);
    const auto ink = case_print(s.hood);
    // No manufacturer wordmark or raster product photograph is redistributed.
    // Keep the normal brand/name layout with an original Emu98 inscription.
    text_at(p, QRectF(35, 23, 104, 18), QStringLiteral("Emu98"), ink, 16,
            Qt::AlignLeft | Qt::AlignVCenter, true);
    text_at(p, QRectF(140, s.exam_top ? 19 : 24, 143, 17), s.model, ink, 13,
            Qt::AlignRight | Qt::AlignVCenter, true, true, true);
    if (s.exam_top)
        text_at(p, QRectF(163, 38, 120, 10), s.display_marking, ink, 8,
                Qt::AlignRight | Qt::AlignVCenter, true);
    else
        text_at(p, QRectF(55, 211, 210, 15), s.display_marking, ink, 11, Qt::AlignCenter, true);
    draw_round_replay(p, s);
}
void draw_classic_housing(QPainter& p, const SkinDefinition& s) {
    paint_satin(p, classic_outline(), s.side_rail, s.edge);
    paint_satin(p, classic_keywell(), s.shell, s.shell.darker(123));
    paint_satin(p, classic_display_cap(), s.hood, s.hood.darker(135), true);
    draw_lcd_pocket(p, s, QRectF(17, 48, 292, 175), 5, 4);
    const auto ink = case_print(s.hood);
    text_at(p, QRectF(42, 18, 110, 18), QStringLiteral("Emu98"), ink, 16,
            Qt::AlignLeft | Qt::AlignVCenter, true);
    text_at(p, QRectF(153, 18, 139, 18), s.model, ink, 14, Qt::AlignRight | Qt::AlignVCenter, true,
            true, true);
    text_at(p, QRectF(30, 226, 266, 19), s.display_marking, ink, 12, Qt::AlignCenter, true, true);
    draw_round_replay(p, s);
}
void draw_slim_rocker(QPainter& p, const SkinDefinition& s) {
    // The Slim has four physically separate rocker caps around a fixed centre,
    // unlike the round integrated REPLAY key on the upright calculators.
    const QRectF pad(s.replay_bounds);
    p.setPen(QPen(s.shell.darker(165), 0.9));
    p.setBrush(s.shell.darker(130));
    p.drawRoundedRect(pad.adjusted(-1, -1, 1, 1), 20, 20);
    for (const auto& group : s.groups) {
        for (const auto& key : group.keys) {
            if (key.role != QStringLiteral("replay"))
                continue;
            const auto cap = QRectF(key.bounds).adjusted(1, 1, -1, -1);
            QLinearGradient gradient(cap.topLeft(), cap.bottomLeft());
            gradient.setColorAt(0, s.replay.lighter(134));
            gradient.setColorAt(0.38, s.replay);
            gradient.setColorAt(1, s.replay.darker(132));
            p.setBrush(gradient);
            p.setPen(QPen(s.replay.darker(156), 0.9));
            p.drawRoundedRect(cap, 6, 6);
        }
    }
    const QRectF centre(55, 477, 42, 27);
    QLinearGradient plate(centre.topLeft(), centre.bottomLeft());
    plate.setColorAt(0, s.shell.lighter(133));
    plate.setColorAt(1, s.shell.darker(111));
    p.setPen(QPen(s.shell.darker(145), 0.6));
    p.setBrush(plate);
    p.drawRoundedRect(centre, 6, 6);
    text_at(p, centre.adjusted(2, 0, -2, 0), QStringLiteral("REPLAY"), QColor(60, 63, 69), 9,
            Qt::AlignCenter, true);
}
void draw_slim_housing(QPainter& p, const SkinDefinition& s) {
    // A flat, open clamshell: separate upper lid, hinge barrel and lower tray.
    QPainterPath base;
    base.moveTo(17, 266);
    base.lineTo(383, 266);
    base.quadTo(397, 270, 397, 293);
    base.lineTo(398, 522);
    base.quadTo(398, 544, 375, 545);
    base.lineTo(25, 545);
    base.quadTo(2, 544, 2, 522);
    base.lineTo(3, 293);
    base.quadTo(3, 270, 17, 266);
    base.closeSubpath();
    paint_moulding(p, base, s.side_rail, s.edge);
    QPainterPath tray;
    tray.addRoundedRect(QRectF(9, 280, 382, 254), 12, 12);
    paint_moulding(p, tray, s.shell, s.shell.darker(148), true);
    QPainterPath lid;
    lid.addRoundedRect(QRectF(3, 4, 394, 266), 14, 14);
    paint_moulding(p, lid, s.hood, s.edge, true);
    QPainterPath inset;
    inset.addRoundedRect(QRectF(18, 17, 364, 224), 8, 8);
    paint_moulding(p, inset, s.hood.lighter(105), s.hood.darker(132), true);
    p.setPen(QPen(s.hood.darker(175), 0.6));
    p.setBrush(s.hood.darker(130));
    p.drawRoundedRect(QRectF(10, 30, 5, 15), 2, 2);
    p.drawRoundedRect(QRectF(385, 30, 5, 15), 2, 2);
    draw_lcd_pocket(p, s, QRectF(51, 44, 298, 158), 7, 4);
    const auto ink = case_print(s.hood);
    text_at(p, QRectF(43, 25, 107, 17), QStringLiteral("Emu98"), ink, 17,
            Qt::AlignLeft | Qt::AlignVCenter, true);
    text_at(p, QRectF(167, 25, 189, 17), s.display_marking, ink, 14,
            Qt::AlignRight | Qt::AlignVCenter, false, true);
    p.setBrush(s.hood.darker(111));
    p.setPen(QPen(s.hood.darker(152), 0.8));
    p.drawRoundedRect(QRectF(132, 209, 136, 20), 3, 3);
    text_at(p, QRectF(136, 209, 128, 20), s.model, ink, 13, Qt::AlignCenter, true, true, true);
    // Hinged joint, with the dark pivot gap and brushed cylindrical barrel.
    p.setPen(Qt::NoPen);
    p.setBrush(s.side_rail.darker(175));
    p.drawRoundedRect(QRectF(38, 250, 324, 28), 5, 5);
    const QRectF hinge(8, 251, 384, 42);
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
    p.drawLine(QPointF(40, 254), QPointF(40, 290));
    p.drawLine(QPointF(360, 254), QPointF(360, 290));
    draw_slim_rocker(p, s);
    // Slim-only Help/Light keycaps are visual details. The active guest is
    // still the common GII key matrix: no unsupported key is injected.
    for (const auto& cap : {QRectF(138, 454, 34, 23), QRectF(138, 499, 34, 23)}) {
        QLinearGradient gradient(cap.topLeft(), cap.bottomLeft());
        gradient.setColorAt(0, s.replay.lighter(127));
        gradient.setColorAt(1, s.replay.darker(124));
        p.setPen(QPen(s.replay.darker(149), 0.7));
        p.setBrush(gradient);
        p.drawEllipse(cap);
    }
    text_at(p, QRectF(139, 454, 32, 23), QStringLiteral("HELP"), QColor(240, 240, 236), 10,
            Qt::AlignCenter, true);
    text_at(p, QRectF(135, 484, 39, 12), QStringLiteral("LIGHT"), ink, 9, Qt::AlignCenter);
    text_at(p, QRectF(139, 499, 32, 23), QStringLiteral("☼"), QColor(230, 243, 244), 15,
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
        text_at(painter, QRectF(35, 17, 110, 26), QStringLiteral("Emu98"), QColor(37, 40, 43), 19,
                Qt::AlignLeft | Qt::AlignVCenter, true);
        text_at(painter, QRectF(162, 17, 121, 26), QStringLiteral("fx-9860GII"), QColor(37, 40, 43),
                14, Qt::AlignRight | Qt::AlignVCenter, true, true);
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
    if (!skin_.bottom_marking.isEmpty())
        text_at(painter, QRectF(12, skin_.canvas.height() - 20, skin_.canvas.width() - 24, 14),
                skin_.bottom_marking, QColor(162, 42, 42), 10, Qt::AlignCenter, true);
    if (skin_.exam) {
        // The original exam lamp is on the top edge. Its lens is drawn
        // unlit; a skin must not invent a hardware or exam-mode status.
        painter.setPen(QPen(skin_.edge, 0.5));
        painter.setBrush(QColor(146, 151, 151));
        painter.drawRoundedRect(QRectF(skin_.canvas.width() - 48, 5, 12, 4), 1.5, 1.5);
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
