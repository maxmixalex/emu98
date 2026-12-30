#pragma once
#include "skin.hpp"

#include <QWidget>
#include <QPixmap>

#include <memory>
#include <utility>
#include <vector>

class QPushButton;
class QPaintEvent;
class QResizeEvent;
class QSvgRenderer;

namespace emu98::desktop {
inline const QColor overlay_shade{0, 0, 0, 171};
// This widget owns the original vector housing and real, accessible Qt buttons.
// Only the presentation is scaled; the LCD's source remains 128 x 64 pixels.
class Faceplate final : public QWidget {
  public:
    explicit Faceplate(const SkinDefinition& skin, QWidget* parent = nullptr);
    ~Faceplate() override;
    void attach_lcd(QWidget* lcd);
    const SkinDefinition& definition() const {
        return skin_;
    }
    void set_keypad_only(bool enabled);
    QPainterPath keypad_caps() const;
    QPainterPath key_outline(const QPushButton* key) const;
    void shade_legends(bool enabled);
    void set_rotation(int degrees);
    void set_exam_led(unsigned level);
    QSize sizeHint() const override;

  protected:
    bool event(QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

  private:
    SkinDefinition skin_;
    std::unique_ptr<QSvgRenderer> svg_;
    QPixmap svg_cache_;
    QSize svg_cache_size_;
    QWidget* lcd_ = nullptr;
    bool keypad_only_ = false;
    bool shaded_ = false;
    int rotation_ = 0;
    unsigned exam_led_level_ = 0;
    int font_id_ = -1;
    std::vector<std::pair<QPushButton*, QRect>> buttons_;
    QSize minimum_face_size() const;
    QTransform drawing_transform() const;
    void position_children();
    void paint_body(QPainter& painter);
};
} // namespace emu98::desktop
