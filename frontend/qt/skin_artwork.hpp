#pragma once
#include <QBrush>
#include <QPainterPath>
#include <QPen>
#include <QRectF>
#include <QString>
#include <QTransform>

#include <cstdint>
#include <memory>
#include <vector>

namespace emu98::desktop {
struct PrintRun {
    QString text;
    qreal relative_size;
    bool bold = false;
    bool italic = false;
    bool top = false;
};
// A small, non-executable drawing language for the faceplate behind live keys.
// Parse once at skin load, never parse or access files in paintEvent.
enum class ArtworkOp : std::uint8_t {
    save,
    restore,
    transform,
    clip,
    pen,
    brush,
    path,
    rect,
    rounded_rect,
    ellipse,
    line,
    fill,
    text,
    runs,
    lamp
};
struct ArtworkCommand {
    ArtworkOp op{};
    QRectF rect;
    QPainterPath path;
    QTransform transform;
    QPen pen;
    QBrush brush;
    QColor ink;
    QString text;
    std::vector<PrintRun> runs;
    qreal radius_x = 0, radius_y = 0;
    int pixels = 0, alignment = 0;
    bool bold = false, italic = false, serif = false;
};
struct SkinArtwork {
    bool has_lamp = false;
    std::vector<ArtworkCommand> commands;
};
std::shared_ptr<const SkinArtwork> parse_skin_artwork(const QByteArray& bytes);
} // namespace emu98::desktop
