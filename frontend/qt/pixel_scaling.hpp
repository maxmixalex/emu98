#pragma once
#include <QImage>
#include <QPainter>
#include <QPixmap>
#include "app_settings.hpp"
#include <algorithm>
#include <vector>
#include <cstdint>

namespace emu98::desktop::pixels {
enum class Filter : std::uint8_t { area, nearest, sharp, smooth, scale2x, scale3x, sharp_bilinear };
inline Filter& filter() {
    // Stored indices 2 and 3 used to be bilinear and sharp respectively.
    static auto mode = [] {
        const int id = AppSettings().value("display/pixelScaling", 3).toInt();
        return id >= 0 && id <= 7 ? Filter(id > 2 ? id - 1 : id) : Filter::sharp;
    }();
    return mode;
}

// Compute coverage at the destination pixel boundary. Keep integer interiors
// flat, including at fractional desktop DPI. All input channels are premultiplied.
inline QImage coverage(const QImage& src, QSize size, bool sharp = false, bool smooth = false) {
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
    const auto weight = [sharp, smooth](int span, int full, int target) {
        if (smooth && target > full) {
            const double t = double(span) / full;
            return qRound(full * t * t * (3.0 - 2.0 * t));
        }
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
// Scale2x and Scale3x reconstruct diagonal corners from the eight
// neighbours. Replicate the outermost pixels at the image boundary.
inline QImage scale_art(const QImage& src, int factor) {
    const int w = src.width(), h = src.height();
    QImage output(w * factor, h * factor, QImage::Format_ARGB32_Premultiplied);
    if (output.isNull())
        return {};
    const auto row = [&](int y) {
        return reinterpret_cast<const QRgb*>(src.constScanLine(std::clamp(y, 0, h - 1)));
    };
    for (int y = 0; y < h; ++y) {
        const auto* top = row(y - 1);
        const auto* mid = row(y);
        const auto* bottom = row(y + 1);
        auto* upper = reinterpret_cast<QRgb*>(output.scanLine(y * factor));
        auto* lower = reinterpret_cast<QRgb*>(output.scanLine(y * factor + factor - 1));
        auto* centre = reinterpret_cast<QRgb*>(output.scanLine(y * factor + 1));
        for (int x = 0; x < w; ++x) {
            const int left = std::max(0, x - 1), right = std::min(x + 1, w - 1);
            const auto n = top[x], e = mid[right], s = bottom[x], wst = mid[left], c = mid[x];
            const bool split = n != s && wst != e;
            const bool nw = split && n == wst, ne = split && n == e;
            const bool sw = split && s == wst, se = split && s == e;
            const int a = x * factor, b = a + factor - 1;
            upper[a] = nw ? n : c;
            upper[b] = ne ? n : c;
            lower[a] = sw ? s : c;
            lower[b] = se ? s : c;
            if (factor == 3) {
                upper[a + 1] = ((nw && c != top[right]) || (ne && c != top[left])) ? n : c;
                lower[a + 1] = ((sw && c != bottom[right]) || (se && c != bottom[left])) ? s : c;
                centre[a] = ((nw && c != bottom[left]) || (sw && c != top[left])) ? wst : c;
                centre[a + 1] = c;
                centre[b] = ((ne && c != bottom[right]) || (se && c != top[right])) ? e : c;
            }
        }
    }
    return output;
}

// Sharp bilinear first expands each texel to an integral block, then samples
// that virtual image bilinearly. Compute the two taps directly: no oversized
// intermediate bitmap and no second interpolation at fractional display DPI.
inline QImage sharp_bilinear(const QImage& src, QSize size) {
    if (src.isNull() || size.isEmpty())
        return {};
    if (size.width() < src.width() || size.height() < src.height())
        return coverage(src, size);
    QImage result(size, QImage::Format_ARGB32_Premultiplied);
    if (result.isNull())
        return {};
    struct Axis {
        int first, last;
        unsigned weight;
    };
    const auto taps = [](int index, int original, int extent) {
        const auto center = (index + 0.5) * original / extent;
        const int right = int(center + 0.5);
        const auto fraction = 0.5 + (center - right) * (extent / original);
        return Axis{std::max(right - 1, 0), std::min(right, original - 1),
                    unsigned(qRound(256 * std::clamp(fraction, 0.0, 1.0)))};
    };
    const auto mix = [](QRgb first, QRgb last, unsigned weight) {
        const auto channel = [weight](int a, int b) {
            return (a * (256 - int(weight)) + b * int(weight) + 128) >> 8;
        };
        return qRgba(channel(qRed(first), qRed(last)), channel(qGreen(first), qGreen(last)),
                     channel(qBlue(first), qBlue(last)), channel(qAlpha(first), qAlpha(last)));
    };
    std::vector<Axis> columns(std::size_t(size.width()));
    for (int x = 0; x < size.width(); ++x)
        columns[std::size_t(x)] = taps(x, src.width(), size.width());
    for (int y = 0; y < size.height(); ++y) {
        const auto row = taps(y, src.height(), size.height());
        const auto* a = reinterpret_cast<const QRgb*>(src.constScanLine(row.first));
        const auto* b = reinterpret_cast<const QRgb*>(src.constScanLine(row.last));
        auto* dest = reinterpret_cast<QRgb*>(result.scanLine(y));
        for (const auto& column : columns)
            *dest++ = mix(mix(a[column.first], a[column.last], column.weight),
                          mix(b[column.first], b[column.last], column.weight), row.weight);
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
inline void draw(QPainter& painter, QRectF target, const QImage& src, Cache* cache = nullptr,
                 Filter mode = filter()) {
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
    painter.setRenderHint(QPainter::SmoothPixmapTransform, false);
    const bool art = mode == Filter::scale2x || mode == Filter::scale3x;
    if (art ||
        (mode != Filter::nearest && (size.width() % src.width() || size.height() % src.height()))) {
        Cache local;
        auto& state = cache ? *cache : local;
        if (state.source != src.cacheKey() || state.bitmap.size() != size || state.mode != mode) {
            state.mode = mode;
            if (art && size.width() > src.width() && size.height() > src.height())
                state.bitmap = coverage(scale_art(src, mode == Filter::scale2x ? 2 : 3), size);
            else if (mode == Filter::sharp_bilinear)
                state.bitmap = sharp_bilinear(src, size);
            else
                state.bitmap = coverage(src, size, mode == Filter::sharp, mode == Filter::smooth);
            state.source = src.cacheKey();
        }
        painter.drawImage(target, state.bitmap);
    } else {
        painter.drawImage(target, src);
    }
    painter.restore();
}
// Fixed-size LCD previews use the same physical-pixel rasterizer as the
// live screen. A QWidget may have a fractional device pixel ratio.
inline QPixmap preview(const QImage& source, QSize size, qreal ratio, Filter mode = filter()) {
    QPixmap bitmap(size * ratio);
    bitmap.setDevicePixelRatio(ratio);
    QPainter painter(&bitmap);
    draw(painter, QRectF(QPointF(), size), source, nullptr, mode);
    painter.end();
    return bitmap;
}
} // namespace emu98::desktop::pixels
