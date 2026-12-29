#pragma once
#include <QImage>
#include <QPainter>
#include <QSettings>
#include <algorithm>
#include <cstdint>

namespace emu98::desktop::pixels {
enum class Filter : std::uint8_t { area, nearest, linear, sharp };
inline Filter& filter() {
    static auto mode = Filter(
        std::clamp(QSettings().value("display/pixelScaling", int(Filter::nearest)).toInt(), 0, 3));
    return mode;
}

// Compute coverage at the destination pixel boundary. Keep integer interiors
// flat, including at fractional desktop DPI. All input channels are premultiplied.
inline QImage coverage(const QImage& src, QSize size, bool sharp = false) {
    const int w = size.width(), h = size.height();
    const int sw = src.width(), sh = src.height();
    if (src.isNull() || size.isEmpty())
        return {};
    if (w % sw == 0 && h % sh == 0)
        return src.scaled(size, Qt::IgnoreAspectRatio, Qt::FastTransformation);
    QImage result(size, QImage::Format_ARGB32_Premultiplied);
    if (result.isNull())
        return {};
    // Use integer overlap lengths in a common grid so a column never
    // disappears and the last row/column carry exactly the same weight.
    // Narrow the transition to one third of a destination pixel. Complementary
    // weights still sum to one, including at the last pixel of a rotated LCD.
    const auto weight = [sharp](int span, int full, int target) {
        return sharp && target > full ? std::clamp(3 * span - full, 0, full) : span;
    };
    const int total = sw * sh;
    for (int y = 0; y < h; ++y) {
        auto* dest = reinterpret_cast<QRgb*>(result.scanLine(y));
        const int top = y * sh, bottom = top + sh;
        for (int x = 0; x < w; ++x) {
            const int left = x * sw, right = left + sw;
            int r = total / 2, g = r, b = r, a = r;
            for (int j = top / h; j * h < bottom; ++j) {
                const auto* row = reinterpret_cast<const QRgb*>(src.constScanLine(j));
                const int dy = std::min(bottom, (j + 1) * h) - std::max(top, j * h);
                for (int i = left / w; i * w < right; ++i) {
                    const int contribution =
                        weight(dy, sh, h) *
                        weight(std::min(right, (i + 1) * w) - std::max(left, i * w), sw, w);
                    const auto value = row[i];
                    r += qRed(value) * contribution;
                    g += qGreen(value) * contribution;
                    b += qBlue(value) * contribution;
                    a += qAlpha(value) * contribution;
                }
            }
            dest[x] = qRgba(r / total, g / total, b / total, a / total);
        }
    }
    return result;
}
struct Cache {
    QImage bitmap;
    qint64 source = 0;
    Filter mode = Filter::nearest;
};

// LCD widgets rotate in quarter turns. Align both ends in physical pixels
// before sampling so a high-DPI paint engine cannot resample a second time.
inline void draw(QPainter& painter, QRectF target, const QImage& src, Cache* cache = nullptr) {
    if (src.isNull() || target.isEmpty())
        return;
    const auto matrix = painter.deviceTransform();
    const auto mapped = matrix.mapRect(target);
    const bool sideways = qAbs(matrix.m12()) > qAbs(matrix.m11());
    auto size = mapped.size().toSize().expandedTo(QSize(1, 1));
    if (sideways)
        size.transpose();
    const auto physical = sideways ? size.transposed() : size;
    const auto aligned =
        (mapped.center() - QPointF(physical.width() / 2., physical.height() / 2.)).toPoint();
    target = matrix.inverted().mapRect(QRectF(aligned, physical));
    painter.save();
    painter.setRenderHint(QPainter::SmoothPixmapTransform, filter() == Filter::linear);
    if ((filter() == Filter::area || filter() == Filter::sharp) &&
        (size.width() % src.width() || size.height() % src.height())) {
        Cache local;
        auto& state = cache ? *cache : local;
        if (state.source != src.cacheKey() || state.bitmap.size() != size ||
            state.mode != filter()) {
            state.mode = filter();
            state.bitmap = coverage(src, size, state.mode == Filter::sharp);
            state.source = src.cacheKey();
        }
        painter.drawImage(target, state.bitmap);
    } else {
        painter.drawImage(target, src);
    }
    painter.restore();
}
} // namespace emu98::desktop::pixels
