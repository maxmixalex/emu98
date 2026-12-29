// Generate the offline manual and Windows shell icon from tracked text and PNGs.
#include <QDataStream>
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

QString inline_html(const QTextBlock& block) {
    QString text;
    for (auto it = block.begin(); !it.atEnd(); ++it) {
        const auto fragment = it.fragment();
        const auto format = fragment.charFormat();
        auto content = fragment.text().toHtmlEscaped();
        if (format.fontFixedPitch())
            content = QStringLiteral("<code>%1</code>").arg(content);
        else if (format.fontWeight() >= QFont::Bold)
            content = QStringLiteral("<strong>%1</strong>").arg(content);
        else if (format.fontItalic())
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
    return text;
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

// Keep native font choices out of the HTML. Qt parses the same Markdown
// used by the repository viewer. Only code, headings, prose and tables
// are serialized so the desktop and standalone topics share stable markup.
QString topic(const QDir& source, const QDir& out, QString file, QString& files,
              QSet<QString>* pending = nullptr) {
    QStringList children;
    QFile md(source.filePath(file));
    if (!md.open(QIODevice::ReadOnly))
        throw std::runtime_error("Missing manual source");
    file.chop(3);
    file += QStringLiteral(".html");
    QTextDocument document;
    auto markdown = QString::fromUtf8(md.readAll());
    if (file.startsWith("python")) {
        // Zensical uses the source IDs. Qt Help emits matching named anchors
        // below, so the empty HTML elements must not become extra paragraphs.
        static const QRegularExpression web_anchor(
            R"re(^<a id="(?:section-[0-9]+|api-[\w.]+)"></a>\r?\n\r?\n)re",
            QRegularExpression::MultilineOption);
        markdown.remove(web_anchor);
    }
    document.setMarkdown(markdown);
    const auto title = document.begin().text().toHtmlEscaped();
    if (title.isEmpty() || document.begin().blockFormat().headingLevel() != 1)
        throw std::runtime_error("Missing manual title");
    QString html =
        QStringLiteral(
            "<!DOCTYPE html><html><head><meta charset=\"utf-8\"><title>%1</title>"
            "<style>body{max-width:52em;margin:1em auto;padding:0 1em}"
            "table{border-collapse:collapse}th,td{vertical-align:top;text-align:left}"
            "pre{white-space:pre-wrap}a{text-decoration:underline}</style></head><body>\n")
            .arg(title);
    const bool python = file.startsWith("python");
    if (python) {
        // The desktop reader supplies its own palette and copy action.
        // A standalone HTML export also works without a web server.
        html += QStringLiteral(R"html(<style>
body{color:#222;max-width:56em;line-height:1.55}
a{color:#0072aa;text-decoration:none}a:hover{text-decoration:underline}
h1,h2{font-weight:normal;color:#20435c;line-height:1.3}
h1{font-size:200%}h2{font-size:160%;margin-top:1.3em}
.toc-entry{margin:.6em 0 .2em;font-weight:bold}.toc-child{margin:.15em 0 .15em 2em}
.highlight-python,.highlight-text{position:relative}
pre{padding:.8em 4em .8em 1em;background:#eeffcc;line-height:1.35;overflow:auto}
button{position:absolute;right:.5em;top:.5em;cursor:pointer}
.sig{font-size:112%;margin-top:1em}dd{margin-left:2em}
th,td{border:1px solid #aaa}th{background:#eee}code{font-weight:600}
.admonition{padding:.5em 1em;background:#eee;border-left:3px solid #4682b4}
.k{color:#007020;font-weight:bold}.s{color:#4070a0}.c{color:#408080;font-style:italic}.n{color:#208050}
</style>
<script>
document.addEventListener('DOMContentLoaded',()=>{
 for(const pre of document.querySelectorAll('pre')){
  const text=pre.textContent, b=document.createElement('button');
  b.textContent='%1';
  b.onclick=async()=>{
   try{await navigator.clipboard.writeText(text)}
   catch{const r=document.createRange();r.selectNodeContents(pre);
    const s=getSelection();s.removeAllRanges();s.addRange(r);if(!document.execCommand('copy'))return}
   b.textContent='✓';setTimeout(()=>b.textContent='%1',1100)
  };
  pre.after(b);
  if(!pre.parentElement.classList.contains('highlight-python'))continue;
  const tokens=/(#[^\n]*)|("(?:\\.|[^"\n])*"|'(?:\\.|[^'\n])*')|(\b(?:if|else|elif|with|for|in|not|and|or|as|is|def|return|yield|while|del|import|from|raise|try|except|finally|class|pass|break|continue|assert|lambda|True|False|None|global|nonlocal)\b)|\b\d+(?:\.\d+)?/g;
  let at=0;pre.replaceChildren();
  for(const m of text.matchAll(tokens)){
   const s=document.createElement('span');s.className=m[1]?'c':m[2]?'s':m[3]?'k':'n';
   s.textContent=m[0];pre.append(text.slice(at,m.index),s);at=m.index+m[0].length
  }pre.append(text.slice(at))
 }
});
</script>
<div class="document"><div class="body">
)html")
                    .arg(file.endsWith(".zh_CN.html") ? QStringLiteral("复制")
                                                      : QStringLiteral("Copy"));
    }
    const bool reference = file.startsWith("python-11-builtins") || file.startsWith("python-12-") ||
                           file.startsWith("python-13-") || file.startsWith("python-14-") ||
                           file.startsWith("python-15-");
    int index = 0;
    bool definition = false;
    QSet<QString> signatures;
    for (auto block = document.begin(); block.isValid(); block = block.next()) {
        const int level = block.blockFormat().headingLevel();
        const auto paragraph = (python && !level) ? inline_html(block) : QString{};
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
            if (level == 2 && python)
                heading = QStringLiteral("<a name=\"%1\"></a>").arg(id) + heading;
            html += QStringLiteral("<h%1 id=\"%2\">%3</h%1>\n").arg(level).arg(id, heading);
        } else if (auto* table = QTextCursor(block).currentTable()) {
            html += table_html(*table);
            block = table->lastCursorPosition().block();
        } else if (block.blockFormat().hasProperty(QTextFormat::BlockCodeFence)) {
            if (python) {
                const auto lang =
                    block.blockFormat().stringProperty(QTextFormat::BlockCodeLanguage);
                html += lang == "python" ? "<div class=\"highlight-python\">"
                                         : "<div class=\"highlight-text\">";
            }
            html += QStringLiteral("<pre>") + block.text().toHtmlEscaped();
            while (block.next().isValid() &&
                   block.next().blockFormat().hasProperty(QTextFormat::BlockCodeFence)) {
                block = block.next();
                html += QLatin1Char('\n') + block.text().toHtmlEscaped();
            }
            html += QStringLiteral("</pre>\n");
            if (python)
                html += "</div>\n";
        } else if (python && block.textList()) {
            const auto indent = block.textList()->format().indent();
            // A Python contents page lists its child pages in reading order.
            // A fragment link goes to a section and never creates a tree item.
            if (pending && indent == 1 && !block.begin().atEnd()) {
                const auto child = block.begin().fragment().charFormat().anchorHref();
                if (child.startsWith("python-") && child.endsWith(".md"))
                    children.append(child);
            }
            html += QStringLiteral("<p class=\"%1\">%2</p>\n")
                        .arg(indent <= 1 ? "toc-entry" : "toc-child", paragraph);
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
        } else if (python && paragraph.startsWith("<strong>")) {
            html += "<p class=\"admonition\">" + paragraph + "</p>\n";
        } else if (!block.text().isEmpty())
            html += QStringLiteral("<p>%1</p>\n").arg(inline_html(block));
    }
    if (definition)
        html += "</dd></dl>\n";
    if (python)
        html += "</div></div>\n";
    html += QStringLiteral("</body></html>");
    save(out.filePath(file), html.toUtf8());
    files += QStringLiteral("<file>%1</file>").arg(file);
    auto sections = QStringLiteral("<section title=\"%1\" ref=\"%2\">").arg(title, file);
    for (const auto& child : std::as_const(children)) {
        if (!pending->remove(child))
            throw std::runtime_error("Duplicate or missing manual topic: " + child.toStdString());
        sections += topic(source, out, child, files, pending) + QStringLiteral("</section>");
    }
    return sections;
}

void manual(const QDir& source, const QDir& out) {
    QString sections, files;
    for (const QString& language : {QStringLiteral("en"), QStringLiteral("zh_CN")}) {
        const auto suffix = language + QStringLiteral(".md");
        sections += topic(source, out, suffix, files);
        for (const QString& category : {QStringLiteral("macro"), QStringLiteral("basic")}) {
            sections += topic(source, out, category + "." + suffix, files);
            const auto children =
                source.entryList({category + "-*." + suffix}, QDir::Files, QDir::Name);
            for (const auto& child : children)
                sections += topic(source, out, child, files) + QStringLiteral("</section>");
            sections += QStringLiteral("</section>");
        }
        const auto python = source.entryList({"python-*." + suffix}, QDir::Files);
        QSet<QString> pending(python.begin(), python.end());
        sections += topic(source, out, "python." + suffix, files, &pending);
        if (!pending.isEmpty())
            throw std::runtime_error("Unlinked manual topic: " + pending.begin()->toStdString());
        sections += QStringLiteral("</section></section>");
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
