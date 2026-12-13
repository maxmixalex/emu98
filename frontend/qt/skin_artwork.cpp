#include "skin_artwork.hpp"
#include "emu98/types.hpp"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLinearGradient>
#include <QRadialGradient>
#include <QRegularExpression>

#include <array>
#include <algorithm>
#include <cmath>
#include <utility>

namespace emu98::desktop {
namespace {
void check(bool valid, const char* message = "Invalid skin artwork") {
    if (!valid)
        throw Fault(message);
}
qreal number(const QJsonValue& v, qreal low = -4096, qreal high = 4096) {
    const auto n = v.toDouble();
    check(v.isDouble() && std::isfinite(n) && n >= low && n <= high);
    return n;
}
int integer(const QJsonValue& v, int low, int high) {
    const auto n = number(v, low, high);
    check(n == std::floor(n));
    return int(n);
}
QJsonArray array(const QJsonValue& v, qsizetype size) {
    check(v.isArray() && v.toArray().size() == size);
    return v.toArray();
}
QColor color(const QJsonValue& v) {
    // RGBA16 preserves gradient precision; a conventional #RRGGBB/#AARRGGBB
    // is also accepted for hand-authored art.
    if (v.isArray()) {
        const auto a = array(v, 4);
        return QColor::fromRgba64(
            quint16(integer(a[0], 0, 65535)), quint16(integer(a[1], 0, 65535)),
            quint16(integer(a[2], 0, 65535)), quint16(integer(a[3], 0, 65535)));
    }
    const auto s = v.toString();
    static const QRegularExpression syntax(
        QStringLiteral("\\A#[0-9a-fA-F]{6}(?:[0-9a-fA-F]{2})?\\z"));
    check(v.isString() && syntax.match(s).hasMatch());
    return QColor(s);
}
QString text(const QJsonValue& v, qsizetype limit = 128) {
    const auto s = v.toString();
    check(v.isString() && s.size() <= limit &&
          std::ranges::all_of(s, [](QChar c) { return c.isPrint(); }));
    return s;
}
bool flag(const QJsonObject& o, const char* field) {
    const auto v = o.value(QString::fromLatin1(field));
    check(v.isUndefined() || v.isBool());
    return v.toBool();
}
QRectF rect(const QJsonValue& v) {
    const auto a = array(v, 4);
    return {number(a[0]), number(a[1]), number(a[2], 0, 4096), number(a[3], 0, 4096)};
}
QPointF point(const QJsonArray& a, qsizetype i) {
    return {number(a[i]), number(a[i + 1])};
}
QPainterPath path(const QJsonValue& v, bool winding) {
    const auto a = v.toArray();
    check(v.isArray() && !a.isEmpty() && a.size() <= 256);
    QPainterPath p;
    p.setFillRule(winding ? Qt::WindingFill : Qt::OddEvenFill);
    bool started = false;
    for (const auto& entry : a) {
        const auto e = entry.toArray();
        check(entry.isArray() && !e.isEmpty());
        const auto op = e[0].toString();
        if (op == QStringLiteral("M")) {
            check(e.size() == 3);
            p.moveTo(point(e, 1));
            started = true;
        } else if (op == QStringLiteral("L")) {
            check(started && e.size() == 3);
            p.lineTo(point(e, 1));
        } else if (op == QStringLiteral("Q")) {
            check(started && e.size() == 5);
            p.quadTo(point(e, 1), point(e, 3));
        } else if (op == QStringLiteral("C")) {
            check(started && e.size() == 7);
            p.cubicTo(point(e, 1), point(e, 3), point(e, 5));
        } else if (op == QStringLiteral("Z")) {
            check(started && e.size() == 1);
            p.closeSubpath();
            started = false;
        } else {
            throw Fault("Unknown artwork path command");
        }
    }
    check(!p.isEmpty());
    return p;
}
QBrush brush(const QJsonValue& v) {
    if (v.isNull())
        return QBrush(Qt::NoBrush);
    if (!v.isObject())
        return QBrush(color(v));
    const auto o = v.toObject();
    const auto type = o.value(QStringLiteral("type")).toString();
    const auto stops = o.value(QStringLiteral("stops")).toArray();
    check(stops.size() >= 2 && stops.size() <= 32);
    const auto apply = [&](QGradient& g) {
        qreal previous = -1;
        for (const auto& stop : stops) {
            const auto pair = array(stop, 2);
            const auto pos = number(pair[0], 0, 1);
            check(pos > previous);
            g.setColorAt(pos, color(pair[1]));
            previous = pos;
        }
    };
    if (type == QStringLiteral("linear")) {
        const auto a = array(o.value(QStringLiteral("points")), 4);
        QLinearGradient g(point(a, 0), point(a, 2));
        apply(g);
        return QBrush(g);
    }
    if (type == QStringLiteral("radial")) {
        const auto a = array(o.value(QStringLiteral("points")), 6);
        QRadialGradient g(point(a, 0), number(a[2], 0.01, 4096), point(a, 3));
        g.setFocalRadius(number(a[5], 0, 4096));
        apply(g);
        return QBrush(g);
    }
    throw Fault("Unknown artwork gradient");
}
QPen pen(const QJsonValue& v) {
    if (v.isNull())
        return QPen(Qt::NoPen);
    check(v.isObject());
    const auto o = v.toObject();
    const auto cap = o.value(QStringLiteral("cap")).toString(QStringLiteral("square"));
    const auto join = o.value(QStringLiteral("join")).toString(QStringLiteral("bevel"));
    check(cap == QStringLiteral("flat") || cap == QStringLiteral("square") ||
          cap == QStringLiteral("round"));
    check(join == QStringLiteral("miter") || join == QStringLiteral("bevel") ||
          join == QStringLiteral("round"));
    return QPen(color(o.value(QStringLiteral("color"))),
                number(o.value(QStringLiteral("width")), 0, 32), Qt::SolidLine,
                cap == QStringLiteral("flat")    ? Qt::FlatCap
                : cap == QStringLiteral("round") ? Qt::RoundCap
                                                 : Qt::SquareCap,
                join == QStringLiteral("miter")   ? Qt::MiterJoin
                : join == QStringLiteral("round") ? Qt::RoundJoin
                                                  : Qt::BevelJoin);
}
} // namespace
std::shared_ptr<const SkinArtwork> parse_skin_artwork(const QByteArray& bytes) {
    check(!bytes.isEmpty() && bytes.size() <= 512 * 1024, "Skin artwork exceeds size limit");
    QJsonParseError error;
    const auto doc = QJsonDocument::fromJson(bytes, &error);
    const auto root = doc.object();
    const auto commands = root.value(QStringLiteral("commands")).toArray();
    check(error.error == QJsonParseError::NoError && doc.isObject() &&
              root.value(QStringLiteral("format")).toString() == QStringLiteral("e98artwork") &&
              root.value(QStringLiteral("version")).toInt() == 1 && !commands.isEmpty() &&
              commands.size() <= 1024,
          "Invalid skin artwork header");
    auto art = std::make_shared<SkinArtwork>();
    art->commands.reserve(std::size_t(commands.size()));
    int depth = 0, lamps = 0;
    QTransform transform;
    std::vector<QTransform> transforms;
    for (const auto& item : commands) {
        check(item.isObject());
        const auto o = item.toObject();
        const auto op = o.value(QStringLiteral("op")).toString();
        const auto value = [&](const char* field) { return o.value(QString::fromLatin1(field)); };
        ArtworkCommand cmd;
        if (op == QStringLiteral("save")) {
            check(++depth <= 16, "Artwork stack too deep");
            cmd.op = ArtworkOp::save;
            transforms.push_back(transform);
        } else if (op == QStringLiteral("restore")) {
            check(depth-- > 0, "Unbalanced artwork stack");
            cmd.op = ArtworkOp::restore;
            transform = transforms.back();
            transforms.pop_back();
        } else if (op == QStringLiteral("transform")) {
            const auto a = array(value("matrix"), 6);
            cmd.op = ArtworkOp::transform;
            cmd.transform =
                QTransform(number(a[0], -16, 16), number(a[1], -16, 16), number(a[2], -16, 16),
                           number(a[3], -16, 16), number(a[4]), number(a[5]));
            check(std::abs(cmd.transform.determinant()) > 0.000001, "Singular artwork transform");
            transform = cmd.transform * transform;
            for (const auto n : {transform.m11(), transform.m12(), transform.m21(), transform.m22(),
                                 transform.dx(), transform.dy()})
                check(std::isfinite(n) && std::abs(n) <= 4096, "Artwork transform exceeds limit");
        } else if (op == QStringLiteral("clip") || op == QStringLiteral("path")) {
            cmd.op = op == QStringLiteral("clip") ? ArtworkOp::clip : ArtworkOp::path;
            cmd.path = path(value("d"), flag(o, "winding"));
        } else if (op == QStringLiteral("pen")) {
            cmd.op = ArtworkOp::pen;
            cmd.pen = pen(value("value"));
        } else if (op == QStringLiteral("brush")) {
            cmd.op = ArtworkOp::brush;
            cmd.brush = brush(value("value"));
        } else if (op == QStringLiteral("rect") || op == QStringLiteral("rounded-rect") ||
                   op == QStringLiteral("ellipse") || op == QStringLiteral("fill")) {
            cmd.rect = rect(value("rect"));
            if (op == QStringLiteral("rounded-rect")) {
                cmd.op = ArtworkOp::rounded_rect;
                const auto a = array(value("radii"), 2);
                cmd.radius_x = number(a[0], 0, 2048);
                cmd.radius_y = number(a[1], 0, 2048);
            } else if (op == QStringLiteral("ellipse")) {
                cmd.op = ArtworkOp::ellipse;
            } else if (op == QStringLiteral("fill")) {
                cmd.op = ArtworkOp::fill;
                cmd.brush = brush(value("value"));
            } else {
                cmd.op = ArtworkOp::rect;
            }
        } else if (op == QStringLiteral("line")) {
            cmd.op = ArtworkOp::line;
            const auto a = array(value("points"), 4);
            cmd.rect = QRectF(point(a, 0), point(a, 2));
        } else if (op == QStringLiteral("text") || op == QStringLiteral("runs")) {
            cmd.rect = rect(value("rect"));
            cmd.ink = color(value("color"));
            cmd.pixels = integer(value("pixels"), 1, 96);
            if (op == QStringLiteral("text")) {
                cmd.op = ArtworkOp::text;
                cmd.text = text(value("text"));
                const auto align = value("align").toString(QStringLiteral("center"));
                check(align == QStringLiteral("center") || align == QStringLiteral("left") ||
                      align == QStringLiteral("right"));
                cmd.alignment =
                    int(Qt::AlignVCenter | (align == QStringLiteral("left")    ? Qt::AlignLeft
                                            : align == QStringLiteral("right") ? Qt::AlignRight
                                                                               : Qt::AlignHCenter));
                cmd.bold = flag(o, "bold");
                cmd.italic = flag(o, "italic");
                cmd.serif = flag(o, "serif");
            } else {
                cmd.op = ArtworkOp::runs;
                const auto runs = value("runs").toArray();
                check(!runs.isEmpty() && runs.size() <= 16);
                for (const auto& entry : runs) {
                    check(entry.isObject());
                    const auto run = entry.toObject();
                    cmd.runs.push_back({text(run.value(QStringLiteral("text"))),
                                        number(run.value(QStringLiteral("scale")), 0.1, 4),
                                        flag(run, "bold"), flag(run, "italic"), flag(run, "top")});
                }
            }
        } else if (op == QStringLiteral("lamp")) {
            cmd.op = ArtworkOp::lamp;
            cmd.rect = rect(value("rect"));
            cmd.ink = color(value("edge"));
            check(++lamps <= 1, "Duplicate artwork lamp");
        } else {
            throw Fault("Unknown skin artwork operation");
        }
        art->commands.push_back(std::move(cmd));
    }
    check(depth == 0, "Unbalanced artwork stack");
    art->has_lamp = lamps != 0;
    return art;
}
} // namespace emu98::desktop
