#include "desktop_shell.hpp"
#include "manual.hpp"
#include "pixel_scaling.hpp"
#include "emu98/program_source.hpp"
#include <QWheelEvent>
#include "workbench.hpp"
#include <QMouseEvent>
#include <QHelpEvent>
#include <QTextFrame>
#include <QToolButton>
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
#include <QScrollArea>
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
#include <QMimeData>
#include "search_icons.hpp"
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
    QHash<QString, QImage> screenshots;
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
            Topic topic{file, html, parent, {}};
            static const QRegularExpression screenshot(
                R"re(<img src="(images/[-a-zA-Z0-9_.]+\.png)")re");
            auto illustrations = screenshot.globalMatch(html);
            while (illustrations.hasNext()) {
                const auto path_in_book = illustrations.next().captured(1);
                const auto image = QImage::fromData(read(path_in_book), "PNG");
                if (!image.isNull())
                    topic.screenshots.insert(path_in_book, image);
            }
            result.append(std::move(topic));
        } else if (toc.isEndElement() && !parents.isEmpty())
            parents.removeLast();
    }
    return toc.hasError() ? QList<Topic>{} : result;
}

// Render a clean copy at print resolution. A live screenshot could show held keys,
// a rotated or detached keyboard, or private information on the display.
using KeyImages = QHash<QString, QImage>;
KeyImages illustrate(QWidget* window) {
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
    for (auto* button : body->findChildren<QPushButton*>()) {
        if (!button->objectName().startsWith("key-") || button->size().isEmpty())
            continue;
        const auto id = button->objectName().mid(4);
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
        const auto mask = print->key_outline(button);
        if (mask.isEmpty())
            continue;
        painter.drawPath(mask);
        painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
        painter.drawImage(cap.rect(), artwork, button->geometry());
        painter.end();
        result.insert(id, cap);
    }
    return result;
}

// Model illustrations refer to the named machine, even if a different skin
// is selected. Only the shipped catalog can supply a faceplate.
QImage model_portrait(const QString& name) {
    for (const auto& entry : builtin_skins()) {
        if (name != QString::fromUtf8(entry.menu_model))
            continue;
        try {
            const auto skin = load_skin(QString::fromUtf8(entry.path));
            Faceplate face(skin);
            LcdPalette colors;
            colors.foreground = QColor(skin.lcd_on);
            colors.background = QColor(skin.lcd_off);
            face.attach_lcd(preview_lcd(skin, {}, colors, 0, &face));
            face.resize(face.sizeHint());
            QImage art(face.size(), QImage::Format_ARGB32_Premultiplied);
            art.fill(Qt::transparent);
            face.render(&art, QPoint(), QRegion(), QWidget::DrawChildren);
            return art;
        } catch (const std::exception&) {
            // A missing optional skin leaves the model name readable.
        }
    }
    return {};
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
        const auto base = option.palette.color(QPalette::Base);
        const bool dark = base.lightness() < 128;
        const auto bg = selected ? QColor(dark ? "#23415e" : "#dcecff") : base;
        const auto area = option.rect.adjusted(5, 3, -5, -3);
        painter->save();
        painter->fillRect(option.rect, bg);
        painter->setClipRect(area);
        painter->setPen(QColor(dark ? "#a6d4ff" : "#16447b"));
        auto title = option.font;
        title.setBold(true);
        painter->setFont(title);
        painter->drawText(
            area, Qt::AlignTop | Qt::AlignLeft,
            QFontMetrics(title).elidedText(entry.data().toString(), Qt::ElideRight, area.width()));
        const int at = entry.data(Qt::UserRole + 3).toInt();
        const int length = entry.data(Qt::UserRole + 4).toInt();
        QTextLayout snippet(entry.data(Qt::ToolTipRole).toString(), option.font);
        QTextCharFormat mark;
        mark.setFontWeight(QFont::Bold);
        painter->setPen(QColor(dark ? "#d7dce2" : "#424b56"));
        mark.setForeground(QColor("#252218"));
        mark.setBackground(QColor("#ffea74"));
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

class ManualReader final : public QTextBrowser {
  public:
    using QTextBrowser::QTextBrowser;

  protected:
    QMimeData* createMimeDataFromSelection() const override {
        auto* selection_mime = QTextBrowser::createMimeDataFromSelection();
        if (!selection_mime)
            return nullptr;
        const auto selection = textCursor();
        auto text = selection_mime->text();
        if (!text.contains(QChar::ObjectReplacementCharacter))
            return selection_mime;
        qsizetype offset = 0;
        const int end = selection.selectionEnd();
        for (auto block = document()->findBlock(selection.selectionStart());
             block.isValid() && block.position() < end; block = block.next()) {
            for (auto it = block.begin(); !it.atEnd(); ++it) {
                const auto fragment = it.fragment();
                if (!fragment.charFormat().isImageFormat() ||
                    fragment.position() + fragment.length() <= selection.selectionStart() ||
                    fragment.position() >= end)
                    continue;
                const auto name = fragment.charFormat().toImageFormat().name();
                const auto alt =
                    name.startsWith("key:")
                        ? name.mid(4)
                        : fragment.charFormat().stringProperty(QTextFormat::ImageAltText);
                const auto first = qMax(fragment.position(), selection.selectionStart());
                const auto last = qMin(fragment.position() + fragment.length(), end);
                for (int pos = first; pos < last; ++pos) {
                    offset = text.indexOf(QChar::ObjectReplacementCharacter, offset);
                    if (offset < 0)
                        return selection_mime;
                    text.replace(offset, 1, alt);
                    offset += alt.size();
                }
            }
        }
        selection_mime->setText(text);
        return selection_mime;
    }
};

class Manual final : public QDialog {
  public:
    explicit Manual(QWidget* parent) : QDialog(parent, Qt::Window) {
        setObjectName(QStringLiteral("user-manual-dialog"));
        setAttribute(Qt::WA_DeleteOnClose);
        size_desktop_window(*this, {650, 430}, {1100, 750});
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
        smaller->setObjectName("manual-zoom-out");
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
        previous->setIcon(search_chevron(palette(), Qt::UpArrow));
        next->setIcon(search_chevron(palette(), Qt::DownArrow));
        count = new QLabel(tabs);
        count->setObjectName("manual-match-count");
        buttons->addWidget(count, 1);
        buttons->addWidget(previous);
        buttons->addWidget(next);
        column->addLayout(buttons);

        reader = new ManualReader(splitter);
        reader->setObjectName(QStringLiteral("manual-page"));
        reader->setOpenLinks(false);
        auto* surface = reader->viewport();
        surface->setMouseTracking(true);
        surface->installEventFilter(this);
        snippet_actions = new QWidget(surface);
        snippet_actions->setObjectName("manual-code-actions");
        auto* actions = new QHBoxLayout(snippet_actions);
        actions->setContentsMargins(1, 1, 1, 1);
        actions->setSpacing(2);
        const auto code_tool = [&](const char* name, ToolIcon icon) {
            auto* button = new QToolButton(snippet_actions);
            button->setObjectName(QString::fromLatin1(name));
            button->setIcon(editor_icon(palette(), icon));
            button->setAutoRaise(true);
            actions->addWidget(button);
            return button;
        };
        copy_snippet = code_tool("manual-copy-code", ToolIcon::copy);
        open_snippet = code_tool("manual-open-code", ToolIcon::program);
        connect(copy_snippet, &QToolButton::clicked, this, [this] {
            QApplication::clipboard()->setText(current_snippet);
            QToolTip::showText(QCursor::pos(), ui("Copied"), copy_snippet);
        });
        connect(open_snippet, &QToolButton::clicked, this, [this] {
            if (auto* owner = calculator())
                owner->open_program_editor("untitled:" + snippet_language, current_snippet);
        });
        snippet_actions->hide();
        connect(reader->verticalScrollBar(), &QScrollBar::valueChanged, snippet_actions,
                &QWidget::hide);
        connect(reader->horizontalScrollBar(), &QScrollBar::valueChanged, snippet_actions,
                &QWidget::hide);
        // Only generated topic links can navigate this browser. Keep the
        // native tree, history and search selection on the same page.
        connect(reader, &QTextBrowser::anchorClicked, this, [this](const QUrl& url) {
            if (url.scheme() == QStringLiteral("figure")) {
                for (const auto& figure : figures.value(reader->document()))
                    if (figure.selection.charFormat().toImageFormat().name() == url.path()) {
                        open_screenshot(figure);
                        break;
                    }
                return;
            }
            if (!url.isRelative() || url.path() != url.fileName())
                return;
            for (int i = 0; i < topics.size(); ++i) {
                if (url.path().isEmpty() && documents.at(i) == reader->document()) {
                    // Footnotes and their return links are local to this page.
                    int section = items.at(i)->data(0, Qt::UserRole).toInt();
                    for (auto block = documents.at(i)->begin(); block.isValid();
                         block = block.next()) {
                        if (block.blockFormat().headingLevel())
                            section = int(sections.indexOf(block));
                        for (auto it = block.begin(); !it.atEnd(); ++it) {
                            const auto fragment = it.fragment();
                            if (fragment.charFormat().anchorNames().contains(url.fragment())) {
                                // Qt places a named anchor only on the first character.
                                // Select the whole bracketed number and bring its text into view.
                                const auto end = block.text().indexOf(']', fragment.position() -
                                                                               block.position());
                                visit(section, fragment.position(),
                                      end < 0 ? fragment.position() + fragment.length()
                                              : block.position() + int(end) + 1);
                                reader->scrollToAnchor(url.fragment());
                                return;
                            }
                        }
                    }
                    return;
                }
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
        splitter->setSizes({246, 820});
        connect(toggle, &QAction::triggered, this, [this] { show_sidebar(tabs->isHidden()); });
        connect(home, &QAction::triggered, this, [this] { visit(0); });
        connect(back, &QAction::triggered, this, [this] { move_history(-1); });
        connect(forward, &QAction::triggered, this, [this] { move_history(1); });
        connect(copy, &QAction::triggered, reader, &QTextBrowser::copy);
        connect(reader, &QTextBrowser::copyAvailable, copy, &QAction::setEnabled);
        connect(larger, &QAction::triggered, this, [this] { zoom(1); });
        connect(smaller, &QAction::triggered, this, [this] { zoom(-1); });
        connect(contents, &QTreeWidget::itemClicked, this, [this](QTreeWidgetItem* item) {
            if (item && item != outline_group)
                visit(item->data(0, Qt::UserRole).toInt());
        });
        connect(contents, &QTreeWidget::itemActivated, this, [this](QTreeWidgetItem* item) {
            if (item && item != outline_group)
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
        const int n = id == "lua" ? 1 : id == "casio-basic" ? 2 : 3;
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
        keys = skin_key_images(parentWidget());
        tips.clear();
        if (auto* owner = calculator()) {
            glyphs = owner->current_program_font();
            for (const auto* button : owner->findChildren<QPushButton*>())
                if (button->objectName().startsWith("key-"))
                    tips.insert(button->objectName().mid(4), button->toolTip());
        }
        render_page(preserve);
    }

    void refresh_colors() {
        render_page();
    }

  private:
    CalculatorWindow* calculator() const {
        for (auto* w = parentWidget(); w; w = w->parentWidget())
            if (auto* owner = dynamic_cast<CalculatorWindow*>(w))
                return owner;
        return nullptr;
    }
    struct Example {
        QString source;
        QString language;
    };
    QHash<QTextDocument*, QList<Example>> examples;
    QHash<QString, QString> tips;
    QWidget* snippet_actions = nullptr;
    QToolButton *copy_snippet = nullptr, *open_snippet = nullptr;
    QString current_snippet, snippet_language;
    int wheel_delta = 0;
    ProgramFont glyphs;
    QSet<QString> rendered_cells;
    struct Figure {
        QTextCursor selection;
        QImage original;
    };
    QHash<QTextDocument*, QList<Figure>> figures;
    QHash<QString, QImage> portraits;
    void insert_models(QTextDocument* doc, QString& rich) {
        static const QRegularExpression tag(R"(<span class="model">([^<]+)</span>)");
        auto matches = tag.globalMatch(rich);
        while (matches.hasNext()) {
            const auto match = matches.next();
            const auto model = match.captured(1);
            if (!portraits.contains(model))
                portraits.insert(model, model_portrait(model));
            const auto image = portraits.value(model);
            if (image.isNull())
                continue;
            const QString url = QStringLiteral("model:") + model;
            const QSize logical = image.size().scaled(4 * size, 3 * size, Qt::KeepAspectRatio);
            auto thumbnail = image.scaled(logical * devicePixelRatioF(), Qt::IgnoreAspectRatio,
                                          Qt::SmoothTransformation);
            thumbnail.setDevicePixelRatio(devicePixelRatioF());
            doc->addResource(QTextDocument::ImageResource, QUrl(url), thumbnail);
            rich.replace(match.captured(),
                         QStringLiteral("<img alt=\"\" src=\"%1\" width=\"%2\" height=\"%3\" "
                                        "style=\"vertical-align:middle\" />&nbsp;%4")
                             .arg(url)
                             .arg(logical.width())
                             .arg(logical.height())
                             .arg(model));
        }
    }
    void open_screenshot(const Figure& figure) {
        auto* dialog = new QDialog(this);
        dialog->setAttribute(Qt::WA_DeleteOnClose);
        dialog->setObjectName(QStringLiteral("manual-figure"));
        const auto alt =
            figure.selection.charFormat().property(QTextFormat::ImageAltText).toString();
        dialog->setWindowTitle(alt);
        auto* layout = new QVBoxLayout(dialog);
        layout->setContentsMargins(0, 0, 0, 0);
        auto* area = new QScrollArea(dialog);
        area->setAlignment(Qt::AlignCenter);
        area->setFrameShape(QFrame::NoFrame);
        auto* label = new QLabel;
        auto pixels = QPixmap::fromImage(figure.original);
        pixels.setDevicePixelRatio(devicePixelRatioF());
        label->setPixmap(pixels);
        label->adjustSize();
        area->setWidget(label);
        layout->addWidget(area);
        dialog->resize(
            label->size().boundedTo(screen()->availableGeometry().size() - QSize(48, 90)));
        dialog->open();
    }
    QRect text_column() const {
        // setHtml can import margins into the root frame independently of
        // documentMargin(). Use the title's actual inset on both sides.
        const int inset = qCeil(reader->document()
                                    ->documentLayout()
                                    ->blockBoundingRect(reader->document()->begin())
                                    .left());
        return reader->viewport()->rect().adjusted(inset, 0, -inset, 0);
    }
    void fit_screenshots() {
        auto* doc = reader->document();
        if (!figures.contains(doc))
            return;
        const int available = std::max(1, text_column().width() - 4);
        for (const auto& figure : figures.value(doc)) {
            auto cursor = figure.selection;
            auto format = cursor.charFormat().toImageFormat();
            // Each illustration is captured at 2x. Resample once, from the
            // original into device pixels, including fractional desktop scales.
            const int w = std::min(available, figure.original.width() / 2);
            const auto dpr = reader->devicePixelRatioF();
            constexpr int density = QTextFormat::UserProperty + 1;
            if (format.width() != w || format.property(density).toReal() != dpr) {
                auto image = figure.original.scaledToWidth(qMax(1, qRound(w * dpr)),
                                                           Qt::SmoothTransformation);
                image.setDevicePixelRatio(dpr);
                doc->addResource(QTextDocument::ImageResource, QUrl(format.name()), image);
                format.setProperty(density, dpr);
                format.setWidth(w);
                format.setHeight(image.height() / dpr);
                cursor.setCharFormat(format);
            }
        }
    }
    QPoint scroll_offset() const {
        return {reader->horizontalScrollBar()->value(), reader->verticalScrollBar()->value()};
    }
    void hover_code(QPoint point) {
        auto* doc = reader->document();
        const auto it = examples.constFind(doc);
        if (it != examples.cend()) {
            qsizetype i = 0;
            for (auto* frame : doc->rootFrame()->childFrames()) {
                const auto* table = qobject_cast<const QTextTable*>(frame);
                if (!table || table->rows() != 1 || table->columns() != 2 ||
                    table->format().cellPadding() != 6)
                    continue;
                if (i >= it.value().size())
                    break;
                const auto& entry = it.value().at(i++);
                const auto rect = doc->documentLayout()
                                      ->frameBoundingRect(frame)
                                      .translated(-scroll_offset())
                                      .toAlignedRect();
                if (!rect.contains(point))
                    continue;
                current_snippet = entry.source;
                snippet_language = entry.language;
                open_snippet->setVisible(!snippet_language.isEmpty());
                snippet_actions->layout()->activate();
                snippet_actions->adjustSize();
                // Long lines can extend the table beyond the visible text column.
                const auto bounds = text_column().intersected(rect).adjusted(5, 1, -5, -1);
                if (bounds.width() < snippet_actions->width() ||
                    bounds.height() < snippet_actions->height())
                    break;
                snippet_actions->move(
                    bounds.right() + 1 - snippet_actions->width(),
                    bounds.top() + std::min(3, (bounds.height() - snippet_actions->height()) / 2));
                snippet_actions->show();
                snippet_actions->raise();
                return;
            }
        }
        snippet_actions->hide();
    }
    bool eventFilter(QObject* watched, QEvent* event) override {
        if (reader && watched == reader->viewport() && snippet_actions) {
            // QTextBrowser's built-in Ctrl+wheel changes font sizes only. Use
            // the same path as the zoom actions so images stay in proportion.
            if (event->type() == QEvent::Wheel) {
                auto* wheel = static_cast<QWheelEvent*>(event);
                if (wheel->modifiers().testFlag(Qt::ControlModifier)) {
                    wheel_delta += wheel->angleDelta().y();
                    const int steps = wheel_delta / 120;
                    wheel_delta %= 120;
                    if (steps)
                        zoom(steps);
                    wheel->accept();
                    return true;
                }
            }
            if (event->type() == QEvent::ToolTip) {
                auto* help = static_cast<QHelpEvent*>(event);
                auto* doc = reader->document();
                const int pos =
                    doc->documentLayout()->hitTest(help->pos() + scroll_offset(), Qt::ExactHit);
                if (pos >= 0 && doc->characterAt(pos) == QChar::ObjectReplacementCharacter) {
                    QTextCursor c(doc);
                    c.setPosition(pos);
                    c.movePosition(QTextCursor::NextCharacter, QTextCursor::KeepAnchor);
                    const auto url = c.charFormat().toImageFormat().name();
                    if (url.startsWith("model:")) {
                        QToolTip::showText(help->globalPos(), url.mid(6), reader->viewport());
                        return true;
                    }
                    if (!url.startsWith("key:"))
                        return QDialog::eventFilter(watched, event);
                    const auto id = url.mid(4);
                    auto tip = tips.value(id);
                    if (tip.isEmpty())
                        tip = id;
                    QToolTip::showText(help->globalPos(), tip, reader->viewport());
                    return true;
                }
            }
            if (event->type() == QEvent::Resize
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
                || event->type() == QEvent::DevicePixelRatioChange
#endif
            )
                fit_screenshots();
            if (event->type() == QEvent::MouseMove)
                hover_code(static_cast<QMouseEvent*>(event)->position().toPoint());
            else if (event->type() == QEvent::Leave || event->type() == QEvent::Resize)
                snippet_actions->hide();
        }
        return QDialog::eventFilter(watched, event);
    }
    // Native glyphs come from the currently loaded image. Preserve the spelling
    // of each source token in alt text for copy and search (e.g. "->" is one cell).
    QString basic_cells(QTextDocument* doc, const QString& source, const QColor& ink_color) {
        QString result;
        const auto cell = [&](u16 code, const QString& spelling) {
            const auto columns = glyphs.columns(code);
            if (columns.empty())
                return false;
            const auto name =
                QStringLiteral("rom:%1-%2-%3").arg(code).arg(ink_color.rgb()).arg(size);
            const int height = qRound(size * 1.35);
            const int width = qRound(height * double(columns.size()) / 8);
            if (!rendered_cells.contains(name)) {
                rendered_cells.insert(name);
                QImage dots(int(columns.size()), 8, QImage::Format_ARGB32_Premultiplied);
                dots.fill(Qt::transparent);
                for (int x = 0; x < dots.width(); ++x)
                    for (int y = 0; y < dots.height(); ++y)
                        if (columns[x] & (1u << y))
                            dots.setPixelColor(x, y, ink_color);
                QImage bitmap(QSize(width, height) * devicePixelRatioF(),
                              QImage::Format_ARGB32_Premultiplied);
                bitmap.setDevicePixelRatio(devicePixelRatioF());
                bitmap.fill(Qt::transparent);
                QPainter painter(&bitmap);
                pixels::draw(painter, QRectF(0, 0, width, height), dots);
                painter.end();
                doc->addResource(QTextDocument::ImageResource, QUrl(name), bitmap);
            }
            result += QStringLiteral("<img src=\"%1\" alt=\"%2\" width=\"%3\" height=\"%4\" "
                                     "style=\"vertical-align:middle\" />")
                          .arg(name, spelling.toHtmlEscaped())
                          .arg(width)
                          .arg(height);
            return true;
        };
        for (const auto& token : basic_tokens_in(source.toStdString())) {
            const auto spelling = source.mid(token.start, token.end - token.start);
            if (spelling == "\n") {
                result += "<br>";
                continue;
            }
            if (token.code &&
                (token.code < 0x20 || spelling.size() == 1 || spelling.startsWith('\\')) &&
                cell(token.code, spelling))
                continue;
            // Commands like Locate occupy separate alphabetic cells.
            for (int i = 0; i < spelling.size();) {
                const auto n = spelling[i].isHighSurrogate() ? 2 : 1;
                const auto part = spelling.mid(i, n);
                if (spelling[i].unicode() >= 128 || !cell(spelling[i].unicode(), part))
                    result += part.toHtmlEscaped();
                i += n;
            }
        }
        return result;
    }
    static QString source_text(QString raw) {
        // Reverse exactly the escaping performed by QString::toHtmlEscaped.
        return raw.replace("&lt;", "<")
            .replace("&gt;", ">")
            .replace("&quot;", "\"")
            .replace("&amp;", "&");
    }
    QString inline_basic(QTextDocument* doc, const QString& html, QColor color) {
        static const QRegularExpression literal(R"(<code>([^<]+)</code>)");
        auto matches = literal.globalMatch(html);
        QString result;
        qsizetype end = 0;
        while (matches.hasNext()) {
            const auto match = matches.next();
            result += html.mid(end, match.capturedStart() - end);
            const auto raw = source_text(match.captured(1));
            // Labels containing localized metasyntax and host paths use the body font.
            result += raw.contains(QRegularExpression(R"(\p{Han})")) || raw.startsWith('.')
                          ? match.captured()
                          : basic_cells(doc, raw, color);
            end = match.capturedEnd();
        }
        return result + html.mid(end);
    }
    QString code_examples(QTextDocument* doc, const QString& html, const QString& language) {
        static const QRegularExpression sample(
            R"re(<div class="highlight-(python|pycon|text|lua|basic)"><pre>(.*?)</pre>\s*</div>)re",
            QRegularExpression::DotMatchesEverythingOption);
        auto matches = sample.globalMatch(html);
        QString result;
        qsizetype last_end = 0;
        const auto color = [&](Ink role) { return ink(role, language).name(); };
        auto& list = examples[doc];
        while (matches.hasNext()) {
            const auto match = matches.next();
            result += html.mid(last_end, match.capturedStart() - last_end);
            last_end = match.capturedEnd();
            const auto raw = source_text(match.captured(2));
            const bool runnable = match.captured(1) != "pycon" && match.captured(1) != "text";
            CodeHint hint;
            QString syntax;
            if (language == "casio-basic" && glyphs.available() && runnable)
                syntax = basic_cells(doc, raw, ink(Ink::text, language));
            else if (runnable) {
                hint.example = raw;
                syntax = hints::markup(hint, language, true);
            } else if (match.captured(1) == "pycon") {
                // Only user input is Python. Preserve printed output and tracebacks verbatim.
                auto lines = raw.split('\n');
                for (auto& line : lines) {
                    if (line == ">>>" || line.startsWith(">>> ") || line == "..." ||
                        line.startsWith("... ")) {
                        const auto prompt = line.left(3).toHtmlEscaped();
                        const auto input = line.mid(3);
                        const auto stripped = input.trimmed();
                        const auto spaces =
                            stripped.isEmpty() ? input.size() : input.indexOf(stripped);
                        hint.example = input.mid(spaces);
                        line = QStringLiteral("<span style=\"color:%1\">%2</span>")
                                   .arg(color(Ink::comment), prompt) +
                               QStringLiteral("&nbsp;").repeated(spaces) +
                               hints::markup(hint, language, true);
                    } else
                        line = line.toHtmlEscaped();
                }
                syntax = lines.join("<br>");
            } else
                syntax = match.captured(2);
            result +=
                QStringLiteral(
                    "<table width=\"100%\" cellpadding=\"6\" cellspacing=\"0\" bgcolor=\"%1\"><tr>"
                    "<td style=\"border:none;border-left:3px solid %4\"><pre "
                    "style=\"margin:0;color:%2;background-color:%1;%5\">%3</pre></td>"
                    "<td width=\"58\" style=\"border:none\"></td></tr></table>")
                    .arg(color(Ink::background), color(Ink::text), syntax,
                         color(Ink::inlay_background), ink_style(Ink::text, language).css());
            list.append(Example{raw, runnable ? language : QString{}});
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
    // The book tree owns page items. Only the page being read gets an outline.
    QTreeWidgetItem* active_page = nullptr;
    QList<QTreeWidgetItem*> outline;
    QTreeWidgetItem* outline_group = nullptr;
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
    void select_heading(int section) {
        const int first = active_page->data(0, Qt::UserRole).toInt();
        auto* entry = section == first ? active_page : outline.at(section - first - 1);
        contents->setCurrentItem(entry);
        contents->scrollToItem(entry);
    }
    void show_outline(QTreeWidgetItem* page) {
        if (!page)
            return;
        if (active_page != page) {
            if (outline_group) {
                delete outline_group;
                outline_group = nullptr;
            } else {
                qDeleteAll(outline);
            }
            outline.clear();
            active_page = page;
            const int first = page->data(0, Qt::UserRole).toInt();
            for (int j = first + 1;
                 j < sections.size() && sections.at(j).document() == reader->document(); ++j) {
                if (j == first + 1 && page->childCount()) {
                    outline_group = new QTreeWidgetItem;
                    page->insertChild(0, outline_group);
                    outline_group->setText(0, ui("On this page"));
                    outline_group->setData(0, Qt::UserRole, first);
                    outline_group->setData(0, Qt::UserRole + 1, true);
                    outline_group->setFlags(Qt::ItemIsEnabled);
                    auto label = contents->font();
                    label.setBold(true);
                    outline_group->setFont(0, label);
                    outline_group->setExpanded(true);
                }
                auto* item = new QTreeWidgetItem(outline_group ? outline_group : page);
                item->setData(0, Qt::UserRole, j);
                item->setData(0, Qt::UserRole + 1, true);
                item->setText(0, sections.at(j).text());
                item->setToolTip(0, item->text(0));
                outline.append(item);
            }
        }
        for (auto* parent = page; parent; parent = parent->parent())
            parent->setExpanded(true);
        select_heading(current_section);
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
            snippet_actions->hide();
            // Zoom is local to the visible page. The other documents retain
            // their text offsets and are laid out lazily on navigation.
            auto* target = documents.at(i);
            if (target->property("manualPointSize").toInt() != size) {
                render_document(i);
                int section_index = items.at(i)->data(0, Qt::UserRole).toInt();
                for (auto block = target->begin(); block.isValid(); block = block.next())
                    if (block.blockFormat().headingLevel())
                        sections[section_index++] = block;
            }
            if (reader->document() != documents[i])
                reader->setDocument(documents[i]);
            fit_screenshots();
            show_outline(items.at(i));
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
        if (active_page && current_section != section) {
            current_section = section;
            select_heading(section);
        }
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
                    if (fmt.isImageFormat() && fmt.toImageFormat().name().startsWith("key:"))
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
                manual = topics.at(page).file.startsWith("python")  ? "MicroPython"
                         : topics.at(page).file.startsWith("basic") ? "Casio BASIC"
                         : topics.at(page).file.startsWith("lua")   ? "Lua"
                                                                    : "Emu98";
            for (auto block = doc->begin(); block.isValid(); block = block.next()) {
                if (block.blockFormat().headingLevel())
                    topic = int(sections.indexOf(block));
                QString text;
                QList<int> map;
                for (auto it = block.begin(); !it.atEnd(); ++it) {
                    const auto part = it.fragment();
                    if (part.charFormat().isImageFormat()) {
                        const auto name = part.charFormat().toImageFormat().name();
                        if (!name.startsWith("key:") && !name.startsWith("rom:"))
                            continue;
                        const auto alt =
                            name.startsWith("key:")
                                ? name.mid(4)
                                : part.charFormat().stringProperty(QTextFormat::ImageAltText);
                        for (int i = 0; i < part.length(); ++i) {
                            text += alt;
                            while (map.size() < text.size())
                                map.append(part.position() + i);
                        }
                    } else {
                        text += part.text();
                        for (int i = 0; i < part.length(); ++i)
                            map.append(part.position() + i);
                    }
                }
                qsizetype start = 0;
                while ((start = text.indexOf(needle, start, Qt::CaseInsensitive)) >= 0) {
                    const auto title = sections.at(topic).text();
                    const auto label = manual + " - " + title;
                    auto* result = new QListWidgetItem(label, hits);
                    result->setData(Qt::UserRole, map.at(start));
                    result->setData(Qt::UserRole + 1, map.at(start + needle.size() - 1) + 1);
                    result->setData(Qt::UserRole + 2, topic);
                    result->setData(Qt::UserRole + 3, int(start));
                    result->setData(Qt::UserRole + 4, int(needle.size()));
                    result->setData(Qt::AccessibleTextRole, label + "  " + text);
                    result->setToolTip(text);
                    start += needle.size();
                    // The letters of a key label all select one inline image.
                    while (start < map.size() && map.at(start) == map.at(start - 1))
                        ++start;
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
        if (sections.isEmpty())
            return;
        remember_location();
        const auto cursor = reader->textCursor();
        const int from = cursor.selectionStart(), to = cursor.selectionEnd();
        const bool visible = reader->viewport()->rect().intersects(reader->cursorRect());
        restore_location();
        if (to > from && visible)
            select_text(from, to);
    }
    void render_document(int pageNumber) {
        rendered_cells.clear();
        examples.remove(documents.at(pageNumber));
        figures.remove(documents.at(pageNumber));
        auto* doc = documents[pageNumber];
        doc->setProperty("manualPointSize", size);
        doc->setDocumentMargin(14);
        QFont body = font();
        body.setPointSize(size);
        doc->setDefaultFont(body);
        const bool dark = reader->palette().base().color().lightness() < 128;
        doc->setDefaultStyleSheet(
            QStringLiteral("h1 { font-size:%1pt; color:%3; margin:0px 0px 8px; }"
                           "h2 { font-size:%2pt; color:%3; margin:18px 0px 6px; }"
                           "p { line-height:130%; margin:0px 0px 12px; }"
                           "p.item { line-height:120%; margin:2px 0px; }"
                           "p.notes { margin:16px 0px 5px; color:%3; }"
                           "p.footnote { margin:3px 0px 3px 18px; text-indent:-18px; }"
                           "p.toc-entry{margin:9px 0px 3px;font-weight:bold;}"
                           "p.toc-child{margin:2px 0px 2px 24px;}"
                           "td.note{background-color:%7;border-left:4px solid %4;}"
                           "td.warning{background-color:%9;border-left:4px solid #c87700;}"
                           "p.figure { line-height:100%; }"
                           "a { color:%4; text-decoration:underline; }"
                           "code { color:%5; }"
                           "a code { color:%4; text-decoration:underline; }"
                           "td.part { border:0px; }"
                           "pre { background-color:%6; margin:5px 0px; }"
                           "th { background-color:%7; color:%3; }"
                           "td,th { border:1px solid %8; }")
                .arg(size + 5)
                .arg(size + 2)
                .arg(dark ? "#c8def7" : "#203c5a", dark ? "#83c9ff" : "#0058a3",
                     dark ? "#a1d8b9" : "#075637", dark ? "#262e36" : "#f1f4f7",
                     dark ? "#303f50" : "#e3ebf4", dark ? "#526070" : "#c9d2db",
                     dark ? "#493520" : "#fff1d8"));
        auto rich = topics.at(pageNumber).html;
        if (rich.contains(QStringLiteral("class=\"model\"")))
            insert_models(doc, rich);
        if (pageNumber > 0 && !topics.at(pageNumber).file.startsWith("python"))
            rich.replace(QStringLiteral("<code>EXE</code>"), QStringLiteral("<kbd>EXE</kbd>"));
        if (pageNumber == 0 || rich.contains("<kbd>"))
            for (auto it = keys.cbegin(); it != keys.cend(); ++it) {
                const auto url = QStringLiteral("key:") + it.key();
                const auto& image = it.value();
                const int h = qRound(2.1 * size);
                const int w = qRound(h * double(image.width()) / image.height());
                auto key = image.scaled(QSize(w, h) * devicePixelRatioF(), Qt::IgnoreAspectRatio,
                                        Qt::SmoothTransformation);
                key.setDevicePixelRatio(devicePixelRatioF());
                doc->addResource(QTextDocument::ImageResource, QUrl(url), key);
                rich.replace((pageNumber == 0 ? QStringLiteral("<code>%1</code>")
                                              : QStringLiteral("<kbd>%1</kbd>"))
                                 .arg(it.key()),
                             QStringLiteral("<img alt=\"%1\" src=\"%2\" width=\"%3\" height=\"%4\" "
                                            "style=\"vertical-align:middle\" />")
                                 .arg(it.key(), url)
                                 .arg(w)
                                 .arg(h));
            }
        if (topics.at(pageNumber).file.startsWith("python")) {
            doc->setDefaultStyleSheet(doc->defaultStyleSheet() +
                                      QStringLiteral("dl{margin:8px 0px;}"
                                                     "dt{margin:2px 0px;font-weight:bold;}"
                                                     "dd{margin:0px 0px 4px 24px;}"
                                                     "dd p{margin:2px 0px 6px;}"));
        }
        const auto& file = topics.at(pageNumber).file;
        const QString language = file.startsWith("basic") ? "casio-basic"
                                 : file.startsWith("lua") ? "lua"
                                                          : "casio-python";
        if (language == "casio-basic" && glyphs.available())
            rich = inline_basic(doc, rich, QColor(dark ? "#a1d8b9" : "#075637"));
        if (rich.contains("class=\"highlight-"))
            rich = code_examples(doc, rich, language);
        const auto& shots = topics.at(pageNumber).screenshots;
        for (auto it = shots.cbegin(); it != shots.cend(); ++it)
            doc->addResource(QTextDocument::ImageResource, QUrl(it.key()), it.value());
        doc->setHtml(rich);
        if (!shots.isEmpty()) {
            for (auto block = doc->begin(); block.isValid(); block = block.next()) {
                for (auto it = block.begin(); !it.atEnd(); ++it) {
                    const auto fragment = it.fragment();
                    if (!fragment.charFormat().isImageFormat())
                        continue;
                    const auto name = fragment.charFormat().toImageFormat().name();
                    if (!shots.contains(name))
                        continue;
                    QTextCursor selection(doc);
                    selection.setPosition(fragment.position());
                    selection.movePosition(QTextCursor::NextCharacter, QTextCursor::KeepAnchor);
                    auto format = selection.charFormat();
                    format.setAnchor(true);
                    format.setAnchorHref(QStringLiteral("figure:") + name);
                    selection.setCharFormat(format);
                    figures[doc].append({selection, shots.value(name)});
                }
            }
        }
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
        snippet_actions->hide();
        examples.clear();
        figures.clear();
        active_page = nullptr;
        outline_group = nullptr;
        outline.clear();
        contents->clear();
        items.clear();
        sections.clear();
        current_section = 0;
        while (documents.size() < topics.size())
            documents.append(new QTextDocument(this));
        for (int pageNumber = 0; pageNumber < topics.size(); ++pageNumber) {
            render_document(pageNumber);
            auto* doc = documents.at(pageNumber);
            for (auto block = doc->begin(); block.isValid(); block = block.next()) {
                const int level = block.blockFormat().headingLevel();
                if (!level)
                    continue;
                // Persistent entries come from the TOC. show_outline() creates
                // child entries for the current page's headings on demand.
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
        copy_snippet->setToolTip(ui("Copy"));
        open_snippet->setToolTip(ui("Open in program editor"));
        for (auto* b : {copy_snippet, open_snippet})
            b->setAccessibleName(b->toolTip());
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

ProgramFont CalculatorWindow::current_program_font() {
    if (!observation().loaded)
        return {};
    return runtime_.call(
        [](Session& session) { return ProgramFont(session.machine().flash_image()); });
}

QHash<QString, QImage> skin_key_images(QWidget* window) {
    while (window && !dynamic_cast<CalculatorWindow*>(window))
        window = window->parentWidget();
    return window ? illustrate(window) : KeyImages{};
}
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
