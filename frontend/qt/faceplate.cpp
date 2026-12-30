#include <QSet>
#include "faceplate.hpp"
#include <QSvgRenderer>

#include <QFontMetrics>
#include <QFontDatabase>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QRadialGradient>
#include <QResizeEvent>
#include <QStringList>
#include <QTransform>

#include <algorithm>
#include <array>
#include <cmath>
#include <span>

namespace emu98::desktop {
namespace {
struct PrintRun {
    QString text;
    qreal relative_size;
    bool bold = false;
    bool italic = false;
    bool top = false;
};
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

// Compose independent print runs on one typographic line. Align each run by
// its actual font metrics instead of shrinking an entire compound label.
void print_runs(QPainter& p, const QRectF& area, const QColor& ink, int pixels,
                std::span<const PrintRun> runs) {
    std::vector<QFont> fonts;
    fonts.reserve(runs.size());
    qreal width = 0, height = 0;
    for (const auto& run : runs) {
        auto font = printed_font(false, run.bold, run.italic);
        font.setPixelSize(std::max(5, qRound(pixels * run.relative_size)));
        const QFontMetricsF fm(font);
        width += fm.horizontalAdvance(run.text);
        height = std::max(height, fm.ascent() + fm.descent());
        fonts.push_back(font);
    }
    if (width <= 0 || height <= 0)
        return;
    const qreal scale = std::min({qreal(1), area.width() / width, area.height() / height});
    p.save();
    p.setClipRect(area, Qt::IntersectClip);
    p.translate(area.center());
    p.scale(scale, scale);
    p.setPen(ink);
    qreal x = -width / 2;
    for (std::size_t i = 0; i < runs.size(); ++i) {
        const QFontMetricsF fm(fonts[i]);
        const auto& run = runs[i];
        const qreal top = run.top ? -height / 2 : -(fm.ascent() + fm.descent()) / 2;
        p.setFont(fonts[i]);
        p.drawText(QPointF(x, top + fm.ascent()), run.text);
        x += fm.horizontalAdvance(run.text);
    }
    p.restore();
}
void draw_display_marking(QPainter& p, const QRectF& area, const QString& marking,
                          const QColor& ink, int pixels) {
    if (marking.startsWith(QStringLiteral("USB POWER GRAPHIC"))) {
        const std::array runs{
            PrintRun{QStringLiteral("USB"), 1.24, true, true},
            PrintRun{QStringLiteral(" POWER GRAPHIC"), 1.0, true},
            PrintRun{marking.endsWith(QLatin1Char('2')) ? QStringLiteral(" 2") : QString{}, 1.24,
                     true}};
        print_runs(p, area, ink, pixels, runs);
    } else if (marking.startsWith(QStringLiteral("GRAPHIQUE USB"))) {
        const std::array runs{
            PrintRun{QStringLiteral("GRAPHIQUE "), 1.0, true},
            PrintRun{QStringLiteral("USB"), 1.24, true, true},
            PrintRun{marking.endsWith(QLatin1Char('2')) ? QStringLiteral(" 2") : QString{}, 1.24,
                     true}};
        print_runs(p, area, ink, pixels, runs);
    } else {
        text_at(p, area, marking, ink, pixels, Qt::AlignCenter, true);
    }
}
// Artwork is vector geometry, not substitute Unicode glyphs from an arbitrary
// system font. These helpers share the available secondary-legend rectangle.
void draw_sun(QPainter& p, const QRectF& box, const QColor& ink) {
    p.save();
    p.translate(box.center());
    const qreal r = std::min(box.width(), box.height()) / 2;
    p.setPen(Qt::NoPen);
    p.setBrush(ink);
    p.drawEllipse(QPointF(), r * 0.43, r * 0.43);
    p.setPen(QPen(ink, r * 0.18, Qt::SolidLine, Qt::RoundCap));
    for (int i = 0; i < 6; ++i) {
        p.drawLine(QPointF(0, -r * 0.62), QPointF(0, -r * 0.93));
        p.rotate(60);
    }
    p.restore();
}
QColor printed_ink(QColor ink, bool shaded) {
    if (!shaded || !ink.isValid())
        return ink;
    const auto dim = [](int c) { return (c * (255 - overlay_shade.alpha()) + 127) / 255; };
    return QColor(dim(ink.red()), dim(ink.green()), dim(ink.blue()), ink.alpha());
}
void draw_light_legend(QPainter& p, const QRectF& area, const QColor& shift, const QColor& ground,
                       int pixels, bool shaded) {
    const qreal height = std::min(area.height(), qreal(pixels) + 2);
    const qreal width = std::min(area.width(), height * 3.75);
    const QRectF row(area.center().x() - width / 2, area.center().y() - height / 2, width, height);
    const QRectF icon(row.x(), row.y(), height, height);
    draw_sun(p, icon, printed_ink(QColor(91, 191, 181), shaded));
    const QRectF block = row.adjusted(height + 1, height * 0.12, 0, -height * 0.12);
    p.save();
    p.fillRect(block, shift);
    text_at(p, block.adjusted(0.6, 0, -0.6, 0), QStringLiteral("LIGHT"), ground,
            std::max(5, qRound(height * 0.76)), Qt::AlignCenter, true);
    p.restore();
}
void draw_lock_legend(QPainter& p, const QRectF& area, const QColor& ink, int pixels) {
    const qreal h = std::min(area.height() - 0.6, qreal(pixels) + 0.5);
    const qreal w = std::min(area.width(), h * 3.8);
    const QRectF row(area.center().x() - w / 2, area.center().y() - h / 2, w, h);
    const QRectF a(row.x() + 0.5, row.y() + 0.5, h * 0.79, h - 1);
    p.save();
    p.setPen(QPen(ink, 0.65));
    p.setBrush(Qt::NoBrush);
    p.drawRect(a);
    text_at(p, a, QStringLiteral("A"), ink, std::max(5, qRound(h * 0.82)), Qt::AlignCenter, true);
    text_at(p, row.adjusted(h * 0.82, 0, 0, 0), QStringLiteral("-LOCK"), ink, pixels,
            Qt::AlignLeft | Qt::AlignVCenter, true);
    p.restore();
}
void draw_fraction_template(QPainter& p, const QRectF& area, const QColor& ink, bool mixed) {
    const qreal scale = std::min(area.width() / (mixed ? 13.0 : 8.0), area.height() / 12.0);
    p.save();
    p.translate(area.center());
    p.scale(scale, scale);
    p.setPen(QPen(ink, 0.9));
    p.setBrush(Qt::NoBrush);
    const qreal x = mixed ? 2.5 : 0;
    p.drawRect(QRectF(x - 2.6, -5.0, 5.2, 3.2));
    p.drawLine(QPointF(x - 3.8, 0), QPointF(x + 3.8, 0));
    p.drawRect(QRectF(x - 2.6, 1.8, 5.2, 3.2));
    if (mixed) {
        p.setPen(Qt::NoPen);
        p.setBrush(ink);
        p.drawRect(QRectF(-6.2, -1.9, 3.8, 3.8));
    }
    p.restore();
}
void draw_fraction_conversion(QPainter& p, const QRectF& area, const QColor& ink, bool french) {
    // a and the two stacked fractions, with a double-headed arrow.
    const qreal extra = french ? 4.0 : 0.0;
    const qreal scale = std::min(area.width() / (31.0 + extra), area.height() / 12.0);
    p.save();
    p.translate(area.center());
    p.scale(scale, scale);
    p.translate(extra / 2, 0);
    text_at(p, QRectF(-15.5 - extra, -5.5, 6.5 + extra, 11),
            french ? QStringLiteral("a+") : QStringLiteral("a"), ink, 8, Qt::AlignCenter, true);
    const auto fraction = [&](qreal x, const QString& numerator) {
        text_at(p, QRectF(x - 3.5, -6, 7, 6), numerator, ink, 6, Qt::AlignCenter, true);
        p.setPen(QPen(ink, 0.7));
        p.drawLine(QPointF(x - 3.4, 0), QPointF(x + 3.4, 0));
        text_at(p, QRectF(x - 3.5, 0, 7, 6), QStringLiteral("c"), ink, 6, Qt::AlignCenter, true);
    };
    fraction(-5.3, QStringLiteral("b"));
    fraction(11.4, QStringLiteral("d"));
    p.setPen(QPen(ink, 0.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.drawLine(QPointF(-0.6, 0), QPointF(6.7, 0));
    for (const qreal y : {-1.7, 1.7}) {
        p.drawLine(QPointF(-0.6, 0), QPointF(1.3, y));
        p.drawLine(QPointF(6.7, 0), QPointF(4.8, y));
    }
    p.restore();
}
void draw_shift_legend(QPainter& p, const QRectF& area, const QString& text, const QColor& ink,
                       const QColor& ground, int pixels, bool bold, int align, bool shaded) {
    if (text == QStringLiteral("A-LOCK"))
        draw_lock_legend(p, area, ink, pixels);
    else if (text == QStringLiteral("☼ LIGHT"))
        draw_light_legend(p, area, ink, ground, pixels, shaded);
    else if (text == QStringLiteral("■□/□"))
        draw_fraction_template(p, area, ink, true);
    else if (text == QStringLiteral("a b/c↔d/c") || text == QStringLiteral("a↔d/c"))
        draw_fraction_conversion(p, area, ink, false);
    else if (text == QStringLiteral("a+b/c↔d/c"))
        draw_fraction_conversion(p, area, ink, true);
    else
        text_at(p, area, text, ink, pixels, align, bold);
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
          refined_(refined), housing_(housing), image_(image), labels_(labels), family_(family),
          logical_bounds_(key.bounds), rocker_cap_(key.cap_path), artwork_key_(key.artwork_key) {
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

    bool is_rocker() const {
        return role_ == "replay";
    }
    QPainterPath shade_path() const {
        QPainterPath path;
        if (artwork_key_ || image_) {
            if (rocker_cap_.isEmpty())
                path.addRoundedRect(key_rect(), key_rect().height() * .14,
                                    key_rect().height() * .14);
            else
                path = local_rocker_cap();
        } else if (role_ == "replay" && !rocker_cap_.isEmpty()) {
            path = local_rocker_cap();
        } else
            path = cap_shape(QRectF(key_rect()).adjusted(1, 1, -1, -2));
        return key_transform().map(path).translated(pos());
    }
    void update_input_region() {
        if (role_ != QStringLiteral("replay") || rocker_cap_.isEmpty())
            return;
        const auto polygon = key_transform().map(local_rocker_cap()).toFillPolygon().toPolygon();
        setMask(QRegion(polygon));
    }
    void set_rotation(int degrees) {
        rotation_ = degrees;
        update();
    }

  protected:
    bool hitButton(const QPoint& pos) const override {
        if (!rocker_cap_.isEmpty()) {
            const auto shape = artwork_key_ || role_ == QStringLiteral("replay")
                                   ? local_rocker_cap()
                                   : mapped_cap(QRectF(key_rect()).adjusted(1, 1, -1, -2));
            return shape.contains(key_transform().inverted().map(QPointF(pos)));
        }
        return QPushButton::hitButton(pos);
    }
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        painter.setTransform(key_transform());
        if (artwork_key_) {
            // The parent artwork supplies the shape and print; only input feedback is live.
            if (isDown() || underMouse()) {
                painter.setRenderHint(QPainter::Antialiasing);
                painter.setPen(Qt::NoPen);
                painter.setBrush(isDown() ? QColor(0, 0, 0, 60) : QColor(255, 255, 255, 40));
                if (rocker_cap_.isEmpty())
                    painter.drawRect(key_rect());
                else
                    painter.drawPath(local_rocker_cap());
            }
            return;
        }
        if (image_) {
            if (isDown() || underMouse()) {
                painter.fillRect(key_rect(),
                                 isDown() ? QColor(0, 0, 0, 60) : QColor(255, 255, 255, 40));
            }
            if (labels_) {
                auto font = printed_font(false, false, false);
                if (!family_.isEmpty())
                    font.setFamily(family_);
                font.setPixelSize(std::max(6, key_rect().height() / 2));
                while (font.pixelSize() > 5 &&
                       QFontMetrics(font).horizontalAdvance(text()) > key_rect().width())
                    font.setPixelSize(font.pixelSize() - 1);
                painter.setFont(font);
                painter.setPen(ink_);
                painter.drawText(key_rect(), Qt::AlignCenter, text());
            }
            return;
        }
        auto key_font = painter.font();
        key_font.setFamily(QStringLiteral("Arial"));
        key_font.setStyleHint(QFont::SansSerif);
        key_font.setWeight(QFont::Medium);
        painter.setFont(key_font);
        painter.setRenderHint(QPainter::Antialiasing);
        const QRectF key_area = QRectF(key_rect()).adjusted(1, 1, -1, -2);
        if (role_ == QStringLiteral("replay")) {
            if (isDown() || underMouse()) {
                painter.setPen(Qt::NoPen);
                painter.setBrush(isDown() ? QColor(0, 0, 0, 45) : QColor(255, 255, 255, 55));
                if (rocker_cap_.isEmpty())
                    painter.drawRoundedRect(key_area, 5, 5);
                else
                    painter.drawPath(local_rocker_cap());
            }
            const int arrow_size =
                !rocker_cap_.isEmpty()
                    ? std::max(6, std::min(key_rect().width(), key_rect().height()) * 37 / 100)
                : refined_ ? std::max(6, key_rect().height() / 3)
                           : std::max(8, key_rect().height() / 2);
            // Draw the direction glyph directly. The four-way pad must not
            // depend on font support for Unicode triangles.
            const auto c = rocker_cap_.isEmpty() ? key_area.center()
                                                 : local_rocker_cap().boundingRect().center();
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
            return;
        }
        const bool upright = housing_ != HousingStyle::gii;
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(0, 0, 0, 95));
        painter.drawPath(cap_shape(key_area.translated(0, 1)));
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
        painter.drawPath(cap_shape(surface));
        const qreal inset = surface.width() * 0.18;
        painter.setPen(QPen(QColor(255, 255, 255, refined_ ? 80 : 100), 0.7));
        painter.drawLine(surface.topLeft() + QPointF(inset, 1),
                         surface.topRight() + QPointF(-inset, 1));
        const bool large = role_ == QStringLiteral("number");
        const int percent = large ? (text().size() == 1 ? 66 : 54) : (refined_ ? 51 : 55);
        const auto area = surface.adjusted(2, 0, -2, 0);
        if (housing_ == HousingStyle::slim && text() == QStringLiteral("LIGHT")) {
            const auto side = surface.height() * 0.68;
            draw_sun(painter,
                     QRectF(surface.center() - QPointF(side / 2, side / 2), QSizeF(side, side)),
                     ink_);
        } else if (text() == QStringLiteral("□/□")) {
            draw_fraction_template(painter,
                                   QRectF(area.center().x() - area.height() * 0.3,
                                          area.y() + area.height() * 0.15, area.height() * 0.6,
                                          area.height() * 0.70),
                                   ink_, false);
        } else if (text() == QStringLiteral("ab/c") || text() == QStringLiteral("a+b/c")) {
            const std::array runs{PrintRun{QStringLiteral("a"), 1.0, true},
                                  PrintRun{text().contains(QLatin1Char('+'))
                                               ? QStringLiteral("+b/c")
                                               : QStringLiteral("b/c"),
                                           0.72, true}};
            print_runs(painter, area, ink_, std::max(7, key_rect().height() * 63 / 100), runs);
        } else if (text() == QStringLiteral("AC/ON")) {
            const std::array runs{PrintRun{QStringLiteral("AC"), 1.0},
                                  PrintRun{QStringLiteral("/ON"), 0.62, true, false, true}};
            print_runs(painter, area, ink_, std::max(7, key_rect().height() * 67 / 100), runs);
        } else if (role_ == QStringLiteral("soft")) {
            // Printed F numbers sit above the centre of the tapered cap;
            // low-profile rectangular Slim/oval classic caps stay centred.
            const bool tapered = housing_ == HousingStyle::compact || housing_ == HousingStyle::gii;
            const auto print_area = tapered ? area.adjusted(0, 0, 0, -area.height() * 0.15) : area;
            text_at(painter, print_area, text(), ink_,
                    std::max(7, key_rect().height() * (tapered ? 41 : 53) / 100), Qt::AlignCenter,
                    true);
        } else {
            text_at(painter, area, text(), ink_, std::max(7, key_rect().height() * percent / 100),
                    Qt::AlignCenter, !large);
        }
    }

  private:
    QColor fill_, ink_;
    QString role_;
    bool refined_;
    HousingStyle housing_;
    bool image_, labels_;
    QString family_;
    QRect logical_bounds_;
    QPainterPath rocker_cap_;
    bool artwork_key_;
    int rotation_ = 0;
    QPainterPath cap_shape(const QRectF& area) const {
        if (!rocker_cap_.isEmpty())
            return mapped_cap(area);
        const bool soft = role_ == QStringLiteral("soft");
        const qreal soft_slant = soft && housing_ == HousingStyle::compact && text().size() == 2
                                     ? (3.5 - text().at(1).digitValue()) / 2.5
                                     : 0;
        return key_shape(area, soft, refined_, housing_, soft_slant);
    }
    QRect key_rect() const {
        return QRect(QPoint(), rotation_ % 180 ? QSize(height(), width()) : size());
    }
    QTransform key_transform() const {
        QTransform transform;
        transform.translate(width() / 2.0, height() / 2.0);
        transform.rotate(rotation_);
        const auto logical = key_rect().size();
        transform.translate(-logical.width() / 2.0, -logical.height() / 2.0);
        return transform;
    }
    QPainterPath mapped_cap(const QRectF& area) const {
        QTransform mapping;
        mapping.translate(area.x(), area.y());
        mapping.scale(area.width() / logical_bounds_.width(),
                      area.height() / logical_bounds_.height());
        mapping.translate(-logical_bounds_.x(), -logical_bounds_.y());
        return mapping.map(rocker_cap_);
    }
    QPainterPath local_rocker_cap() const {
        return mapped_cap(QRectF(key_rect()));
    }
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
    const QColor print = skin.case_ink.isValid()        ? skin.case_ink
                         : skin.shell.lightness() < 135 ? QColor(245, 245, 240)
                                                        : QColor(42, 44, 45);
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
    draw_display_marking(painter, QRectF(65, 220, 190, 18), skin.display_marking, skin.panel_ink,
                         9);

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
QPainterPath entry_display_cap() {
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
    const auto outline = entry_outline();
    const auto face = s.face_outline.isEmpty() ? entry_face() : s.face_outline;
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
    paint_satin(p, entry_display_cap(), s.hood, s.hood.darker(135));
    const auto glass = QRectF(s.display_bounds);
    draw_upright_glass(p, s, glass.adjusted(-10, -12, 10, 11), false);
    const auto ink = s.case_ink.isValid() ? s.case_ink : case_print(s.hood);
    text_at(p, QRectF(151, s.exam_top ? 25 : 27, 123, 18), s.model, ink, 14,
            Qt::AlignRight | Qt::AlignVCenter, true, true, true);
    if (s.exam_top)
        text_at(p, QRectF(164, 43, 110, 9), s.display_marking, ink, 8,
                Qt::AlignRight | Qt::AlignVCenter, true);
    else
        draw_display_marking(p, QRectF(55, 209, 210, 18), s.display_marking, ink, 10);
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
    const auto ink = s.case_ink.isValid() ? s.case_ink : case_print(s.hood);
    text_at(p, QRectF(156, 20, 133, 19), s.model, ink, 14, Qt::AlignRight | Qt::AlignVCenter, true,
            true, true);
    draw_display_marking(p, QRectF(30, 226, 266, 20), s.display_marking, ink, 11);
    draw_round_replay(p, s);
}
void draw_slim_rocker(QPainter& p, const SkinDefinition& s, bool shaded) {
    const QRectF pad(s.replay_bounds);
    p.save();
    p.translate(pad.topLeft());
    // The real part has a silver moulded well and four raised, separated
    // keys. The fixed REPLAY bridge is the exposed well, not a fifth cap.
    const QRectF rim(-1, -1, 118, 74);
    QLinearGradient surround(rim.topLeft(), rim.bottomLeft());
    surround.setColorAt(0, s.shell.darker(132));
    surround.setColorAt(0.13, s.shell.lighter(125));
    surround.setColorAt(0.6, s.shell.lighter(104));
    surround.setColorAt(1, s.shell.darker(140));
    p.setBrush(surround);
    p.setPen(QPen(s.shell.darker(148), 0.6));
    p.drawEllipse(rim);
    QLinearGradient well(0, 0, 0, 72);
    well.setColorAt(0, s.shell.darker(107));
    well.setColorAt(0.44, s.shell.lighter(112));
    well.setColorAt(0.65, s.shell.lighter(120));
    well.setColorAt(1, s.shell.darker(113));
    p.setBrush(well);
    p.setPen(QPen(s.shell.darker(123), 0.7));
    p.drawEllipse(QRectF(2, 2, 112, 68));
    for (const auto* key : {"UP", "DOWN", "LEFT", "RIGHT"}) {
        QPainterPath cap;
        for (const auto& group : s.groups)
            for (const auto& item : group.keys)
                if (item.key == QString::fromLatin1(key))
                    cap = item.cap_path.translated(-pad.x(), -pad.y());
        if (cap.isEmpty())
            continue;
        p.setPen(Qt::NoPen);
        p.setBrush(s.replay.darker(185));
        p.drawPath(cap.translated(0, 1.6));
        const auto bounds = cap.boundingRect();
        QLinearGradient face(bounds.topLeft(), bounds.bottomLeft());
        face.setColorAt(0, s.replay.lighter(123));
        face.setColorAt(0.15, s.replay.lighter(107));
        face.setColorAt(0.8, s.replay);
        face.setColorAt(1, s.replay.darker(125));
        p.setBrush(face);
        p.setPen(QPen(s.replay.darker(139), 0.65));
        p.drawPath(cap);
        p.save();
        p.setClipPath(cap);
        p.setPen(QPen(s.replay.lighter(140), 1.0));
        p.setBrush(Qt::NoBrush);
        p.drawPath(cap.translated(0, 1.0));
        p.restore();
    }
    text_at(p, QRectF(32, 29, 52, 14), QStringLiteral("REPLAY"),
            printed_ink(QColor(73, 71, 76), shaded), 8, Qt::AlignCenter, true);
    p.restore();
}
void draw_slim_housing(QPainter& p, const SkinDefinition& s, bool shaded) {
    // The lid and keyboard are distinct satin silver mouldings, with a
    // visible violet base lip and a narrow cylindrical joint between them.
    QPainterPath base;
    base.addRoundedRect(QRectF(2, 227, 396, 274), 14, 14);
    paint_satin(p, base, s.side_rail, s.edge);
    QPainterPath tray;
    tray.addRoundedRect(QRectF(8, 248, 384, 242), 10, 10);
    paint_moulding(p, tray, s.shell, s.shell.darker(128), true);
    QPainterPath lid;
    lid.addRoundedRect(QRectF(3, 3, 394, 227), 13, 13);
    paint_moulding(p, lid, s.hood, s.edge, true);
    QPainterPath inset;
    inset.addRoundedRect(QRectF(13, 11, 374, 208), 7, 7);
    paint_moulding(p, inset, s.hood.lighter(103), s.hood.darker(128), true);
    p.setPen(QPen(s.hood.darker(175), 0.6));
    p.setBrush(s.hood.darker(130));
    p.drawRoundedRect(QRectF(7, 22, 6, 17), 3, 3);
    p.drawRoundedRect(QRectF(387, 22, 6, 17), 3, 3);
    draw_upright_glass(p, s, QRectF(s.display_bounds).adjusted(-6, -6, 6, 6), false);
    const auto ink = s.case_ink.isValid() ? s.case_ink : case_print(s.hood);
    text_at(p, QRectF(194, 19, 175, 16), s.display_marking, ink, 12,
            Qt::AlignRight | Qt::AlignVCenter, true, true);
    p.setBrush(s.hood.lighter(104));
    p.setPen(QPen(s.hood.darker(143), 0.7));
    p.drawRoundedRect(QRectF(149, 188, 102, 16), 3, 3);
    text_at(p, QRectF(153, 188, 94, 16), s.model, ink, 11, Qt::AlignCenter, false, true, true);
    // Narrow centre barrel, separated from the two wider hinge shoulders.
    p.setPen(Qt::NoPen);
    p.setBrush(s.side_rail.darker(170));
    p.drawRoundedRect(QRectF(31, 222, 338, 22), 3, 3);
    const QRectF barrel(42, 229, 316, 29);
    for (const auto& part : {QRectF(3, 218, 43, 41), barrel, QRectF(354, 218, 43, 41)}) {
        QLinearGradient gradient(part.topLeft(), part.bottomLeft());
        gradient.setColorAt(0, s.hood.darker(124));
        gradient.setColorAt(0.18, s.hood.lighter(120));
        gradient.setColorAt(0.48, s.hood.lighter(129));
        gradient.setColorAt(0.78, s.hood);
        gradient.setColorAt(1, s.hood.darker(137));
        p.setBrush(gradient);
        p.setPen(QPen(s.hood.darker(141), 0.75));
        p.drawRoundedRect(part, 5, 5);
    }
    draw_slim_rocker(p, s, shaded);
    text_at(p, QRectF(128, 442, 37, 10), QStringLiteral("LIGHT"), printed_ink(ink, shaded), 8,
            Qt::AlignCenter, true);
}

} // namespace

Faceplate::Faceplate(const SkinDefinition& skin, QWidget* parent) : QWidget(parent), skin_(skin) {
    if (!skin_.svg.isEmpty())
        svg_ = std::make_unique<QSvgRenderer>(skin_.svg);
    setObjectName(QStringLiteral("calculator-body"));
    setMinimumSize(minimum_face_size());
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    QString family;
    if (!skin_.font_data.isEmpty()) {
        font_id_ = QFontDatabase::addApplicationFontFromData(skin_.font_data);
        const auto families = QFontDatabase::applicationFontFamilies(font_id_);
        if (!families.isEmpty())
            family = families.front();
    }
    for (const auto& group : skin_.groups)
        for (const auto& source : group.keys) {
            auto key = source;
            // Bound the button by its whole sector. Qt's widget mask routes
            // events through the overlapping bounding boxes at the diagonals.
            if (key.role == QStringLiteral("replay") && skin_.housing != HousingStyle::slim &&
                (key.cap_path.isEmpty() || skin_.generation == SkinGeneration::giii)) {
                QRectF pad(skin_.replay_bounds);
                const auto c = pad.center();
                const bool vertical =
                    key.key == QStringLiteral("UP") || key.key == QStringLiteral("DOWN");
                QTransform turn;
                turn.translate(c.x(), c.y());
                QPainterPath sector;
                if (skin_.generation == SkinGeneration::giii) {
                    // Divide the bevels at their midpoints. Keep the complete
                    // stationary octagon clear, including at noninteger scales.
                    turn.scale(pad.width() / 82, pad.height() / 76);
                    const double edge = vertical ? 31 : 33;
                    const double half = vertical ? 16 : 17;
                    const double inset = vertical ? 17 : 18;
                    const double x = vertical ? 24.5 : 24;
                    const double y = vertical ? 24 : 24.5;
                    const double ix = vertical ? 12.5 : 12;
                    const double iy = vertical ? 12 : 12.5;
                    sector.addPolygon(QPolygonF{{-x, -y},
                                                {-half, -edge},
                                                {half, -edge},
                                                {x, -y},
                                                {ix, -iy},
                                                {7, -inset},
                                                {-7, -inset},
                                                {-ix, -iy}});
                } else if (skin_.profile == QStringLiteral("fx-fd10-pro")) {
                    // The surveying rocker has a 78 x 72 rounded rim and a
                    // separate 40 x 32 fixed centre. Split each corner arc
                    // halfway so adjacent directions have the same seam.
                    turn.scale(pad.width() / 78, pad.height() / 72);
                    const double x = vertical ? 39 : 36;
                    const double y = vertical ? 36 : 39;
                    const double ix = vertical ? 20 : 16;
                    const double iy = vertical ? 16 : 20;
                    const QRectF outer(-x, -y, 44, 44);
                    sector.arcMoveTo(outer, 135);
                    sector.arcTo(outer, 135, -45);
                    sector.arcTo(QRectF(x - 44, -y, 44, 44), 90, -45);
                    sector.arcTo(QRectF(ix - 18, -iy, 18, 18), 45, 45);
                    sector.arcTo(QRectF(-ix, -iy, 18, 18), 90, 45);
                } else {
                    // Both generations of round REPLAY pads include the rim.
                    turn.scale(pad.width() / 2, pad.height() / 2);
                    const QRectF rim(-1, -1, 2, 2);
                    sector.arcMoveTo(rim, 135);
                    sector.arcTo(rim, 135, -90);
                    sector.arcTo(QRectF(-0.2, -0.2, 0.4, 0.4), 45, 90);
                }
                sector.closeSubpath();
                turn.rotate(key.key == QStringLiteral("UP")      ? 0
                            : key.key == QStringLiteral("RIGHT") ? 90
                            : key.key == QStringLiteral("DOWN")  ? 180
                                                                 : 270);
                key.cap_path = turn.map(sector);
                key.bounds = key.cap_path.boundingRect().toAlignedRect();
            }
            buttons_.emplace_back(new FaceKey(key, skin_.refined, skin_.housing, this,
                                              !skin_.background.isNull(), skin_.image_labels,
                                              family),
                                  key.bounds);
        }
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
    setMinimumSize(minimum_face_size());
    updateGeometry();
    position_children();
    update();
}

void Faceplate::set_rotation(int degrees) {
    if (rotation_ == degrees)
        return;
    rotation_ = degrees;
    for (const auto& [button, bounds] : buttons_) {
        (void)bounds;
        static_cast<FaceKey*>(button)->set_rotation(degrees);
    }
    setMinimumSize(minimum_face_size());
    updateGeometry();
    position_children();
    update();
}

QSize Faceplate::minimum_face_size() const {
    QSize result;
    if (skin_.housing == HousingStyle::custom) {
        QSize content(skin_.canvas.width(),
                      skin_.canvas.height() - (keypad_only_ ? skin_.keypad_top : 0));
        content.scale(QSize(304, keypad_only_ ? 334 : 494), Qt::KeepAspectRatio);
        result = content + QSize(16, 16);
    } else {
        result = skin_.housing == HousingStyle::slim
                     ? (keypad_only_ ? QSize(320, 220) : QSize(320, 450))
                     : (keypad_only_ ? QSize(248, 334) : QSize(248, 510));
    }
    // The minimum protects the physical pixel budget of the LCD and key
    // legends. Applying that floor in logical pixels on a scaled desktop
    // would force scroll bars even when the entire face fits.
    if (keypad_only_ || skin_.display_active_bounds.isValid())
        result /= std::max(qreal(1), devicePixelRatioF());
    return rotation_ % 180 ? result.transposed() : result;
}
bool Faceplate::event(QEvent* event) {
    const bool changed = event->type() == QEvent::ScreenChangeInternal
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
                         || event->type() == QEvent::DevicePixelRatioChange
#endif
        ;
    const bool handled = QWidget::event(event);
    if (changed)
        setMinimumSize(minimum_face_size());
    return handled;
}
QSize Faceplate::sizeHint() const {
    const QSize result(skin_.canvas.width() + 16,
                       skin_.canvas.height() + 16 - (keypad_only_ ? skin_.keypad_top : 0));
    return rotation_ % 180 ? result.transposed() : result;
}

QTransform Faceplate::drawing_transform() const {
    const QRectF crop(0, keypad_only_ ? skin_.keypad_top : 0, skin_.canvas.width(),
                      skin_.canvas.height() - (keypad_only_ ? skin_.keypad_top : 0));
    const QSizeF oriented = rotation_ % 180 ? crop.size().transposed() : crop.size();
    const qreal scale = std::max(qreal(0.01), std::min(qreal(width() - 16) / oriented.width(),
                                                       qreal(height() - 16) / oriented.height()));
    QTransform transform;
    transform.translate(width() / 2.0, height() / 2.0);
    transform.rotate(rotation_);
    transform.scale(scale, scale);
    transform.translate(-crop.center().x(), -crop.center().y());
    return transform;
}

void Faceplate::position_children() {
    const auto transform = drawing_transform();
    const auto place = [&](QWidget* widget, const QRect& bounds) {
        const QRectF mapped = transform.mapRect(QRectF(bounds));
        widget->setGeometry(qRound(mapped.x()), qRound(mapped.y()), qRound(mapped.width()),
                            qRound(mapped.height()));
    };
    if (lcd_)
        place(lcd_, skin_.display_bounds);
    for (const auto& [button, bounds] : buttons_) {
        place(button, bounds);
        static_cast<FaceKey*>(button)->update_input_region();
    }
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
    paint_body(painter);
}
QPainterPath Faceplate::key_outline(const QPushButton* button) const {
    const auto* cap = dynamic_cast<const FaceKey*>(button);
    if (!cap || cap->parentWidget() != this)
        return {};
    return cap->shade_path().translated(-cap->pos());
}
QPainterPath Faceplate::keypad_caps() const {
    QPainterPath path;
    path.setFillRule(Qt::WindingFill);
    QPainterPath pad;
    for (const auto& key : buttons_) {
        auto* cap = static_cast<FaceKey*>(key.first);
        if (!cap->isHidden())
            (cap->is_rocker() ? pad : path).addPath(cap->shade_path());
    }
    // The REPLAY disc has a stationary center. Shade it with the four
    // moving sectors, without seams or the dead zone of the hit mask.
    if (!pad.isEmpty()) {
        const auto rect = pad.boundingRect();
        if (skin_.housing != HousingStyle::slim) {
            QPainterPath center;
            center.addEllipse(rect.center(), rect.width() * .31, rect.height() * .31);
            pad = pad.united(center);
        }
        path.addPath(pad);
    }
    return path;
}
void Faceplate::shade_legends(bool enabled) {
    if (shaded_ == enabled)
        return;
    shaded_ = enabled;
    svg_cache_ = {};
    update();
}
namespace {
void shade_svg_print(QPainter& painter, const SkinDefinition& skin, QSize size) {
    // Repaint the artwork with only the print inks changed. This preserves the
    // actual SVG outlines, counters and anti-aliasing, including fractions.
    auto svg = skin.svg;
    QSet<QByteArray> done;
    QList<QColor> inks{skin.shift_ink, skin.alpha_ink, skin.lower_shift_ink, skin.lower_alpha_ink,
                       QColor(91, 191, 181)};
    if (skin.housing == HousingStyle::slim)
        inks.append({QColor(39, 42, 47), QColor(73, 71, 76)});
    for (const auto& ink : std::as_const(inks)) {
        const auto color = ink.name().toLatin1();
        if (done.contains(color))
            continue;
        done.insert(color);
        const auto toned = printed_ink(ink, true).name().toLatin1();
        for (const auto* attr : {"fill=", "stroke="}) {
            const auto prefix = QByteArray(attr) + '"';
            svg.replace(prefix + color + '"', prefix + toned + '"');
            svg.replace(prefix + color.toUpper() + '"', prefix + toned + '"');
        }
    }
    QSvgRenderer shaded(svg);
    if (!shaded.isValid())
        return;
    // Limit the substituted palette to legends. Some skins reuse these
    // colours for keycaps or the model name.
    QPainterPath bands;
    bands.setFillRule(Qt::WindingFill);
    if (skin.housing == HousingStyle::slim)
        bands.addRect(QRectF(32, 29, 52, 14).translated(skin.replay_bounds.topLeft()));
    for (const auto& group : skin.groups)
        for (const auto& key : group.keys) {
            if (key.shift_legend.isEmpty() && key.alpha_legend.isEmpty() && key.legend.isEmpty() &&
                key.key != "LIGHT" && key.role != "soft")
                continue;
            auto rect = key.bounds;
            if (key.role == "soft")
                bands.addRect(QRectF(rect.x() - 6, rect.y() - 20, rect.width() + 12, 20));
            else
                bands.addRect(QRectF(rect.x() - 2, rect.y() - 15, rect.width() + 4, 15));
        }
    // Never draw the housing twice onto an antialiased clip edge.
    // Both rasters start transparent so untouched pixels are identical.
    QPixmap changed(size);
    changed.fill(Qt::transparent);
    QPainter other(&changed);
    other.setRenderHint(QPainter::Antialiasing);
    shaded.render(&other, QRectF(QPointF(), QSizeF(size)));
    other.end();
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, false);
    painter.setCompositionMode(QPainter::CompositionMode_Source);
    painter.setClipPath(QTransform::fromScale(qreal(size.width()) / skin.canvas.width(),
                                              qreal(size.height()) / skin.canvas.height())
                            .map(bands));
    painter.drawPixmap(0, 0, changed);
    painter.restore();
}

} // namespace
void Faceplate::paint_body(QPainter& painter) {
    painter.setRenderHint(QPainter::Antialiasing);
    const auto transform = drawing_transform();
    painter.setWorldTransform(transform, true);
    if (keypad_only_)
        painter.setClipRect(QRectF(0, skin_.keypad_top, skin_.canvas.width(),
                                   skin_.canvas.height() - skin_.keypad_top));
    if (!skin_.background.isNull()) {
        painter.drawImage(QPoint(0, 0), skin_.background);
        return;
    }
    if (svg_) {
        const qreal scale = std::hypot(transform.m11(), transform.m12());
        const QSize pixel_size = (QSizeF(skin_.canvas) * scale * devicePixelRatioF()).toSize();
        const QSize bounded_size = pixel_size.boundedTo(QSize(4096, 4096)).expandedTo(QSize(1, 1));
        if (svg_cache_.isNull() || svg_cache_size_ != bounded_size) {
            svg_cache_ = QPixmap(bounded_size);
            svg_cache_.fill(Qt::transparent);
            QPainter cached(&svg_cache_);
            cached.setRenderHint(QPainter::Antialiasing);
            svg_->render(&cached, QRectF(QPointF(0, 0), QSizeF(bounded_size)));
            if (shaded_)
                shade_svg_print(cached, skin_, bounded_size);
            svg_cache_size_ = bounded_size;
        }
        painter.drawPixmap(QRectF(QPointF(0, 0), QSizeF(skin_.canvas)), svg_cache_,
                           QRectF(QPointF(0, 0), QSizeF(svg_cache_size_)));
        // The SVG contains the unlit lens. Overlay the guest-driven lamp only
        // while illuminated; do not encode its state in the static artwork.
        if (skin_.exam && exam_led_level_ && !keypad_only_) {
            const QRectF lens(skin_.exam_led_bounds);
            const int level = int(std::min(exam_led_level_, 3u));
            painter.setPen(Qt::NoPen);
            painter.setBrush(QColor(255, 40, 28, 55 + level * 35));
            painter.drawRoundedRect(lens.adjusted(-2, -1, 2, 1), 3, 3);
            painter.setPen(QPen(skin_.exam_led_edge, 0.5));
            painter.setBrush(QColor(180 + level * 25, 20 + level * 12, 16));
            painter.drawRoundedRect(lens, 1.5, 1.5);
        }
        return;
    }
    if (skin_.housing == HousingStyle::compact) {
        draw_entry_housing(painter, skin_);
    } else if (skin_.housing == HousingStyle::classic) {
        draw_classic_housing(painter, skin_);
    } else if (skin_.housing == HousingStyle::slim) {
        draw_slim_housing(painter, skin_, shaded_);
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
        draw_display_marking(painter, QRectF(30, 218, 260, 18), skin_.display_marking,
                             skin_.panel_ink, 10);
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
            const QColor shift =
                printed_ink(upper ? skin_.shift_ink : skin_.lower_shift_ink, shaded_);
            const QColor alpha =
                printed_ink(upper ? skin_.alpha_ink : skin_.lower_alpha_ink, shaded_);
            const bool slim = skin_.housing == HousingStyle::slim;
            const int legend_pixels =
                skin_.housing == HousingStyle::gii ? (skin_.refined ? 8 : 10) : (slim ? 7 : 9);
            const bool bold = true;
            const QRectF label(bounds.x(), bounds.y() - (slim ? 9 : 12), bounds.width(),
                               slim ? 8 : 11);
            if (!key.shift_legend.isEmpty() && !key.alpha_legend.isEmpty()) {
                const qreal alpha_width = key.alpha_legend.size() > 1 ? 20 : 9;
                const auto shift_area = label.adjusted(0, 0, -alpha_width - 1, 0);
                draw_shift_legend(painter, shift_area, key.shift_legend, shift,
                                  upper && skin_.housing == HousingStyle::gii ? skin_.panel
                                                                              : skin_.shell,
                                  legend_pixels, bold, Qt::AlignLeft | Qt::AlignVCenter, shaded_);
                text_at(painter, label.adjusted(label.width() - alpha_width, 0, 0, 0),
                        key.alpha_legend, alpha, legend_pixels, Qt::AlignRight | Qt::AlignVCenter,
                        bold);
            } else if (!key.shift_legend.isEmpty()) {
                draw_shift_legend(painter, label, key.shift_legend, shift,
                                  upper && skin_.housing == HousingStyle::gii ? skin_.panel
                                                                              : skin_.shell,
                                  legend_pixels, bold, Qt::AlignCenter, shaded_);
            } else if (!key.alpha_legend.isEmpty()) {
                text_at(painter, label, key.alpha_legend, alpha, legend_pixels,
                        Qt::AlignRight | Qt::AlignVCenter, bold);
            }
        }
    }
}
} // namespace emu98::desktop
