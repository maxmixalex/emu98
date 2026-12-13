#include "skin_svg.hpp"
#include "emu98/types.hpp"

#include <QHash>
#include <QRegularExpression>
#include <QSet>
#include <QSvgRenderer>
#include <QXmlStreamReader>

#include <cmath>
#include <vector>

namespace emu98::desktop {
namespace {
void require_svg(bool condition, const char* message) {
    if (!condition)
        throw Fault(message);
}
// Reject unbounded numeric inputs before the SVG engine parses geometry.
void check_numbers(const QString& value) {
    static const QRegularExpression number(
        QStringLiteral(R"([+-]?(?:[0-9]+(?:\.[0-9]*)?|\.[0-9]+)(?:[eE][+-]?[0-9]+)?)"));
    auto matches = number.globalMatch(value);
    while (matches.hasNext()) {
        bool valid = false;
        const auto n = matches.next().captured().toDouble(&valid);
        require_svg(valid && std::isfinite(n) && std::abs(n) <= 65536,
                    "SVG geometry exceeds its numeric limits");
    }
}
} // namespace

void validate_skin_svg(const QByteArray& svg, const QSize& canvas) {
    require_svg(!svg.isEmpty() && svg.size() <= 1024 * 1024 && !svg.contains('\0'),
                "Invalid SVG faceplate size");
    static const QSet<QString> elements{QStringLiteral("svg"),
                                        QStringLiteral("title"),
                                        QStringLiteral("desc"),
                                        QStringLiteral("g"),
                                        QStringLiteral("defs"),
                                        QStringLiteral("path"),
                                        QStringLiteral("rect"),
                                        QStringLiteral("ellipse"),
                                        QStringLiteral("circle"),
                                        QStringLiteral("line"),
                                        QStringLiteral("polyline"),
                                        QStringLiteral("polygon"),
                                        QStringLiteral("text"),
                                        QStringLiteral("tspan"),
                                        QStringLiteral("linearGradient"),
                                        QStringLiteral("radialGradient"),
                                        QStringLiteral("stop"),
                                        QStringLiteral("clipPath")};
    // These attributes cannot address the filesystem, execute code or fetch URLs.
    // Paint servers and clip paths are the only references, and must be local.
    static const QSet<QString> presentation{QStringLiteral("fill"),
                                            QStringLiteral("stroke"),
                                            QStringLiteral("fill-rule"),
                                            QStringLiteral("clip-rule"),
                                            QStringLiteral("stroke-linecap"),
                                            QStringLiteral("stroke-linejoin"),
                                            QStringLiteral("font-family"),
                                            QStringLiteral("font-weight"),
                                            QStringLiteral("font-style"),
                                            QStringLiteral("text-anchor"),
                                            QStringLiteral("dominant-baseline"),
                                            QStringLiteral("vector-effect"),
                                            QStringLiteral("gradientUnits"),
                                            QStringLiteral("spreadMethod"),
                                            QStringLiteral("clipPathUnits"),
                                            QStringLiteral("preserveAspectRatio"),
                                            QStringLiteral("version"),
                                            QStringLiteral("stop-color"),
                                            QStringLiteral("color"),
                                            QStringLiteral("clip-path")};
    static const QSet<QString> numeric{QStringLiteral("width"),
                                       QStringLiteral("height"),
                                       QStringLiteral("viewBox"),
                                       QStringLiteral("x"),
                                       QStringLiteral("y"),
                                       QStringLiteral("x1"),
                                       QStringLiteral("x2"),
                                       QStringLiteral("y1"),
                                       QStringLiteral("y2"),
                                       QStringLiteral("cx"),
                                       QStringLiteral("cy"),
                                       QStringLiteral("r"),
                                       QStringLiteral("rx"),
                                       QStringLiteral("ry"),
                                       QStringLiteral("fx"),
                                       QStringLiteral("fy"),
                                       QStringLiteral("fr"),
                                       QStringLiteral("d"),
                                       QStringLiteral("points"),
                                       QStringLiteral("transform"),
                                       QStringLiteral("gradientTransform"),
                                       QStringLiteral("font-size"),
                                       QStringLiteral("dx"),
                                       QStringLiteral("dy"),
                                       QStringLiteral("rotate"),
                                       QStringLiteral("stroke-width"),
                                       QStringLiteral("stroke-dasharray"),
                                       QStringLiteral("stroke-dashoffset"),
                                       QStringLiteral("stroke-miterlimit"),
                                       QStringLiteral("fill-opacity"),
                                       QStringLiteral("stroke-opacity"),
                                       QStringLiteral("opacity"),
                                       QStringLiteral("offset"),
                                       QStringLiteral("stop-opacity"),
                                       QStringLiteral("letter-spacing"),
                                       QStringLiteral("word-spacing")};
    static const QRegularExpression identifier(
        QStringLiteral(R"(\A[A-Za-z_][A-Za-z0-9_.-]{0,95}\z)"));
    static const QRegularExpression local_reference(
        QStringLiteral(R"(\Aurl\(#([A-Za-z_][A-Za-z0-9_.-]{0,95})\)\z)"));
    struct Reference {
        QString name;
        bool clip;
    };
    std::vector<Reference> references;
    QHash<QString, QString> ids;
    QXmlStreamReader reader(svg);
    int depth = 0, count = 0, definition_depth = 0;
    while (!reader.atEnd()) {
        const auto token = reader.readNext();
        require_svg(token != QXmlStreamReader::DTD && token != QXmlStreamReader::EntityReference &&
                        token != QXmlStreamReader::ProcessingInstruction,
                    "SVG cannot contain DTDs, entities or processing instructions");
        if (token == QXmlStreamReader::StartElement) {
            const auto tag = reader.name().toString();
            require_svg(++depth <= 48 && ++count <= 12000 && elements.contains(tag) &&
                            reader.namespaceUri() == QStringLiteral("http://www.w3.org/2000/svg"),
                        "Unsupported or oversized SVG faceplate structure");
            if (depth == 1) {
                require_svg(tag == QStringLiteral("svg"), "Missing SVG root");
                const auto& attrs = reader.attributes();
                const auto view = attrs.value(QStringLiteral("viewBox"))
                                      .toString()
                                      .simplified()
                                      .split(QLatin1Char(' '));
                require_svg(
                    view.size() == 4 && view[0] == QStringLiteral("0") &&
                        view[1] == QStringLiteral("0") &&
                        view[2] == QString::number(canvas.width()) &&
                        view[3] == QString::number(canvas.height()) &&
                        attrs.value(QStringLiteral("width")) == QString::number(canvas.width()) &&
                        attrs.value(QStringLiteral("height")) == QString::number(canvas.height()),
                    "SVG dimensions must match the skin canvas");
            } else {
                require_svg(tag != QStringLiteral("svg"), "Nested SVG roots are not supported");
            }
            // Generated files may define a clip path outside the top-level defs.
            if (tag == QStringLiteral("clipPath") || tag == QStringLiteral("linearGradient") ||
                tag == QStringLiteral("radialGradient")) {
                require_svg(definition_depth == 0,
                            "Nested SVG paint definitions are not supported");
                definition_depth = depth;
            }
            const auto check_presentation = [&](const QString& name, const QString& value) {
                if (numeric.contains(name)) {
                    check_numbers(value);
                    require_svg(!value.contains(QLatin1Char(':')) &&
                                    !value.contains(QLatin1Char('#')) &&
                                    !value.contains(QStringLiteral("url"), Qt::CaseInsensitive),
                                "Invalid SVG numeric attribute");
                    return;
                }
                require_svg(presentation.contains(name), "Unsupported SVG attribute");
                if (value.contains(QStringLiteral("url"), Qt::CaseInsensitive)) {
                    const auto match = local_reference.match(value);
                    const bool clip = name == QStringLiteral("clip-path");
                    require_svg(match.hasMatch() && definition_depth == 0 &&
                                    (clip || name == QStringLiteral("fill") ||
                                     name == QStringLiteral("stroke")),
                                "SVG references must be local, non-recursive paint servers");
                    references.push_back({match.captured(1), clip});
                } else {
                    require_svg(!value.contains(QLatin1Char(':')) &&
                                    !value.contains(QLatin1Char(';')) &&
                                    !value.contains(QLatin1Char('\\')) &&
                                    !value.contains(QStringLiteral("@import"), Qt::CaseInsensitive),
                                "Unsupported SVG presentation value");
                }
            };
            for (const auto& attr : reader.attributes()) {
                const auto name = attr.name().toString();
                const auto value = attr.value().toString().trimmed();
                require_svg(value.size() <= 16384, "SVG attribute exceeds size limit");
                if (attr.namespaceUri() == QStringLiteral("http://www.w3.org/XML/1998/namespace") &&
                    name == QStringLiteral("space")) {
                    require_svg(value == QStringLiteral("default") ||
                                    value == QStringLiteral("preserve"),
                                "Invalid SVG whitespace mode");
                    continue;
                }
                require_svg(attr.namespaceUri().isEmpty(), "Unsupported SVG namespaced attribute");
                if (name == QStringLiteral("id")) {
                    require_svg(identifier.match(value).hasMatch() && !ids.contains(value),
                                "Invalid or duplicate SVG id");
                    ids.insert(value, tag);
                } else if (name == QStringLiteral("style")) {
                    // Plain SVG exporters often use inline CSS instead of
                    // presentation attributes. Validate each declaration alike.
                    require_svg(value.size() <= 4096, "SVG inline style exceeds limit");
                    const auto declarations = value.split(QLatin1Char(';'), Qt::SkipEmptyParts);
                    for (const auto& declaration : declarations) {
                        const auto separator = declaration.indexOf(QLatin1Char(':'));
                        require_svg(separator > 0, "Invalid SVG inline style");
                        const auto property = declaration.left(separator).trimmed();
                        const auto setting = declaration.mid(separator + 1).trimmed();
                        require_svg(!setting.isEmpty() && !setting.contains(QLatin1Char('\\')) &&
                                        !setting.contains(QLatin1Char('!')) &&
                                        !setting.contains(QLatin1Char('{')) &&
                                        !setting.contains(QLatin1Char('}')) &&
                                        !setting.contains(QStringLiteral("/*")),
                                    "Unsupported SVG inline style value");
                        check_presentation(property, setting);
                    }
                } else {
                    check_presentation(name, value);
                }
            }
        } else if (token == QXmlStreamReader::EndElement) {
            if (depth == definition_depth)
                definition_depth = 0;
            --depth;
        } else if (token == QXmlStreamReader::Characters) {
            require_svg(reader.text().size() <= 4096, "SVG text exceeds size limit");
        }
    }
    require_svg(!reader.hasError() && count > 1 && depth == 0, "Malformed SVG faceplate");
    for (const auto& ref : references) {
        const auto tag = ids.value(ref.name);
        require_svg(ref.clip ? tag == QStringLiteral("clipPath")
                             : tag == QStringLiteral("linearGradient") ||
                                   tag == QStringLiteral("radialGradient"),
                    "Missing or incompatible SVG paint server");
    }
    QSvgRenderer renderer(svg);
    require_svg(renderer.isValid() && renderer.defaultSize() == canvas,
                "Qt could not load the SVG faceplate");
}
} // namespace emu98::desktop
