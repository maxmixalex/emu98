#include "manual.hpp"
#include "signature_help.hpp"
#include <QClipboard>
#include <QToolTip>
#include "faceplate.hpp"
#include "localization.hpp"

#include <QAbstractTextDocumentLayout>
#include <QApplication>
#include <QDialog>
#include <QEvent>
#include <QHeaderView>
#include <QHelpEngineCore>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QRegularExpression>
#include <QScreen>
#include <QScrollBar>
#include <QSet>
#include <QShortcut>
#include <QSignalBlocker>
#include <QSplitter>
#include <QStyle>
#include <QStyledItemDelegate>
#include <QTextLayout>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QXmlStreamReader>
#include <QTextBlock>
#include <QTextBrowser>
#include <QTextTable>
#include <QToolBar>
#include <QToolButton>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <memory>

namespace emu98::desktop {
namespace {
// A CHM book has separate closed/open images. Use the tree's On/Off state
// so keyboard expansion and mouse expansion select the same artwork.
QIcon topic_icon(bool book) {
    QIcon icon;
    for (const auto state : {QIcon::Off, QIcon::On}) {
        QPixmap image(48, 48);
        image.setDevicePixelRatio(3);
        image.fill(Qt::transparent);
        QPainter p(&image);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(QPen(QColor("#485966"), 0.9, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        if (book && state == QIcon::On) {
            p.setBrush(QColor("#3792c0"));
            p.drawRoundedRect(QRectF(.6, 3, 14.8, 10.4), 1, 1);
            p.setBrush(QColor("#fff7de"));
            for (int side = 0; side < 2; ++side) {
                p.save();
                if (side) {
                    p.translate(16, 0);
                    p.scale(-1, 1);
                }
                QPainterPath pages;
                pages.moveTo(8, 3.5);
                pages.quadTo(5.5, 1, 1.7, 1.9);
                pages.lineTo(1.7, 11.8);
                pages.quadTo(5.5, 11, 8, 13.1);
                pages.closeSubpath();
                p.drawPath(pages);
                p.restore();
            }
        } else if (book) {
            p.setBrush(QColor("#4595c2"));
            p.drawRoundedRect(QRectF(2, 1, 11.5, 14), 1.5, 1.5);
            p.fillRect(QRectF(4, 11.7, 9.1, 2.4), QColor("#fff7de"));
            p.drawLine(QPointF(4.9, 1.5), QPointF(4.9, 11.4));
            p.setPen(QPen(QColor("#fff1af"), 1.5));
            p.drawLine(QPointF(6.5, 4.5), QPointF(12, 4.5));
        } else {
            p.setBrush(Qt::white);
            p.drawPolygon(QPolygonF{{2.5, 1}, {9, 1}, {13.5, 5.5}, {13.5, 15}, {2.5, 15}});
            p.setBrush(QColor("#bee0f7"));
            p.drawPolygon(QPolygonF{{9, 1}, {9, 5.5}, {13.5, 5.5}});
            p.setPen(QPen(QColor("#2572a6"), 1));
            for (int y : {7, 9, 11})
                p.drawLine(5, y, y == 11 ? 9 : 11, y);
        }
        p.end();
        icon.addPixmap(image, QIcon::Normal, state);
    }
    return icon;
}

// Keep the writable Qt Help index out of the read-only installation directory.
struct Topic {
    QString file, html;
    int parent;
};
QList<Topic> pages(const QString& language) {
    QTemporaryDir scratch;
    if (!scratch.isValid())
        return {};
    QHelpEngineCore help(scratch.filePath(QStringLiteral("manual.qhc")));
    help.setReadOnly(false);
    const auto path =
        QCoreApplication::applicationDirPath() + QStringLiteral("/resources/manual.qch");
    if (!help.setupData() || !help.registerDocumentation(path))
        return {};
    const auto name =
        language == QStringLiteral("zh_CN") ? QStringLiteral("zh_CN") : QStringLiteral("en");
    const auto read = [&](const QString& file) {
        return help.fileData(QUrl(QStringLiteral("qthelp://org.emu98.manual/guide/%1").arg(file)));
    };
    QXmlStreamReader toc(read(QStringLiteral("manual.toc")));
    QList<Topic> result;
    QList<int> parents;
    while (!toc.atEnd()) {
        toc.readNext();
        if (toc.name() != QLatin1String("section"))
            continue;
        if (toc.isStartElement()) {
            const auto file = toc.attributes().value("ref").toString();
            if (parents.isEmpty() && file != name + ".html") {
                toc.skipCurrentElement();
                continue;
            }
            const auto html = QString::fromUtf8(read(file));
            if (html.isEmpty())
                return {};
            // The home page and the three manuals are peers in the sidebar.
            const int parent = parents.size() < 2 ? -1 : parents.last();
            parents.append(int(result.size()));
            result.append(Topic{file, html, parent});
        } else if (toc.isEndElement() && !parents.isEmpty())
            parents.removeLast();
    }
    return toc.hasError() ? QList<Topic>{} : result;
}

// Render a clean copy at print resolution. A live screenshot could show held keys,
// a rotated or detached keyboard, or private information on the display.
using KeyImages = QHash<QString, QImage>;
KeyImages illustrate(QWidget* window, const QString& html) {
    KeyImages result;
    QImage artwork;
    auto* body = window->findChild<QWidget*>(QStringLiteral("calculator-body"));
    if (!body)
        return result;
    std::unique_ptr<Faceplate> print;
    if (auto* face = dynamic_cast<Faceplate*>(body)) {
        const auto& skin = face->definition();
        print = std::make_unique<Faceplate>(skin);
        print->resize(skin.canvas.scaled(QSize(820, 1560), Qt::KeepAspectRatio) + QSize(16, 16));
        artwork = QImage(print->size(), QImage::Format_ARGB32_Premultiplied);
        artwork.fill(Qt::transparent);
        print->render(&artwork, QPoint(), QRegion(), QWidget::DrawChildren);
        body = print.get();
    }
    const QRegularExpression key(QStringLiteral("<code>([^<]+)</code>"));
    auto matches = key.globalMatch(html);
    while (matches.hasNext()) {
        const auto id = matches.next().captured(1);
        auto* button = body->findChild<QPushButton*>(QStringLiteral("key-") + id);
        if (!button || result.contains(id) || button->size().isEmpty())
            continue;
        if (!print) {
            result.insert(id, button->grab().toImage());
            continue;
        }
        QImage cap(button->size(), QImage::Format_ARGB32_Premultiplied);
        cap.fill(Qt::transparent);
        QPainter painter(&cap);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        painter.setBrush(Qt::white);
        const auto radius = cap.height() * 0.22;
        painter.drawRoundedRect(QRectF(cap.rect()), radius, radius);
        painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
        painter.drawImage(cap.rect(), artwork, button->geometry());
        painter.end();
        result.insert(id, cap);
    }
    return result;
}

// Several chapters can refer to the same physical key. Qt's sort need
// not be stable, so break ties in reading order for keyword navigation.
class IndexEntry final : public QListWidgetItem {
  public:
    using QListWidgetItem::QListWidgetItem;
    bool operator<(const QListWidgetItem& other) const override {
        const auto order = QString::localeAwareCompare(text(), other.text());
        if (order != 0)
            return order < 0;
        return data(Qt::UserRole).toInt() < other.data(Qt::UserRole).toInt();
    }
};
class IndexRow final : public QStyledItemDelegate {
  public:
    using QStyledItemDelegate::QStyledItemDelegate;
    void initStyleOption(QStyleOptionViewItem* option, const QModelIndex& entry) const override {
        QStyledItemDelegate::initStyleOption(option, entry);
        const auto source = entry.data(Qt::UserRole + 3).toString();
        if (!source.isEmpty())
            option->text += QStringLiteral(" (%1)").arg(source);
    }
};
// Keep the matching word visible even in a narrow sidebar. The tooltip and
// accessibility role retain the full paragraph, including key image labels.
class SearchRow final : public QStyledItemDelegate {
  public:
    using QStyledItemDelegate::QStyledItemDelegate;
    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex&) const override {
        return {100, option.fontMetrics.height() * 2 + 10};
    }
    void paint(QPainter* painter, const QStyleOptionViewItem& option,
               const QModelIndex& entry) const override {
        const bool selected = option.state.testFlag(QStyle::State_Selected);
        const auto fg = option.palette.color(selected ? QPalette::HighlightedText : QPalette::Text);
        const auto bg = option.palette.color(selected ? QPalette::Highlight : QPalette::Base);
        const auto area = option.rect.adjusted(5, 3, -5, -3);
        painter->save();
        painter->fillRect(option.rect, bg);
        painter->setClipRect(area);
        painter->setPen(fg);
        painter->setFont(option.font);
        painter->drawText(
            area, Qt::AlignTop | Qt::AlignLeft,
            option.fontMetrics.elidedText(entry.data().toString(), Qt::ElideRight, area.width()));
        const int at = entry.data(Qt::UserRole + 3).toInt();
        const int length = entry.data(Qt::UserRole + 4).toInt();
        QTextLayout snippet(entry.data(Qt::ToolTipRole).toString(), option.font);
        QTextCharFormat mark;
        mark.setFontWeight(QFont::Bold);
        mark.setForeground(bg);
        mark.setBackground(fg);
        snippet.setFormats({QTextLayout::FormatRange{at, length, mark}});
        snippet.beginLayout();
        auto line = snippet.createLine();
        if (line.isValid()) {
            line.setLineWidth(1e6);
            const auto middle = (line.cursorToX(at) + line.cursorToX(at + length)) / 2;
            const auto shift = qBound(0.0, middle - area.width() / 2,
                                      qMax(0.0, line.naturalTextWidth() - area.width()));
            line.draw(painter, QPointF(area.left() - shift, area.top() + area.height() / 2));
        }
        snippet.endLayout();
        painter->restore();
    }
};

class Manual final : public QDialog {
  public:
    explicit Manual(QWidget* parent) : QDialog(parent, Qt::Window) {
        setObjectName(QStringLiteral("user-manual-dialog"));
        setAttribute(Qt::WA_DeleteOnClose);
        resize(QSize(930, 650).boundedTo(screen()->availableGeometry().size() - QSize(40, 70)));
        auto* layout = new QVBoxLayout(this);
        layout->setContentsMargins(3, 0, 3, 3);
        layout->setSpacing(2);
        auto* tools = new QToolBar(this);
        tools->setObjectName(QStringLiteral("manual-toolbar"));
        tools->setIconSize(QSize(22, 22));
        tools->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
        layout->addWidget(tools);
        const auto tool = [this, tools](QStyle::StandardPixmap icon, const char* name) {
            auto* entry = tools->addAction(style()->standardIcon(icon), QString{});
            entry->setObjectName(QString::fromLatin1(name));
            return entry;
        };
        toggle = tool(QStyle::SP_FileDialogListView, "manual-toggle");
        tools->addSeparator();
        back = tool(QStyle::SP_ArrowBack, "manual-back");
        forward = tool(QStyle::SP_ArrowForward, "manual-forward");
        home = tool(QStyle::SP_DirHomeIcon, "manual-home");
        tools->addSeparator();
        options = tool(QStyle::SP_FileDialogDetailedView, "manual-options");
        auto* menu = new QMenu(tools);
        options->setMenu(menu);
        if (auto* button = qobject_cast<QToolButton*>(tools->widgetForAction(options)))
            button->setPopupMode(QToolButton::InstantPopup);
        find_on_page = menu->addAction(QString{});
        copy = menu->addAction(QString{});
        copy->setEnabled(false);
        menu->addSeparator();
        larger = menu->addAction(QString{});
        larger->setObjectName("manual-zoom-in");
        smaller = menu->addAction(QString{});
        find_on_page->setShortcut(QKeySequence::Find);
        larger->setShortcut(QKeySequence::ZoomIn);
        smaller->setShortcut(QKeySequence::ZoomOut);
        addActions({find_on_page, larger, smaller});
        back->setShortcut(QKeySequence::Back);
        forward->setShortcut(QKeySequence::Forward);

        // The navigation pane, toolbar and splitter use the current Qt platform
        // style. Only the topic itself comes from the compiled Qt Help file.
        auto* splitter = new QSplitter(Qt::Horizontal, this);
        splitter->setObjectName(QStringLiteral("manual-splitter"));
        splitter->setChildrenCollapsible(false);
        layout->addWidget(splitter, 1);
        tabs = new QTabWidget(splitter);
        tabs->setObjectName(QStringLiteral("manual-sidebar"));
        tabs->setMinimumWidth(178);
        tabs->setElideMode(Qt::ElideRight);
        contents = new QTreeWidget(tabs);
        contents->setObjectName(QStringLiteral("manual-contents"));
        contents->setHeaderHidden(true);
        contents->header()->setStretchLastSection(false);
        contents->header()->setSectionResizeMode(QHeaderView::ResizeToContents);
        contents->setIndentation(16);
        contents->setUniformRowHeights(true);
        contents->setIconSize(QSize(16, 16));
        tabs->addTab(contents, QString{});
        const auto add_tab = [this](QLineEdit*& field, QListWidget*& list) {
            auto* tab = new QWidget(tabs);
            auto* column = new QVBoxLayout(tab);
            column->setContentsMargins(5, 6, 5, 5);
            field = new QLineEdit(tab);
            field->setClearButtonEnabled(true);
            list = new QListWidget(tab);
            column->addWidget(field);
            column->addWidget(list, 1);
            tabs->addTab(tab, QString{});
            return column;
        };
        add_tab(keyword, index);
        keyword->setObjectName(QStringLiteral("manual-keyword"));
        index->setItemDelegate(new IndexRow(index));
        index->setObjectName(QStringLiteral("manual-index"));
        auto* column = add_tab(search, hits);
        search->setObjectName(QStringLiteral("manual-search"));
        hits->setObjectName(QStringLiteral("manual-hits"));
        hits->setItemDelegate(new SearchRow(hits));
        hits->setUniformItemSizes(true);
        auto* buttons = new QHBoxLayout;
        previous = new QToolButton(tabs);
        next = new QToolButton(tabs);
        previous->setArrowType(Qt::UpArrow);
        next->setArrowType(Qt::DownArrow);
        count = new QLabel(tabs);
        count->setObjectName("manual-match-count");
        buttons->addWidget(count, 1);
        buttons->addWidget(previous);
        buttons->addWidget(next);
        column->addLayout(buttons);

        reader = new QTextBrowser(splitter);
        reader->setObjectName(QStringLiteral("manual-page"));
        reader->setOpenLinks(false);
        // Only generated topic links can navigate this browser. Keep the
        // native tree, history and search selection on the same page.
        connect(reader, &QTextBrowser::anchorClicked, this, [this](const QUrl& url) {
            if (url.scheme() == "copy-code") {
                bool valid = false;
                const int example_index = url.path().toInt(&valid);
                const auto& snippets = std::as_const(examples)[reader->document()];
                if (valid && example_index >= 0 && example_index < snippets.size()) {
                    QApplication::clipboard()->setText(snippets.at(example_index));
                    QToolTip::showText(QCursor::pos(), ui("Copied"), reader);
                }
                return;
            }
            if (!url.isRelative() || url.path() != url.fileName())
                return;
            for (int i = 0; i < topics.size(); ++i) {
                if (topics.at(i).file == url.fileName()) {
                    const int first = items.at(i)->data(0, Qt::UserRole).toInt();
                    if (url.fragment().startsWith("api-")) {
                        const auto symbol = url.fragment().mid(4);
                        int section = first;
                        for (auto block = documents.at(i)->begin(); block.isValid();
                             block = block.next()) {
                            if (block.blockFormat().headingLevel())
                                section = int(sections.indexOf(block));
                            if ((block.text() == symbol || block.text().startsWith(symbol + '(')) &&
                                !QTextCursor(block).currentTable()) {
                                visit(section, block.position(),
                                      block.position() + int(symbol.size()));
                                return;
                            }
                        }
                    } else if (url.hasFragment()) {
                        for (int j = first + 1;
                             j < sections.size() && sections.at(j).document() == documents.at(i);
                             ++j)
                            if (url.fragment() == QStringLiteral("section-%1").arg(j - first) ||
                                sections.at(j).text().toLower().replace(' ', '-') ==
                                    url.fragment()) {
                                visit(j);
                                return;
                            }
                    }
                    visit(first);
                    return;
                }
            }
        });
        reader->setContextMenuPolicy(Qt::CustomContextMenu);
        connect(reader, &QWidget::customContextMenuRequested, this, [this](const QPoint& point) {
            QMenu context(reader);
            context.addAction(copy);
            context.addAction(ui("Select all"), reader, &QTextBrowser::selectAll);
            context.addSeparator();
            context.addActions({find_on_page, larger, smaller});
            context.exec(reader->viewport()->mapToGlobal(point));
        });
        splitter->setStretchFactor(0, 0);
        splitter->setStretchFactor(1, 1);
        splitter->setSizes({246, 680});
        connect(toggle, &QAction::triggered, this, [this] { show_sidebar(tabs->isHidden()); });
        connect(home, &QAction::triggered, this, [this] { visit(0); });
        connect(back, &QAction::triggered, this, [this] { move_history(-1); });
        connect(forward, &QAction::triggered, this, [this] { move_history(1); });
        connect(copy, &QAction::triggered, reader, &QTextBrowser::copy);
        connect(reader, &QTextBrowser::copyAvailable, copy, &QAction::setEnabled);
        connect(larger, &QAction::triggered, this, [this] { zoom(1); });
        connect(smaller, &QAction::triggered, this, [this] { zoom(-1); });
        connect(contents, &QTreeWidget::itemClicked, this, [this](QTreeWidgetItem* item) {
            if (item)
                visit(item->data(0, Qt::UserRole).toInt());
        });
        connect(contents, &QTreeWidget::itemActivated, this, [this](QTreeWidgetItem* item) {
            if (item)
                visit(item->data(0, Qt::UserRole).toInt());
        });
        connect(reader->verticalScrollBar(), &QScrollBar::valueChanged, this, [this] { follow(); });
        connect(keyword, &QLineEdit::textChanged, this, [this] { filter_index(); });
        const auto visit_term = [this](QListWidgetItem* item) {
            if (!item)
                return;
            visit(item->data(Qt::UserRole).toInt(), item->data(Qt::UserRole + 1).toInt(),
                  item->data(Qt::UserRole + 2).toInt());
        };
        connect(keyword, &QLineEdit::returnPressed, this,
                [this, visit_term] { visit_term(index->currentItem()); });
        connect(index, &QListWidget::itemClicked, this, visit_term);
        connect(index, &QListWidget::itemActivated, this, visit_term);
        connect(find_on_page, &QAction::triggered, this, [this] {
            show_sidebar(true);
            tabs->setCurrentIndex(2);
            search->setFocus();
            search->selectAll();
        });
        connect(search, &QLineEdit::textChanged, this, [this] { search_page(); });
        connect(hits, &QListWidget::currentRowChanged, this, [this](int row) { select_hit(row); });
        const auto revisit = [this](QListWidgetItem* item) { select_hit(hits->row(item)); };
        connect(hits, &QListWidget::itemClicked, this, revisit);
        connect(hits, &QListWidget::itemActivated, this, revisit);
        connect(search, &QLineEdit::returnPressed, this, [this] { find(false); });
        connect(next, &QToolButton::clicked, this, [this] { find(false); });
        connect(previous, &QToolButton::clicked, this, [this] { find(true); });
        connect(new QShortcut(QKeySequence::FindNext, this), &QShortcut::activated, this,
                [this] { find(false); });
        connect(new QShortcut(QKeySequence::FindPrevious, this), &QShortcut::activated, this,
                [this] { find(true); });
        reload();
        reader->setFocus();
    }

    void go_to_language(const QString& id, const QString& symbol) {
        if (id.isEmpty())
            return;
        const int n = id == "e98macro" ? 1 : id == "casio-basic" ? 2 : 3;
        if (auto* item = contents->topLevelItem(n)) {
            item->setExpanded(true);
            tabs->setCurrentIndex(0);
            const int first = item->data(0, Qt::UserRole).toInt();
            const auto* next_book = contents->topLevelItem(n + 1);
            const int end =
                next_book ? next_book->data(0, Qt::UserRole).toInt() : int(sections.size());
            if (!symbol.isEmpty()) {
                const auto matches = index->findItems(symbol, Qt::MatchExactly);
                for (const bool api : {true, false})
                    for (auto* entry : matches) {
                        if (entry->data(Qt::UserRole + 4).toBool() != api)
                            continue;
                        const int section = entry->data(Qt::UserRole).toInt();
                        if (section >= first && section < end) {
                            visit(section, entry->data(Qt::UserRole + 1).toInt(),
                                  entry->data(Qt::UserRole + 2).toInt());
                            return;
                        }
                    }
            }
            visit(first);
        }
    }
    void refresh_skin(bool preserve = true) {
        auto* host = parentWidget();
        while (host && host->parentWidget())
            host = host->parentWidget();
        auto labels = topics.value(0).html;
        static const QRegularExpression key("<kbd>([^<]+)</kbd>");
        for (const auto& topic : std::as_const(topics)) {
            auto matches = key.globalMatch(topic.html);
            while (matches.hasNext())
                labels += QStringLiteral("<code>%1</code>").arg(matches.next().captured(1));
        }
        keys = illustrate(host, labels);
        render_page(preserve);
    }

    void refresh_colors() {
        render_page();
    }

  private:
    QHash<QTextDocument*, QStringList> examples;
    QString python_examples(QTextDocument* doc, const QString& html) {
        static const QRegularExpression sample(
            R"re(<div class="highlight-(python|text)"><pre>(.*?)</pre>\s*</div>)re",
            QRegularExpression::DotMatchesEverythingOption);
        auto matches = sample.globalMatch(html);
        QString result;
        qsizetype last_end = 0;
        const QString language = QStringLiteral("casio-python");
        const auto color = [&](Ink role) { return ink(role, language).name(); };
        auto& list = examples[doc];
        while (matches.hasNext()) {
            const auto match = matches.next();
            result += html.mid(last_end, match.capturedStart() - last_end);
            last_end = match.capturedEnd();
            auto raw = match.captured(2);
            // Reverse exactly the escaping performed by QString::toHtmlEscaped.
            raw.replace("&lt;", "<")
                .replace("&gt;", ">")
                .replace("&quot;", "\"")
                .replace("&amp;", "&");
            CodeHint hint;
            hint.example = raw;
            const auto syntax = match.captured(1) == "python" ? hints::markup(hint, language, true)
                                                              : match.captured(2);
            result +=
                QStringLiteral(
                    "<table width=\"100%\" cellpadding=\"6\" cellspacing=\"0\" bgcolor=\"%1\"><tr>"
                    "<td style=\"border:none;border-left:3px solid %6\"><pre "
                    "style=\"margin:0;color:%2;background-color:%1;%7\">%5</pre></td>"
                    "<td width=\"44\" valign=\"top\" align=\"right\" style=\"border:none\">"
                    "<a style=\"color:%2\" href=\"copy-code:%3\">%4</a></td></tr></table>")
                    .arg(color(Ink::background), color(Ink::text), QString::number(list.size()),
                         ui("Copy").toHtmlEscaped(), syntax, color(Ink::inlay_background),
                         ink_style(Ink::text, language).css());
            list.append(raw);
        }
        return result + html.mid(last_end);
    }

    QTabWidget* tabs;
    QTreeWidget* contents;
    QListWidget *index, *hits;
    QLineEdit *keyword, *search;
    QLabel* count;
    QAction *toggle, *back, *forward, *home, *options, *find_on_page, *copy, *larger, *smaller;
    QToolButton *previous, *next;
    QTextBrowser* reader;
    int size = 10;
    QList<Topic> topics;
    QList<QTreeWidgetItem*> items;
    QList<QTextDocument*> documents;
    KeyImages keys;
    QList<QTextBlock> sections;
    int current_section = 0;
    struct Location {
        int section = 0, from = -1, to = -1;
        int visible = -1, offset = 0, horizontal = 0;
        bool same_target(const Location& other) const {
            return section == other.section && from == other.from && to == other.to;
        }
    };
    QList<Location> history{Location{}};
    int position = 0;

    void show_sidebar(bool visible) {
        tabs->setVisible(visible);
        toggle->setText(visible ? ui("Hide") : ui("Show"));
    }
    int top(int section) const {
        return qRound(reader->document()
                          ->documentLayout()
                          ->blockBoundingRect(sections.at(section))
                          .top()) -
               14;
    }
    void jump(int section) {
        if (section < 0 || section >= sections.size())
            return;
        const QSignalBlocker blocker(contents);
        current_section = section;
        // Keep the chosen heading identifiable when there is too little text
        // below it for the viewer to scroll it all the way to the top.
        const auto& heading = sections.at(section);
        for (int i = 0; i < documents.size(); ++i) {
            if (documents[i] != heading.document())
                continue;
            if (reader->document() != documents[i])
                reader->setDocument(documents[i]);
            for (auto* parent = items.at(i)->parent(); parent; parent = parent->parent())
                parent->setExpanded(true);
            contents->setCurrentItem(items.at(i));
            contents->scrollToItem(items.at(i));
            break;
        }
        auto* scroll = reader->verticalScrollBar();
        if (section && top(section) > scroll->maximum())
            select_text(heading.position(), heading.position() + heading.length() - 1);
        else
            reader->setTextCursor(QTextCursor(heading));
        scroll->setValue(section == 0 ? 0 : top(section));
        back->setEnabled(position > 0);
        forward->setEnabled(position + 1 < history.size());
    }
    void remember_location() {
        if (sections.isEmpty())
            return;
        auto& where = history[position];
        const auto visible = reader->cursorForPosition(QPoint(1, 0));
        where.visible = visible.position();
        where.offset = reader->cursorRect(visible).top();
        where.horizontal = reader->horizontalScrollBar()->value();
    }
    void restore_location() {
        const auto where = history.at(position);
        jump(where.section);
        if (where.from >= 0 && where.to > where.from &&
            where.to < reader->document()->characterCount())
            select_text(where.from, where.to);
        if (where.visible >= 0 && where.visible < reader->document()->characterCount()) {
            auto visible = reader->textCursor();
            visible.setPosition(where.visible);
            auto* bar = reader->verticalScrollBar();
            bar->setValue(bar->value() + reader->cursorRect(visible).top() - where.offset);
            reader->horizontalScrollBar()->setValue(where.horizontal);
        }
    }
    void visit(int section, int from = -1, int to = -1) {
        if (section < 0 || section >= sections.size())
            return;
        const Location where{section, from, to};
        if (!where.same_target(history.at(position))) {
            remember_location();
            history.resize(position + 1);
            history.append(where);
            ++position;
        } else
            history[position] = where;
        restore_location();
    }
    void move_history(int step) {
        const int target = position + step;
        if (target >= 0 && target < history.size()) {
            remember_location();
            position = target;
            restore_location();
        }
    }
    void follow() {
        if (sections.isEmpty() || contents->signalsBlocked())
            return;
        auto* bar = reader->verticalScrollBar();
        int section = 0;
        while (section < sections.size() && sections[section].document() != reader->document())
            ++section;
        if (section >= sections.size())
            return;
        while (section + 1 < sections.size() &&
               sections[section + 1].document() == reader->document() &&
               (top(section + 1) <= bar->value() ||
                (bar->value() > 0 && bar->value() == bar->maximum())))
            ++section;
        const QSignalBlocker blocker(contents);
        current_section = section;
    }
    void filter_index() {
        // Platform collation can place "Example and execution trace"
        // before the EXE key. Prefer an exact term, then a prefix, before
        // considering substring matches in the displayed sort order.
        QListWidgetItem* best = nullptr;
        int best_rank = 3;
        const auto query = keyword->text().trimmed();
        for (int i = 0; i < index->count(); ++i) {
            auto* item = index->item(i);
            const auto label = item->text();
            const auto offset = label.indexOf(query, 0, Qt::CaseInsensitive);
            item->setHidden(offset < 0);
            if (offset < 0)
                continue;
            const int rank = offset > 0 ? 2 : label.size() == query.size() ? 0 : 1;
            if (rank < best_rank) {
                best = item;
                best_rank = rank;
            }
        }
        index->setCurrentItem(best);
    }
    void build_index() {
        index->clear();
        QHash<QString, QList<QListWidgetItem*>> entries;
        int topic = 0;
        for (auto* doc : documents)
            for (auto block = doc->begin(); block.isValid(); block = block.next()) {
                // Table headers are visually bold but carry no index terms.
                if (auto* table = QTextCursor(block).currentTable();
                    table && table->cellAt(block.position()).row() == 0)
                    continue;
                const bool heading = block.blockFormat().headingLevel() > 0;
                if (heading)
                    topic = int(sections.indexOf(block));
                const auto add_term = [&](const QString& term, int from, int to, bool api = false) {
                    const auto text = term.trimmed();
                    if (text.isEmpty())
                        return;
                    auto& group = entries[text];
                    const bool repeat =
                        !group.isEmpty() && group.back()->data(Qt::UserRole).toInt() == topic;
                    if (repeat && !api)
                        return;
                    if (!repeat)
                        group.append(new IndexEntry(text, index));
                    auto* entry = group.back();
                    entry->setData(Qt::UserRole + 4, api);
                    entry->setData(Qt::UserRole, topic);
                    entry->setData(Qt::UserRole + 1, from);
                    entry->setData(Qt::UserRole + 2, to);
                    entry->setToolTip(text);
                };
                // Fragments are formatting runs, including those introduced by font
                // fallback or anchors. None of those boundaries splits a term.
                if (heading) {
                    add_term(block.text(), block.position(), block.position() + block.length() - 1);
                    continue;
                }
                static const QRegularExpression signature(R"(^([A-Za-z_][\w.]*)\()");
                const auto match = signature.match(block.text());
                if (match.hasMatch() && !QTextCursor(block).currentTable() &&
                    block.begin().fragment().charFormat().fontWeight() >= QFont::Bold) {
                    add_term(match.captured(1), block.position(),
                             block.position() + int(match.capturedLength(1)), true);
                    continue;
                }
                QString bold;
                int start = 0;
                for (auto it = block.begin(); !it.atEnd(); ++it) {
                    const auto part = it.fragment();
                    const auto fmt = part.charFormat();
                    if (!fmt.isImageFormat() && fmt.fontWeight() >= QFont::Bold) {
                        if (bold.isEmpty())
                            start = part.position();
                        bold += part.text();
                        continue;
                    }
                    add_term(bold, start, part.position());
                    bold.clear();
                    if (fmt.isImageFormat())
                        add_term(fmt.toImageFormat().name().mid(4), part.position(),
                                 part.position() + 1);
                }
                add_term(bold, start, block.position() + block.length() - 1);
            }
        for (const auto& group : std::as_const(entries)) {
            if (group.size() < 2)
                continue;
            for (auto* entry : group) {
                const auto& section = sections.at(entry->data(Qt::UserRole).toInt());
                const auto title = section.document()->begin().text();
                entry->setData(Qt::UserRole + 3, title);
                entry->setToolTip(title + QStringLiteral(" / ") + section.text());
            }
        }
        index->sortItems();
        filter_index();
    }

    // Image labels participate in search. Keep actual cursor positions for
    // highlighting a key as one object, even when its name spans several letters.
    void search_page() {
        const QSignalBlocker block_hits(hits);
        hits->clear();
        const auto needle = search->text().trimmed();
        int topic = 0;
        QString manual;
        for (int page = 0; page < documents.size() && !sections.isEmpty() && !needle.isEmpty();
             ++page) {
            const auto* doc = documents.at(page);
            if (topics.at(page).parent < 0)
                manual = topics.at(page).file.startsWith("python")  ? "Python"
                         : topics.at(page).file.startsWith("basic") ? "CASIO BASIC"
                         : topics.at(page).file.startsWith("macro") ? "E98MACRO"
                                                                    : "Emu98";
            for (auto block = doc->begin(); block.isValid(); block = block.next()) {
                if (block.blockFormat().headingLevel())
                    topic = int(sections.indexOf(block));
                QString text;
                QList<int> map;
                for (auto it = block.begin(); !it.atEnd(); ++it) {
                    const auto part = it.fragment();
                    if (part.charFormat().isImageFormat()) {
                        text += part.charFormat().toImageFormat().name().mid(4);
                        while (map.size() < text.size())
                            map.append(part.position());
                    } else {
                        text += part.text();
                        for (int i = 0; i < part.length(); ++i)
                            map.append(part.position() + i);
                    }
                }
                qsizetype start = 0;
                while ((start = text.indexOf(needle, start, Qt::CaseInsensitive)) >= 0) {
                    const auto title = sections.at(topic).text();
                    const auto label = manual + " · " + title;
                    auto* result = new QListWidgetItem(label, hits);
                    result->setData(Qt::UserRole, map.at(start));
                    result->setData(Qt::UserRole + 1, map.at(start + needle.size() - 1) + 1);
                    result->setData(Qt::UserRole + 2, topic);
                    result->setData(Qt::UserRole + 3, int(start));
                    result->setData(Qt::UserRole + 4, int(needle.size()));
                    result->setData(Qt::AccessibleTextRole, label + "  " + text);
                    result->setToolTip(text);
                    start += needle.size();
                }
            }
        }
        count->setText(needle.isEmpty() ? QString{}
                       : hits->count()  ? QString::number(hits->count())
                                        : ui("No matches"));
        previous->setEnabled(hits->count() > 0);
        next->setEnabled(hits->count() > 0);
    }
    void select_text(int from, int to) {
        auto cursor = reader->textCursor();
        cursor.setPosition(from);
        cursor.setPosition(to, QTextCursor::KeepAnchor);
        reader->setTextCursor(cursor);
        reader->ensureCursorVisible();
    }
    void select_hit(int row) {
        auto* entry = hits->item(row);
        if (!entry)
            return;
        visit(entry->data(Qt::UserRole + 2).toInt(), entry->data(Qt::UserRole).toInt(),
              entry->data(Qt::UserRole + 1).toInt());
        count->setText(QStringLiteral("%1 / %2").arg(row + 1).arg(hits->count()));
    }
    void find(bool reverse) {
        if (!hits->count()) {
            find_on_page->trigger();
            return;
        }
        const auto n = hits->count();
        const auto row = hits->currentRow();
        const int target = reverse ? (row <= 0 ? n - 1 : row - 1) : (row + 1) % n;
        if (row == target)
            select_hit(row);
        else
            hits->setCurrentRow(target);
    }
    void zoom(int delta) {
        size = qBound(8, size + delta, 20);
        smaller->setEnabled(size > 8);
        larger->setEnabled(size < 20);
        render_page();
    }
    void render_page(bool preserve = true) {
        const int selected = current_section;
        const int prior_row = preserve ? hits->currentRow() : -1;
        const bool restoring = preserve && !sections.isEmpty();
        const bool has_selection = reader->textCursor().hasSelection();
        const bool visible = reader->viewport()->rect().intersects(reader->cursorRect());
        if (restoring)
            remember_location();
        const QSignalBlocker blocker(contents);
        QSet<int> expanded;
        for (int i = 0; i < items.size(); ++i)
            if (items.at(i)->isExpanded())
                expanded.insert(i);
        examples.clear();
        contents->clear();
        items.clear();
        sections.clear();
        current_section = 0;
        while (documents.size() < topics.size())
            documents.append(new QTextDocument(this));
        for (int pageNumber = 0; pageNumber < topics.size(); ++pageNumber) {
            auto* doc = documents[pageNumber];
            doc->setDocumentMargin(14);
            QFont body = font();
            body.setPointSize(size);
            doc->setDefaultFont(body);
            const bool dark = reader->palette().base().color().lightness() < 128;
            doc->setDefaultStyleSheet(
                QStringLiteral("h1 { font-size:%1pt; color:%3; margin:0px 0px 8px; }"
                               "h2 { font-size:%2pt; color:%3; margin:16px 0px 5px; }"
                               "p { line-height:135%; margin:7px 0px; }"
                               "a { color:%4; text-decoration:underline; }"
                               "code { color:%5; }"
                               "pre { background-color:%6; margin:8px 0px; }"
                               "th { background-color:%7; color:%3; }"
                               "td,th { border:1px solid %8; }")
                    .arg(size + 5)
                    .arg(size + 2)
                    .arg(dark ? "#c8def7" : "#203c5a", dark ? "#83c9ff" : "#0058a3",
                         dark ? "#a1d8b9" : "#075637", dark ? "#262e36" : "#f1f4f7",
                         dark ? "#303f50" : "#e3ebf4", dark ? "#526070" : "#c9d2db"));
            auto rich = topics.at(pageNumber).html;
            if (pageNumber > 0 && !topics.at(pageNumber).file.startsWith("python"))
                rich.replace(QStringLiteral("<code>EXE</code>"), QStringLiteral("<kbd>EXE</kbd>"));
            if (pageNumber == 0 || rich.contains("<kbd>"))
                for (auto it = keys.cbegin(); it != keys.cend(); ++it) {
                    const auto url = QStringLiteral("key:") + it.key();
                    const auto& image = it.value();
                    const int h = qRound(2.1 * size);
                    const int w = qRound(h * double(image.width()) / image.height());
                    auto key = image.scaled(QSize(w, h) * devicePixelRatioF(),
                                            Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
                    key.setDevicePixelRatio(devicePixelRatioF());
                    doc->addResource(QTextDocument::ImageResource, QUrl(url), key);
                    rich.replace(
                        (pageNumber == 0 ? QStringLiteral("<code>%1</code>")
                                         : QStringLiteral("<kbd>%1</kbd>"))
                            .arg(it.key()),
                        QStringLiteral("<img alt=\"%1\" src=\"%2\" width=\"%3\" height=\"%4\" "
                                       "style=\"vertical-align:middle\" />")
                            .arg(it.key(), url)
                            .arg(w)
                            .arg(h));
                }
            if (topics.at(pageNumber).file.startsWith("python")) {
                doc->setDefaultStyleSheet(
                    doc->defaultStyleSheet() +
                    QStringLiteral(
                        "p.toc-entry{margin:9px 0px 3px;font-weight:bold;}"
                        "p.toc-child{margin:2px 0px 2px 24px;}"
                        "dt{margin-top:14px;font-size:105%;font-weight:bold;}"
                        "dd{margin-left:24px;}p.admonition{margin:10px 0px 10px 18px;}"));
                rich = python_examples(doc, rich);
            }
            doc->setHtml(rich);

            for (auto block = doc->begin(); block.isValid(); block = block.next()) {
                const int level = block.blockFormat().headingLevel();
                if (!level)
                    continue;
                // The TOC describes help pages. Headings remain targets for the
                // index, search and navigation history within the current page.
                if (level == 1) {
                    const int parent = topics.at(pageNumber).parent;
                    auto* page = parent < 0 ? new QTreeWidgetItem(contents)
                                            : new QTreeWidgetItem(items.at(parent));
                    items.append(page);
                    const bool category = pageNumber + 1 < topics.size() &&
                                          topics.at(pageNumber + 1).parent == pageNumber;
                    static const auto chapterIcon = topic_icon(true), pageIcon = topic_icon(false);
                    page->setIcon(0, category ? chapterIcon : pageIcon);
                    page->setExpanded(expanded.contains(pageNumber));
                    page->setText(0, block.text());
                    page->setToolTip(0, block.text());
                    page->setData(0, Qt::UserRole, int(sections.size()));
                }
                sections.append(block);
            }
        }
        if (sections.isEmpty()) {
            reader->setPlainText(ui("The user manual could not be loaded."));
            index->clear();
            search_page();
            back->setEnabled(false);
            forward->setEnabled(false);
            return;
        }
        contents->setRootIsDecorated(true);
        build_index();
        search_page();
        if (restoring) {
            restore_location();
            if (auto* hit = hits->item(prior_row)) {
                const QSignalBlocker block_hits(hits);
                hits->setCurrentRow(prior_row);
                count->setText(QStringLiteral("%1 / %2").arg(prior_row + 1).arg(hits->count()));
                if (visible && has_selection &&
                    history.at(position).section == hit->data(Qt::UserRole + 2).toInt() &&
                    history.at(position).from == hit->data(Qt::UserRole).toInt())
                    reader->ensureCursorVisible();
            }
        } else
            jump(qMin(selected, int(sections.size()) - 1));
    }
    void reload() {
        auto f = QApplication::font();
        if (active_language() == QStringLiteral("zh_CN"))
            f.setFamilies({QStringLiteral("Microsoft YaHei UI"), QStringLiteral("PingFang SC"),
                           QStringLiteral("Noto Sans CJK SC"), QStringLiteral("Source Han Sans SC"),
                           f.family()});
        setFont(f);
        setWindowTitle(ui("User manual") + QStringLiteral(" - Emu98"));
        show_sidebar(!tabs->isHidden());
        back->setText(ui("Go back"));
        forward->setText(ui("Go forward"));
        home->setText(ui("Home"));
        options->setText(ui("Options"));
        find_on_page->setText(ui("Search"));
        copy->setText(ui("Copy"));
        larger->setText(ui("Zoom in"));
        smaller->setText(ui("Zoom out"));
        tabs->setTabText(0, ui("Contents"));
        tabs->setTabText(1, ui("Index"));
        tabs->setTabText(2, ui("Search"));
        contents->setAccessibleName(ui("Contents"));
        keyword->setPlaceholderText(ui("Keyword"));
        keyword->setAccessibleName(ui("Keyword"));
        search->setPlaceholderText(ui("Search"));
        search->setAccessibleName(ui("Search"));
        previous->setToolTip(ui("Previous match"));
        next->setToolTip(ui("Next match"));
        previous->setAccessibleName(previous->toolTip());
        next->setAccessibleName(next->toolTip());
        const auto loaded = pages(active_language());
        if (loaded.size() != topics.size()) {
            history = {Location{}};
            position = 0;
            current_section = 0;
        }
        const bool preserve = !topics.isEmpty() && loaded.size() == topics.size() &&
                              topics.first().file == loaded.first().file;
        if (!preserve)
            for (auto& location : history)
                location = Location{location.section}; // Only section numbers survive translation.
        topics = loaded;
        refresh_skin(preserve);
    }
    void changeEvent(QEvent* event) override {
        QDialog::changeEvent(event);
        if (event->type() == QEvent::LanguageChange || event->type() == QEvent::PaletteChange)
            reload();
    }
};
} // namespace

void update_manual_colors() {
    for (auto* widget : QApplication::topLevelWidgets())
        if (auto* manual = dynamic_cast<Manual*>(widget))
            manual->refresh_colors();
}

void update_manual_skin(QWidget* parent) {
    auto* dialog = parent->findChild<QDialog*>(QStringLiteral("user-manual-dialog"));
    if (auto* manual = dynamic_cast<Manual*>(dialog))
        manual->refresh_skin();
}

void show_manual(QWidget* parent, const QString& topic, const QString& symbol) {
    auto* dialog = parent->findChild<QDialog*>(QStringLiteral("user-manual-dialog"));
    if (!dialog)
        dialog = new Manual(parent);
    if (auto* manual = dynamic_cast<Manual*>(dialog))
        manual->go_to_language(topic, symbol);
    dialog->showNormal();
    dialog->raise();
    dialog->activateWindow();
}
} // namespace emu98::desktop
