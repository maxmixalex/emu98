// Generate the offline manual and Windows shell icon from tracked text and PNGs.
#include <QDataStream>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QImage>
#include <QRegularExpression>
#include <QSet>
#include <QTextDocument>
#include <QTextBlock>
#include <QTextTable>
#include <QTextList>

#include <array>
#include <cstdio>
#include <stdexcept>
#include <utility>

namespace {
void save(const QString& path, const QByteArray& data) {
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.flush())
        throw std::runtime_error("Cannot write desktop asset");
}

// Qt Markdown does not retain GitHub alerts or footnotes. Protect these
// markers during import, leaving their contents to the regular inline parser.
constexpr QChar note_start(0xe000), note_end(0xe001), foot_start(0xe002), foot_end(0xe003);
QString prepare_notes(const QString& markdown, bool chinese) {
    static const QRegularExpression alert(R"(^>\s*\[!(NOTE|TIP|IMPORTANT|WARNING|CAUTION)\]\s*$)");
    static const QRegularExpression foot(R"(\[\^([0-9]+)\])");
    const auto lines = markdown.split('\n');
    QStringList result;
    bool fenced = false;
    for (int i = 0; i < lines.size(); ++i) {
        QString line = lines.at(i);
        if (line.startsWith("```"))
            fenced = !fenced;
        if (!fenced) {
            line.replace("[[key:*]]", "[[key:\\*]]");
            const auto match = alert.match(line);
            if (match.hasMatch()) {
                const auto kind = match.captured(1);
                const QString label = kind == "NOTE"        ? (chinese ? "注解" : "Note")
                                      : kind == "TIP"       ? (chinese ? "提示" : "Tip")
                                      : kind == "IMPORTANT" ? (chinese ? "重要" : "Important")
                                      : kind == "WARNING"   ? (chinese ? "警告" : "Warning")
                                                            : (chinese ? "注意" : "Caution");
                line = note_start + kind + note_end + label + note_end;
                while (i + 1 < lines.size() && lines.at(i + 1).startsWith('>'))
                    line += ' ' + lines.at(++i).mid(1).trimmed();
            }
            if (line.contains("[^"))
                line.replace(foot, foot_start + QStringLiteral("\\1") + foot_end);
        }
        result.append(line);
    }
    return result.join('\n');
}

QString inline_html(const QTextBlock& block) {
    QString text;
    for (auto it = block.begin(); !it.atEnd(); ++it) {
        const auto fragment = it.fragment();
        const auto format = fragment.charFormat();
        auto content = fragment.text().toHtmlEscaped();
        if (format.fontFixedPitch())
            content = QStringLiteral("<code>%1</code>").arg(content);
        if (format.fontWeight() >= QFont::Bold)
            content = QStringLiteral("<strong>%1</strong>").arg(content);
        if (format.fontItalic())
            content = QStringLiteral("<em>%1</em>").arg(content);
        if (format.isAnchor()) {
            auto href = format.anchorHref();
            static const QRegularExpression link(R"(^[\w.-]+\.md(?:#[A-Za-z0-9._-]+)?$)");
            if (!link.match(href).hasMatch())
                throw std::runtime_error("Manual links must reference another Markdown topic");
            href.replace(href.lastIndexOf(".md"), 3, ".html");
            content = QStringLiteral("<a href=\"%1\">%2</a>").arg(href.toHtmlEscaped(), content);
        }
        text += content;
    }
    static const QRegularExpression definition(R"(^\x{e002}([0-9]+)\x{e003}:\s*)");
    static const QRegularExpression reference(R"(\x{e002}([0-9]+)\x{e003})");
    text.replace(definition, QStringLiteral("<a name=\"fn-\\1\" href=\"#fnref-\\1\">[\\1]</a> "));
    text.replace(reference,
                 QStringLiteral("<sup><a name=\"fnref-\\1\" href=\"#fn-\\1\">[\\1]</a></sup>"));
    static const QRegularExpression physical_key(R"(\[\[key:([A-Za-z0-9/+*.^-]+)\]\])");
    static const QRegularExpression model(R"(\[\[model:([A-Za-z0-9][A-Za-z0-9+ .-]*)\]\])");
    text.replace(model, QStringLiteral("<span class=\"model\">\\1</span>"));
    return text.replace(physical_key, QStringLiteral("<kbd>\\1</kbd>"));
}

QString table_html(const QTextTable& table) {
    QString html = QStringLiteral("<table cellspacing=\"0\" cellpadding=\"5\" width=\"100%\">\n");
    for (int row = 0; row < table.rows(); ++row) {
        html += QStringLiteral("<tr>");
        for (int col = 0; col < table.columns(); ++col) {
            const auto body = inline_html(table.cellAt(row, col).firstCursorPosition().block());
            html += (row == 0 ? QStringLiteral("<th align=\"left\">%1</th>")
                              : QStringLiteral("<td>%1</td>"))
                        .arg(body);
        }
        html += QStringLiteral("</tr>\n");
    }
    return html + QStringLiteral("</table>\n");
}

// Build the search surfaces once. The desktop reader opens only the visible
// topic, including when switching languages. Offsets into a QTextDocument
// would depend on the skin, ROM glyphs and code highlighter, so store phrases
// grouped by heading, in reading order, and resolve a hit on its page.
QJsonArray catalogue(const QString& file, QString html) {
    const bool home = file == "en.html" || file == "zh_CN.html";
    if (home)
        html.replace("<code>", "<kbd>").replace("</code>", "</kbd>");
    else if (!file.startsWith("python"))
        html.replace("<code>EXE</code>", "<kbd>EXE</kbd>");
    static const QRegularExpression key(R"(<kbd>([^<]+)</kbd>)");
    html.replace(key, QStringLiteral("<img src=\"key:\\1\" />"));
    QTextDocument doc;
    doc.setHtml(html);
    QJsonArray sections, blocks;
    QJsonObject terms;
    const auto flush = [&] {
        if (!blocks.isEmpty())
            sections.append(QJsonObject{{"blocks", blocks}, {"terms", terms}});
        blocks = {};
        terms = {};
    };
    for (auto block = doc.begin(); block.isValid(); block = block.next()) {
        if (block.blockFormat().headingLevel()) {
            flush();
            blocks.append(block.text());
            continue;
        }
        if (blocks.isEmpty())
            continue;
        auto* table = QTextCursor(block).currentTable();
        const bool header = table && table->cellAt(block.position()).row() == 0;
        QString text, bold;
        const auto add_bold = [&] {
            if (!bold.trimmed().isEmpty() && !header)
                terms.insert(bold.trimmed(), "bold");
            bold.clear();
        };
        for (auto it = block.begin(); !it.atEnd(); ++it) {
            const auto part = it.fragment();
            const auto fmt = part.charFormat();
            if (!fmt.isImageFormat() && fmt.fontWeight() >= QFont::Bold)
                bold += part.text();
            else
                add_bold();
            if (!fmt.isImageFormat()) {
                text += part.text();
                continue;
            }
            const auto name = fmt.toImageFormat().name();
            if (name.startsWith("key:")) {
                text += name.mid(4).repeated(part.length());
                terms.insert(name.mid(4), "key");
            }
        }
        add_bold();
        if (!text.isEmpty())
            blocks.append(text.replace(QChar::Nbsp, QLatin1Char(' ')));
        static const QRegularExpression signature(R"(^([A-Za-z_][\w.]*)\()");
        const auto api = signature.match(text);
        if (!table && api.hasMatch() &&
            html.contains(QStringLiteral("name=\"api-%1\"").arg(api.captured(1))))
            terms.insert(api.captured(1), "api");
    }
    flush();
    return sections;
}

// Keep native font choices out of the HTML. Qt parses the same Markdown
// used by the repository viewer. Only code, headings, prose and tables
// are serialized so the desktop and standalone topics share stable markup.
QString topic(const QDir& source, const QDir& out, QString file, QString& files,
              QJsonObject& catalog, QSet<QString>* pending = nullptr) {
    QStringList children;
    QFile md(source.filePath(file));
    if (!md.open(QIODevice::ReadOnly))
        throw std::runtime_error("Missing manual source");
    file.chop(3);
    file += QStringLiteral(".html");
    QTextDocument document;
    auto markdown = QString::fromUtf8(md.readAll());
    // Only the desktop manual ships the Python reference.
    if (file == "zh_CN.html" || file == "en.html")
        markdown.replace("MicroPython",
                         QStringLiteral("[MicroPython](python.%1.md)").arg(file.chopped(5)));
    if (file.startsWith("python")) {
        // Qt Help emits matching named anchors below.
        static const QRegularExpression web_anchor(
            R"re(^<a id="(?:section-[0-9]+|api-[\w.]+)"></a>\r?\n\r?\n)re",
            QRegularExpression::MultilineOption);
        markdown.remove(web_anchor);
    }
    // QTextDocument drops the blank paragraph between consecutive fenced
    // examples. Keep a separator while importing so a script and its output
    // stay independent even when the two fences have the same language.
    static const QRegularExpression adjacent_fences(R"(^```(?:\r?\n)+(?=```\w))",
                                                    QRegularExpression::MultilineOption);
    const QString separator(QChar(0x2063));
    markdown.replace(adjacent_fences, "```\n\n" + separator + "\n\n");
    document.setMarkdown(prepare_notes(markdown, file.endsWith("zh_CN.html")));
    const auto title = document.begin().text().toHtmlEscaped();
    if (title.isEmpty() || document.begin().blockFormat().headingLevel() != 1)
        throw std::runtime_error("Missing manual title");
    QString html =
        QStringLiteral(
            "<!DOCTYPE html><html><head><meta charset=\"utf-8\"><title>%1</title>"
            "<style>"
            "table{border-collapse:collapse}th,td{vertical-align:top;text-align:left}"
            "pre{white-space:pre-wrap}a{text-decoration:underline}</style></head><body>\n")
            .arg(title);
    const bool python = file.startsWith("python");
    if (python)
        html += QStringLiteral("<div class=\"document\"><div class=\"body\">\n");
    const bool reference = file.startsWith("python-11-builtins") || file.startsWith("python-12-") ||
                           file.startsWith("python-13-") || file.startsWith("python-14-") ||
                           file.startsWith("python-15-");
    // A manual's home page has its own topic set and no chapter suffix.
    const bool home = pending && !file.contains('-');
    int home_entry = 0;
    int index = 0;
    bool definition = false;
    QSet<QString> signatures;
    for (auto block = document.begin(); block.isValid(); block = block.next()) {
        if (block.text() == separator)
            continue;
        const int level = block.blockFormat().headingLevel();
        const auto paragraph = level || block.blockFormat().hasProperty(QTextFormat::BlockCodeFence)
                                   ? QString{}
                                   : inline_html(block);
        // Only standalone code spans in the reference define API symbols.
        // In particular, prose may start with a name and end with a call.
        static const QRegularExpression api(
            R"(^<code>[A-Za-z_][A-Za-z0-9_.]*(?:\([^<]*\))?</code>$)");
        const bool signature = reference && api.match(paragraph).hasMatch();
        if (definition && (level || signature)) {
            html += "</dd></dl>\n";
            definition = false;
        }
        if (level) {
            const auto id = QStringLiteral("section-%1").arg(index++);
            auto heading = block.text().toHtmlEscaped();
            static const QRegularExpression symbol(R"(^[A-Za-z][A-Za-z0-9_ ]*$)");
            if (level == 2 && symbol.match(heading).hasMatch())
                heading = QStringLiteral("<a name=\"%1\">%2</a>")
                              .arg(QString(heading).toLower().replace(' ', '-'), heading);
            if (level == 2)
                heading = QStringLiteral("<a name=\"%1\"></a>").arg(id) + heading;
            html += QStringLiteral("<h%1 id=\"%2\">%3</h%1>\n").arg(level).arg(id, heading);
        } else if (!block.begin().atEnd() &&
                   block.begin().fragment().charFormat().isImageFormat()) {
            const auto format = block.begin().fragment().charFormat().toImageFormat();
            const auto path = format.name();
            static const QRegularExpression screenshot(R"(^images/[-a-zA-Z0-9_.]+\.png$)");
            if (!screenshot.match(path).hasMatch() || !source.exists(path))
                throw std::runtime_error("Invalid manual screenshot: " + path.toStdString());
            html += QStringLiteral("<p class=\"figure\"><img src=\"%1\" alt=\"%2\" /></p>\n")
                        .arg(path,
                             format.property(QTextFormat::ImageAltText).toString().toHtmlEscaped());
        } else if (auto* table = QTextCursor(block).currentTable()) {
            html += table_html(*table);
            block = table->lastCursorPosition().block();
        } else if (block.blockFormat().hasProperty(QTextFormat::BlockCodeFence)) {
            const auto lang = block.blockFormat().stringProperty(QTextFormat::BlockCodeLanguage);
            const bool shell = lang == "pycon" || block.text().startsWith(">>> ");
            const auto tag = lang == "python" || lang == "lua" || lang == "basic" ? lang
                             : shell ? QStringLiteral("pycon")
                                     : QStringLiteral("text");
            html += QStringLiteral("<div class=\"highlight-%1\">").arg(tag);
            html += QStringLiteral("<pre>") + block.text().toHtmlEscaped();
            while (block.next().isValid() &&
                   block.next().blockFormat().hasProperty(QTextFormat::BlockCodeFence)) {
                block = block.next();
                html += QLatin1Char('\n') + block.text().toHtmlEscaped();
            }
            html += QStringLiteral("</pre>\n");
            html += "</div>\n";
        } else if (paragraph.startsWith(note_start)) {
            const auto kind = paragraph.section(note_end, 0, 0).mid(1);
            const auto label = paragraph.section(note_end, 1, 1);
            const auto body = paragraph.section(note_end, 2).trimmed();
            const bool warning = kind == "WARNING" || kind == "CAUTION";
            html += QStringLiteral("<table class=\"admonition\" width=\"100%\" cellspacing=\"0\" "
                                   "cellpadding=\"9\"><tr><td class=\"%1\"><strong>%2</strong>"
                                   "<br />%3</td></tr></table>\n")
                        .arg(warning ? "warning" : "note", label, body);
        } else if (block.textList()) {
            const auto indent = block.textList()->format().indent();
            // A contents page lists its child pages in reading order.
            // A fragment link goes to a section and never creates a tree item.
            const auto child = block.begin().atEnd()
                                   ? QString{}
                                   : block.begin().fragment().charFormat().anchorHref();
            if (child.startsWith("python-") || child.startsWith("basic-") ||
                child.startsWith("lua-")) {
                if (pending && indent == 1 && child.endsWith(".md"))
                    children.append(child);
                if (home) {
                    // Like the Python manual, each chapter has a short description
                    // immediately beneath its link. Keep the document reading order.
                    if (home_entry == 0)
                        html += "<table width=\"100%\" cellpadding=\"6\" cellspacing=\"0\">\n";
                    if (home_entry % 2 == 0)
                        html += "<tr>";
                    const auto end = paragraph.indexOf("</a>") + 4;
                    html += QStringLiteral(
                                "<td class=\"part\" width=\"50%\"><strong>%1</strong><br />%2</td>")
                                .arg(paragraph.left(end), paragraph.mid(end).trimmed());
                    if (++home_entry % 2 == 0)
                        html += "</tr>\n";
                    if (!block.next().textList()) {
                        if (home_entry % 2)
                            html += "</tr>\n";
                        html += "</table>\n";
                        home_entry = 0;
                    }
                } else
                    html += QStringLiteral("<p class=\"%1\">%2</p>\n")
                                .arg(indent <= 1 ? "toc-entry" : "toc-child", paragraph);
            } else {
                // Source lists in the reference are body text, not chapter links.
                const auto* list = block.textList();
                const auto marker = list->format().style() == QTextListFormat::ListDecimal
                                        ? list->itemText(block)
                                        : QString(QChar(0x2022));
                html +=
                    QStringLiteral("<p class=\"item\" "
                                   "style=\"margin-left:%1px;text-indent:-16px\">%2 &nbsp;%3</p>\n")
                        .arg(18 * indent)
                        .arg(marker, paragraph);
            }
        } else if (signature) {
            const auto symbol = block.text().section('(', 0, 0);
            const auto anchor =
                signatures.contains(symbol)
                    ? QString{}
                    : QStringLiteral("<a name=\"api-%1\"></a>").arg(symbol.toHtmlEscaped());
            signatures.insert(symbol);
            html += "<dl class=\"py function\"><dt class=\"sig sig-object py\">" + anchor +
                    paragraph + "</dt><dd>\n";
            definition = true;
        } else if (paragraph.startsWith("<a name=\"fn-"))
            html += QStringLiteral("<p class=\"footnote\">%1</p>\n").arg(paragraph);
        else if (block.next().text().startsWith(foot_start))
            html += QStringLiteral("<p class=\"notes\">%1</p>\n").arg(paragraph);
        else if (!block.text().isEmpty())
            html += QStringLiteral("<p>%1</p>\n").arg(paragraph);
    }
    if (definition)
        html += "</dd></dl>\n";
    if (python)
        html += "</div></div>\n";
    html += QStringLiteral("</body></html>");
    save(out.filePath(file), html.toUtf8());
    catalog.insert(file, catalogue(file, html));
    files += QStringLiteral("<file>%1</file>").arg(file);
    auto sections = QStringLiteral("<section title=\"%1\" ref=\"%2\">").arg(title, file);
    if (!pending)
        return sections; // The Emu98 introduction links to separately generated manuals.
    for (const auto& child : std::as_const(children)) {
        if (!pending->remove(child))
            throw std::runtime_error("Duplicate or missing manual topic: " + child.toStdString());
        sections +=
            topic(source, out, child, files, catalog, pending) + QStringLiteral("</section>");
    }
    return sections;
}

void manual(const QDir& source, const QDir& out) {
    QString sections, files;
    for (const QString& language : {QStringLiteral("en"), QStringLiteral("zh_CN")}) {
        const auto suffix = language + QStringLiteral(".md");
        QJsonObject catalog;
        sections += topic(source, out, suffix, files, catalog);
        for (const QString& category :
             {QStringLiteral("lua"), QStringLiteral("basic"), QStringLiteral("python")}) {
            const auto children = source.entryList({category + "-*." + suffix}, QDir::Files);
            QSet<QString> pending(children.begin(), children.end());
            sections += topic(source, out, category + "." + suffix, files, catalog, &pending);
            if (!pending.isEmpty())
                throw std::runtime_error("Unlinked manual topic: " +
                                         pending.begin()->toStdString());
            sections += QStringLiteral("</section>");
        }
        sections += QStringLiteral("</section>");
        const auto name = "manual." + language + ".json";
        save(out.filePath(name), QJsonDocument(catalog).toJson(QJsonDocument::Compact));
        files += QStringLiteral("<file>%1</file>").arg(name);
    }
    const QDir images(source.filePath("images"));
    for (const auto& name : images.entryList({"*.png"}, QDir::Files)) {
        const auto path = "images/" + name;
        QFile file(source.filePath(path));
        if (!out.mkpath("images") || !file.open(QIODevice::ReadOnly))
            throw std::runtime_error("Cannot read manual screenshot");
        save(out.filePath(path), file.readAll());
        files += QStringLiteral("<file>%1</file>").arg(path);
    }
    // Embed the same tree for the native reader, which uses QHelpEngineCore
    // without Qt's asynchronous indexing or a user-writable collection.
    save(out.filePath("manual.toc"), ("<toc>" + sections + "</toc>").toUtf8());
    files += QStringLiteral("<file>manual.toc</file>");
    const auto project =
        QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
                       "<QtHelpProject version=\"1.0\"><namespace>org.emu98.manual</namespace>"
                       "<virtualFolder>guide</virtualFolder><filterSection><toc>%1</toc>"
                       "<files>%2</files></filterSection></QtHelpProject>")
            .arg(sections, files);
    save(out.filePath("manual.qhp"), project.toUtf8());
}

// Win32 can extract small icons directly from 32-bit device-independent
// bitmaps. Use PNG compression for the Explorer 256px thumbnail only.
QByteArray icon_frame(const QImage& image) {
    QByteArray bytes;
    QDataStream stream(&bytes, QIODevice::WriteOnly);
    stream.setByteOrder(QDataStream::LittleEndian);
    const int size = image.width();
    if (size == 256) {
        if (!image.save(stream.device(), "PNG"))
            throw std::runtime_error("Cannot encode Explorer icon");
        return bytes;
    }
    stream << quint32(40) << qint32(size) << qint32(size * 2) << quint16(1) << quint16(32)
           << quint32(0) << quint32(size * size * 4) << quint32(0) << quint32(0) << quint32(0)
           << quint32(0);
    QByteArray mask(((size + 31) / 32) * 4 * size, 0);
    for (int y = 0; y < size; ++y)
        for (int x = 0; x < size; ++x) {
            const auto pixel = image.pixel(x, size - 1 - y);
            stream << quint32(pixel);
            if (qAlpha(pixel) == 0)
                mask[y * ((size + 31) / 32) * 4 + x / 8] |= char(0x80u >> (x % 8));
        }
    return bytes + mask;
}
void icon(const QDir& source, const QDir& out) {
    constexpr std::array sizes{16, 20, 24, 28, 32, 40, 48, 56, 64, 80, 96, 128, 256};
    QByteArray header, images;
    QDataStream stream(&header, QIODevice::WriteOnly);
    stream.setByteOrder(QDataStream::LittleEndian);
    stream << quint16(0) << quint16(1) << quint16(sizes.size());
    for (int size : sizes) {
        const int original = size <= 16 ? 16 : size <= 32 ? 32 : size <= 64 ? 64 : 128;
        QImage image(source.filePath(QStringLiteral("emu98-%1.png").arg(original)));
        if (image.size() != QSize(original, original))
            throw std::runtime_error("Unexpected application icon dimensions");
        const auto frame =
            icon_frame(image.convertToFormat(QImage::Format_ARGB32)
                           .scaled(size, size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation));
        stream << quint8(size) << quint8(size) << quint16(0) << quint16(1) << quint16(32)
               << quint32(frame.size()) << quint32(6 + 16 * int(sizes.size()) + images.size());
        images.append(frame);
    }
    save(out.filePath("emu98.ico"), header + images);
}
} // namespace

int main(int argc, char** argv) {
    QGuiApplication app(argc, argv);
    const auto args = app.arguments();
    if (args.size() != 4)
        return 1;
    try {
        const QDir destination(args[3]);
        manual(QDir(args[1]), destination);
        icon(QDir(args[2]), destination);
        return 0;
    } catch (const std::exception& ex) {
        std::fprintf(stderr, "%s\n", ex.what());
        return 1;
    }
}
