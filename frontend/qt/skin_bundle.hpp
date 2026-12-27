#pragma once
#include "skin.hpp"
#include "skin_zip.hpp"
#include "skin_vector.hpp"
#include "skin_svg.hpp"

#include <QBuffer>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRawFont>
#include <QRegularExpression>
#include <QXmlStreamReader>

namespace emu98::desktop {
// Shared semantic validator: legacy versions 1-3 and internal image layout v4.
SkinDefinition parse_skin_json(const QByteArray& bytes, bool image_layout = false);

inline SkinDefinition parse_skin_bundle(const QByteArray& bytes) {
    const auto files = read_skin_zip(bytes);
    const auto require = [](bool valid, const char* message) {
        if (!valid)
            throw Fault(message);
    };
    const auto asset = [&](const QString& name, qsizetype limit) {
        require(files.contains(name), "Missing skin package asset");
        auto data = files.value(name);
        require(!data.isEmpty() && data.size() <= limit, "Skin asset exceeds limit");
        return data;
    };
    const auto xml = asset(QStringLiteral("skin.xml"), 64 * 1024);
    require(!xml.contains('\0') && !xml.contains("<!DOCTYPE") && !xml.contains("<!ENTITY"),
            "Skin XML requires UTF-8 and forbids DTDs");
    QXmlStreamReader reader(xml);
    require(reader.readNextStartElement() && reader.name() == QStringLiteral("skin"),
            "Missing skin XML root");
    const auto attr = [&](const char* key) {
        return reader.attributes().value(QString::fromLatin1(key)).toString();
    };
    const auto number = [&](const char* key) {
        bool ok = false;
        const int result = attr(key).toInt(&ok);
        require(ok, "Invalid XML integer attribute");
        return result;
    };
    const auto rect = [&] {
        return QJsonArray{number("x"), number("y"), number("w"), number("h")};
    };
    if (attr("version") == QStringLiteral("5")) {
        const bool svg = attr("renderer") == QStringLiteral("svg");
        const bool styled = svg && files.contains(QStringLiteral("style.css"));
        require(files.size() == (svg ? 2 : 1) + int(styled), "Unexpected vector skin assets");
        QMap<QString, QString> palette;
        if (styled) {
            const auto css =
                QString::fromUtf8(asset(QStringLiteral("style.css"), 16 * 1024)).trimmed();
            const QRegularExpression block(QStringLiteral(R"(\A:root\s*\{([^{}]*)\}\z)"));
            const auto matched = block.match(css);
            require(matched.hasMatch(), "Skin CSS must contain one :root palette");
            const QRegularExpression property(
                QStringLiteral(R"(\A--([a-z][a-z0-9_-]{0,63}):\s*(#[0-9a-fA-F]{6})\z)"));
            for (const auto& declaration :
                 matched.captured(1).split(QLatin1Char(';'), Qt::SkipEmptyParts)) {
                if (declaration.trimmed().isEmpty())
                    continue;
                const auto field = property.match(declaration.trimmed());
                require(field.hasMatch() && !palette.contains(field.captured(1)) &&
                            palette.size() < 128,
                        "Invalid or duplicate SVG skin color variable");
                palette.insert(field.captured(1), field.captured(2));
            }
        }
        const auto resolve_colors = [&](const QByteArray& input) {
            // Color values cannot introduce XML syntax or reference external
            // assets. Resolve CSS custom properties before native SVG parsing.
            if (!input.contains("var("))
                return input;
            const auto text = QString::fromUtf8(input);
            static const QRegularExpression variable(
                QStringLiteral(R"(var\(--([a-z][a-z0-9_-]{0,63})\))"));
            QString resolved;
            qsizetype offset = 0;
            auto matches = variable.globalMatch(text);
            while (matches.hasNext()) {
                const auto match = matches.next();
                const auto name = match.captured(1);
                require(palette.contains(name), "Undefined SVG skin color variable");
                resolved += text.mid(offset, match.capturedStart() - offset);
                resolved += palette.value(name);
                offset = match.capturedEnd();
            }
            resolved += text.mid(offset);
            require(!resolved.contains(QStringLiteral("var(")), "Invalid SVG skin color variable");
            return resolved.toUtf8();
        };
        auto skin = parse_vector_skin(svg ? resolve_colors(xml) : xml, svg);
        if (svg) {
            skin.svg = resolve_colors(asset(QStringLiteral("faceplate.svg"), 1024 * 1024));
            validate_skin_svg(skin.svg, skin.canvas);
        }
        return skin;
    }
    require(attr("version") == QStringLiteral("4"), "Unsupported skin package version");
    require(attr("keyboard-layout") == QStringLiteral("fx-9860"),
            "The keyboard layout does not match the skin keys.");
    const auto renderer = attr("renderer");
    const bool image = renderer == QStringLiteral("image");
    require(image || renderer == QStringLiteral("gii-vector"), "Unknown skin renderer");
    const auto background = attr("background");
    const auto font = attr("font");
    const bool labels = attr("labels") == QStringLiteral("true");
    require(image || (background.isEmpty() && font.isEmpty() && !labels),
            "Image assets require the image renderer");
    QJsonObject root{{QStringLiteral("version"), image ? 4 : 3},
                     {QStringLiteral("name"), attr("name")},
                     {QStringLiteral("profile"), attr("profile")},
                     {QStringLiteral("model"), attr("model")}};
    if (image) {
        root.insert(QStringLiteral("width"), number("width"));
        root.insert(QStringLiteral("height"), number("height"));
        root.insert(QStringLiteral("keypad_top"), number("keypad-top"));
    }
    require(reader.readNextStartElement() && reader.name() == QStringLiteral("lcd"),
            "Missing LCD rectangle");
    root.insert(QStringLiteral("lcd"), rect());
    require(!reader.readNextStartElement(), "LCD element must be empty");
    QJsonArray groups;
    while (reader.readNextStartElement()) {
        require(reader.name() == QStringLiteral("group") && groups.size() < 8,
                "Invalid skin group element");
        QJsonObject group{{QStringLiteral("rows"), number("rows")},
                          {QStringLiteral("columns"), number("columns")}};
        QJsonArray keys;
        while (reader.readNextStartElement()) {
            require(reader.name() == QStringLiteral("key") && keys.size() < 64,
                    "Invalid skin key element");
            QJsonObject key{{QStringLiteral("key"), attr("id")},
                            {QStringLiteral("label"), attr("label")},
                            {QStringLiteral("role"), attr("role")},
                            {QStringLiteral("row"), number("row")},
                            {QStringLiteral("column"), number("column")},
                            {QStringLiteral("rect"), rect()}};
            for (const auto* field : {"legend", "shift_legend", "alpha_legend"}) {
                const auto value = attr(field);
                if (!value.isEmpty())
                    key.insert(QString::fromLatin1(field), value);
            }
            keys.append(key);
            require(!reader.readNextStartElement(), "Key element must be empty");
        }
        group.insert(QStringLiteral("keys"), keys);
        groups.append(group);
    }
    while (!reader.atEnd())
        reader.readNext();
    require(!reader.hasError(), "Malformed skin XML");
    root.insert(QStringLiteral("groups"), groups);
    // CSS is a strict :root custom-property palette, never passed to Qt as executable QSS.
    const auto css = QString::fromUtf8(asset(QStringLiteral("style.css"), 16 * 1024)).trimmed();
    const QRegularExpression block(QStringLiteral(R"(\A:root\s*\{([^{}]*)\}\z)"));
    const auto matched = block.match(css);
    require(matched.hasMatch(), "Skin CSS must contain one :root palette");
    const QRegularExpression property(QStringLiteral(R"(\A--([a-z_]+):\s*(#[0-9a-fA-F]{6})\z)"));
    QJsonObject palette;
    for (const auto& raw : matched.captured(1).split(QLatin1Char(';'))) {
        if (raw.trimmed().isEmpty())
            continue;
        const auto field = property.match(raw.trimmed());
        require(field.hasMatch() && !palette.contains(field.captured(1)) && palette.size() < 64,
                "Invalid or duplicate skin CSS color");
        palette.insert(field.captured(1), field.captured(2));
    }
    root.insert(QStringLiteral("palette"), palette);
    auto skin = parse_skin_json(QJsonDocument(root).toJson(QJsonDocument::Compact), image);
    if (!image) {
        require(root.value(QStringLiteral("lcd")).toArray() == QJsonArray{32, 80, 256, 128},
                "GII vector renderer requires its original LCD geometry");
        return skin;
    }
    require(background.startsWith(QStringLiteral("assets/")) &&
                background.endsWith(QStringLiteral(".png")),
            "Image skin needs a packaged PNG background");
    auto png = asset(background, max_bundle_bytes);
    QBuffer buffer(&png);
    buffer.open(QIODevice::ReadOnly);
    QImageReader decoder(&buffer, "png");
    require(decoder.size() == skin.canvas, "PNG dimensions must match the skin canvas");
    skin.background = decoder.read();
    require(!skin.background.isNull() && skin.background.size() == skin.canvas, "Invalid skin PNG");
    skin.image_labels = labels;
    if (!font.isEmpty()) {
        require(
            labels && font.startsWith(QStringLiteral("assets/")) &&
                (font.endsWith(QStringLiteral(".ttf")) || font.endsWith(QStringLiteral(".otf"))),
            "Font requires image labels and a packaged TTF/OTF");
        skin.font_data = asset(font, 1024 * 1024);
        require(QRawFont(skin.font_data, 12).isValid(), "Invalid skin font");
    }
    return skin;
}
} // namespace emu98::desktop
