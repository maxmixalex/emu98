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
    painter.setFont(font);
    painter.setPen(ink);
    painter.drawText(area, alignment, text);
    painter.restore();
}

QPainterPath key_shape(const QRectF& area, bool soft, bool refined) {
    QPainterPath path;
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
    explicit FaceKey(const SkinKey& key, bool refined, QWidget* parent, bool image = false,
                     bool labels = false, const QString& family = {})
        : QPushButton(key.label, parent), fill_(key.fill), ink_(key.ink), role_(key.role),
          refined_(refined), image_(image), labels_(labels), family_(family) {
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
            const int arrow_size = refined_ ? std::max(6, height() / 3) : std::max(8, height() / 2);
            text_at(painter, key_area, text(), ink_, arrow_size, Qt::AlignCenter, !refined_);
            return;
        }
        const bool soft = role_ == QStringLiteral("soft");
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(0, 0, 0, 95));
        painter.drawPath(key_shape(key_area.translated(0, 1), soft, refined_));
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
        painter.drawPath(key_shape(surface, soft, refined_));
        const qreal inset = surface.width() * 0.18;
        painter.setPen(QPen(QColor(255, 255, 255, refined_ ? 80 : 100), 0.7));
        painter.drawLine(surface.topLeft() + QPointF(inset, 1),
                         surface.topRight() + QPointF(-inset, 1));
        const bool large = role_ == QStringLiteral("number");
        const int percent = refined_ ? (large && text().size() == 1 ? 65 : 46) : (large ? 66 : 51);
        text_at(painter, surface.adjusted(2, 0, -2, 0), text(), ink_,
                std::max(7, height() * percent / 100), Qt::AlignCenter, !large && !refined_);
    }

  private:
    QColor fill_, ink_;
    QString role_;
    bool refined_, image_, labels_;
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
void draw_alternate_housing(QPainter& p, const SkinDefinition& s) {
    const QRectF whole(3, 3, s.canvas.width() - 6, s.canvas.height() - 6);
    const bool slim = s.housing == HousingStyle::slim;
    const bool classic = s.housing == HousingStyle::classic;
    QLinearGradient outer(whole.topLeft(), whole.topRight());
    outer.setColorAt(0, s.side_rail.darker(120));
    outer.setColorAt(0.08, s.side_rail.lighter(125));
    outer.setColorAt(0.5, s.shell);
    outer.setColorAt(0.92, s.side_rail.lighter(125));
    outer.setColorAt(1, s.edge);
    p.setPen(QPen(s.edge, 1));
    p.setBrush(outer);
    p.drawRoundedRect(whole, classic ? 25 : 15, classic ? 25 : 15);
    QLinearGradient front(0, 0, 0, s.canvas.height());
    front.setColorAt(0, s.shell.lighter(109));
    front.setColorAt(0.65, s.shell);
    front.setColorAt(1, s.shell.darker(114));
    p.setBrush(front);
    p.setPen(QPen(s.edge, 0.7));
    p.drawRoundedRect(whole.adjusted(10, 4, -10, -4), classic ? 20 : 10, classic ? 20 : 10);
    const auto print = s.shell.lightness() < 135 ? QColor(245, 245, 240) : QColor(42, 44, 45);
    text_at(p, QRectF(20, 10, s.canvas.width() - 42, 18), s.model, print, slim ? 15 : 12,
            Qt::AlignRight | Qt::AlignVCenter, false, true, true);
    QRectF panel = slim ? QRectF(75, 30, 420, 210)
                        : QRectF(16, 43, s.canvas.width() - 32, classic ? 351 : 310);
    QLinearGradient recess(panel.topLeft(), panel.bottomLeft());
    recess.setColorAt(0, s.panel.darker(135));
    recess.setColorAt(0.18, s.panel);
    recess.setColorAt(1, s.panel.darker(115));
    p.setBrush(recess);
    p.setPen(QPen(s.panel.darker(140), 1));
    p.drawRoundedRect(panel, classic ? 15 : 8, classic ? 15 : 8);
    p.setBrush(QColor(s.lcd_frame));
    p.setPen(QPen(s.panel.darker(165), 1));
    p.drawRoundedRect(QRectF(s.display_bounds).adjusted(-4, -4, 4, 4), 3, 3);
    text_at(p, QRectF(panel.left(), s.display_bounds.bottom() + 8, panel.width(), 12),
            s.display_marking, s.panel_ink, 8, Qt::AlignCenter, false, true);
    if (slim) {
        p.setBrush(s.edge);
        p.setPen(Qt::NoPen);
        p.drawRoundedRect(QRectF(10, 247, s.canvas.width() - 20, 17), 5, 5);
        p.setBrush(s.side_rail.lighter(125));
        p.drawRoundedRect(QRectF(25, 249, s.canvas.width() - 50, 5), 2, 2);
    }
    const QRectF pad(s.replay_bounds);
    QRadialGradient rocker(pad.center(), pad.width() / 2);
    rocker.setColorAt(0, s.replay.darker(112));
    rocker.setColorAt(0.8, s.replay.lighter(115));
    rocker.setColorAt(1, s.replay.darker(120));
    p.setBrush(rocker);
    p.setPen(QPen(s.replay.darker(150), 1));
    p.drawEllipse(pad);
    text_at(p, QRectF(pad.center().x() - 22, pad.center().y() - 6, 44, 12),
            QStringLiteral("REPLAY"), s.replay.lightness() < 135 ? Qt::white : Qt::black, 7,
            Qt::AlignCenter);
}
} // namespace

Faceplate::Faceplate(const SkinDefinition& skin, QWidget* parent) : QWidget(parent), skin_(skin) {
    setObjectName(QStringLiteral("calculator-body"));
    setMinimumSize(skin_.housing == HousingStyle::slim ? QSize(410, 365) : QSize(248, 510));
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
            buttons_.emplace_back(new FaceKey(key, skin_.refined, this, !skin_.background.isNull(),
                                              skin_.image_labels, family),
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
                       ? (enabled ? QSize(410, 190) : QSize(410, 365))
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
    if (skin_.housing != HousingStyle::gii) {
        draw_alternate_housing(painter, skin_);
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
        painter.setPen(QPen(QColor(88, 91, 90), 1));
        painter.setBrush(QColor(93, 112, 89));
        painter.drawEllipse(QRectF(20, 16, 7, 7));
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
            const int legend_pixels = skin_.refined ? 8 : 10;
            const bool bold = !skin_.refined;
            const QRectF label(bounds.x(), bounds.y() - 12, bounds.width(), 11);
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
