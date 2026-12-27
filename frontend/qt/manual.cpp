#include "manual.hpp"
#include "faceplate.hpp"
#include "localization.hpp"

#include <QAbstractTextDocumentLayout>
#include <QApplication>
#include <QDialog>
#include <QEvent>
#include <QHelpEngineCore>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPainter>
#include <QPushButton>
#include <QRegularExpression>
#include <QScreen>
#include <QScrollBar>
#include <QShortcut>
#include <QSignalBlocker>
#include <QTemporaryDir>
#include <QTextBlock>
#include <QTextBrowser>
#include <QToolButton>
#include <QVBoxLayout>

namespace emu98::desktop {
namespace {
// Keep the writable Qt Help index out of the read-only installation directory.
QString page(const QString& language) {
    QTemporaryDir scratch;
    if (!scratch.isValid())
        return {};
    QHelpEngineCore help(scratch.filePath(QStringLiteral("manual.qhc")));
    help.setReadOnly(false);
    const auto file =
        QCoreApplication::applicationDirPath() + QStringLiteral("/resources/manual.qch");
    if (!help.setupData() || !help.registerDocumentation(file))
        return {};
    const auto name =
        language == QStringLiteral("zh_CN") ? QStringLiteral("zh_CN") : QStringLiteral("en");
    return QString::fromUtf8(
        help.fileData(QUrl(QStringLiteral("qthelp://org.emu98.manual/guide/%1.html").arg(name))));
}

// Render a clean copy at print resolution. A live screenshot could show held keys,
// a rotated or detached keyboard, or private information on the display.
struct Illustrations {
    QString title;
    QImage preview;
    QHash<QString, QImage> keys;
};

Illustrations illustrate(QWidget* window, const QString& html) {
    Illustrations result;
    auto* body = window->findChild<QWidget*>(QStringLiteral("calculator-body"));
    if (!body)
        return result;
    std::unique_ptr<Faceplate> print;
    if (auto* face = dynamic_cast<Faceplate*>(body)) {
        const auto& skin = face->definition();
        result.title = skin_title(skin.name);
        print = std::make_unique<Faceplate>(skin);
        auto* glass = new QWidget(print.get());
        glass->setAutoFillBackground(true);
        auto palette = glass->palette();
        palette.setColor(QPalette::Window, QColor(skin.lcd_off));
        glass->setPalette(palette);
        print->attach_lcd(glass);
        print->resize(skin.canvas.scaled(QSize(820, 1560), Qt::KeepAspectRatio) + QSize(16, 16));
        result.preview = QImage(print->size(), QImage::Format_ARGB32_Premultiplied);
        result.preview.fill(Qt::transparent);
        print->render(&result.preview, QPoint(), QRegion(), QWidget::DrawChildren);
        body = print.get();
    }
    const QRegularExpression key(QStringLiteral("<code>([^<]+)</code>"));
    auto matches = key.globalMatch(html);
    while (matches.hasNext()) {
        const auto id = matches.next().captured(1);
        auto* button = body->findChild<QPushButton*>(QStringLiteral("key-") + id);
        if (!button || result.keys.contains(id) || button->size().isEmpty())
            continue;
        if (!print) {
            result.keys.insert(id, button->grab().toImage());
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
        painter.drawImage(cap.rect(), result.preview, button->geometry());
        painter.end();
        result.keys.insert(id, cap);
    }
    return result;
}

class Manual final : public QDialog {
  public:
    explicit Manual(QWidget* parent) : QDialog(parent, Qt::Window) {
        setObjectName(QStringLiteral("user-manual-dialog"));
        setAttribute(Qt::WA_DeleteOnClose);
        resize(QSize(960, 710).boundedTo(screen()->availableGeometry().size() - QSize(40, 70)));
        auto* layout = new QHBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(0);
        sidebar = new QFrame(this);
        sidebar->setObjectName(QStringLiteral("manual-sidebar"));
        sidebar->setFixedWidth(244);
        auto* left = new QVBoxLayout(sidebar);
        left->setContentsMargins(14, 23, 14, 21);
        left->setSpacing(9);
        auto* brand = new QHBoxLayout;
        auto* icon = new QLabel(sidebar);
        icon->setPixmap(windowIcon().pixmap(QSize(34, 34), devicePixelRatioF()));
        heading = new QLabel(sidebar);
        brand->addSpacing(8);
        brand->addWidget(icon);
        brand->addWidget(heading, 1);
        left->addLayout(brand);
        left->addSpacing(14);
        label = new QLabel(sidebar);
        label->setIndent(10);
        left->addWidget(label);
        contents = new QListWidget(sidebar);
        contents->setObjectName(QStringLiteral("manual-contents"));
        contents->setFrameShape(QFrame::NoFrame);
        contents->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        contents->setWordWrap(true);
        contents->setSpacing(1);
        left->addWidget(contents, 1);
        preview = new QLabel(sidebar);
        preview->setAlignment(Qt::AlignCenter);
        preview->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Ignored);
        left->addWidget(preview, 1);
        caption = new QLabel(sidebar);
        caption->setAlignment(Qt::AlignCenter);
        caption->setWordWrap(true);
        left->addWidget(caption);
        layout->addWidget(sidebar);

        auto* right = new QVBoxLayout;
        right->setSpacing(0);
        auto* row = new QHBoxLayout;
        row->setContentsMargins(23, 13, 23, 13);
        row->setSpacing(6);
        search = new QLineEdit(this);
        search->setObjectName(QStringLiteral("manual-search"));
        search->setClearButtonEnabled(true);
        search->setMinimumHeight(30);
        row->addWidget(search, 1);
        const auto button = [this, row](const QString& text) {
            auto* control = new QToolButton(this);
            control->setText(text);
            control->setAutoRaise(true);
            control->setFixedSize(34, 32);
            row->addWidget(control);
            return control;
        };
        previous = button({});
        next = button({});
        previous->setArrowType(Qt::UpArrow);
        next->setArrowType(Qt::DownArrow);
        row->addSpacing(12);
        smaller = button(QStringLiteral("A−"));
        larger = button(QStringLiteral("A+"));
        right->addLayout(row);
        reader = new QTextBrowser(this);
        reader->setObjectName(QStringLiteral("manual-page"));
        reader->setFrameStyle(QFrame::NoFrame);
        reader->setOpenLinks(false);
        reader->document()->setDocumentMargin(29);
        right->addWidget(reader);
        layout->addLayout(right, 1);
        connect(new QShortcut(QKeySequence::Find, this), &QShortcut::activated, this, [this] {
            search->setFocus();
            search->selectAll();
        });
        connect(search, &QLineEdit::returnPressed, this, [this] { find(false); });
        connect(next, &QToolButton::clicked, this, [this] { find(false); });
        connect(previous, &QToolButton::clicked, this, [this] { find(true); });
        connect(smaller, &QToolButton::clicked, this, [this] { zoom(-1); });
        connect(larger, &QToolButton::clicked, this, [this] { zoom(1); });
        connect(new QShortcut(QKeySequence::ZoomIn, this), &QShortcut::activated, this,
                [this] { zoom(1); });
        connect(new QShortcut(QKeySequence::ZoomOut, this), &QShortcut::activated, this,
                [this] { zoom(-1); });
        connect(contents, &QListWidget::currentRowChanged, this,
                [this](int index) { jump(index); });
        connect(reader->verticalScrollBar(), &QScrollBar::valueChanged, this, [this] { follow(); });
        reload();
        reader->setFocus();
    }

    void refresh_skin() {
        art = illustrate(parentWidget(), html);
        caption->setText(art.title);
        update_preview();
        render_page();
    }

  private:
    QFrame* sidebar;
    QLabel *heading, *label, *preview, *caption;
    QListWidget* contents;
    QLineEdit* search;
    QToolButton *previous, *next, *smaller, *larger;
    QTextBrowser* reader;
    int size = 12;
    QString html;
    Illustrations art;
    QList<QTextBlock> sections;

    void update_preview() {
        const int room = qBound(0, height() - 390, 260);
        const bool visible = room >= 100 && !art.preview.isNull();
        preview->setVisible(visible);
        caption->setVisible(visible);
        if (!visible)
            return;
        const auto ratio = devicePixelRatioF();
        auto pixmap = QPixmap::fromImage(art.preview.scaled(
            QSize(172, room) * ratio, Qt::KeepAspectRatio, Qt::SmoothTransformation));
        pixmap.setDevicePixelRatio(ratio);
        preview->setMaximumHeight(room);
        preview->setPixmap(pixmap);
    }
    void resizeEvent(QResizeEvent* event) override {
        QDialog::resizeEvent(event);
        update_preview();
    }
    int top(int index) const {
        return qRound(reader->document()
                          ->documentLayout()
                          ->blockBoundingRect(sections.at(index))
                          .top()) -
               24;
    }
    void jump(int index) {
        if (index < 0 || index >= sections.size())
            return;
        const QSignalBlocker blocker(contents);
        reader->verticalScrollBar()->setValue(index == 0 ? 0 : top(index));
    }
    void follow() {
        if (sections.isEmpty() || contents->signalsBlocked())
            return;
        auto* bar = reader->verticalScrollBar();
        int index = 0;
        while (index + 1 < sections.size() &&
               (top(index + 1) <= bar->value() ||
                (bar->value() > 0 && bar->value() == bar->maximum())))
            ++index;
        const QSignalBlocker blocker(contents);
        contents->setCurrentRow(index);
    }

    // Expand image labels for search and map hits back to QTextCursor positions.
    void find(bool reverse) {
        const auto needle = search->text();
        if (needle.isEmpty())
            return;
        const auto raw = reader->toPlainText();
        auto cursor = reader->textCursor();
        const int origin = reverse ? cursor.selectionStart() : cursor.selectionEnd();
        QString text;
        QList<int> positions;
        qsizetype start = 0;
        for (int i = 0; i < raw.size(); ++i) {
            if (raw.at(i) == QChar::ObjectReplacementCharacter) {
                cursor.setPosition(i + 1);
                text += cursor.charFormat().toImageFormat().name().mid(4);
            } else
                text += raw.at(i);
            while (positions.size() < text.size())
                positions.append(i);
            if (i < origin)
                start = text.size();
        }
        auto hit = reverse ? text.left(start).lastIndexOf(needle, -1, Qt::CaseInsensitive)
                           : text.indexOf(needle, start, Qt::CaseInsensitive);
        if (hit < 0)
            hit = reverse ? text.lastIndexOf(needle, -1, Qt::CaseInsensitive)
                          : text.indexOf(needle, 0, Qt::CaseInsensitive);
        if (hit < 0)
            return;
        cursor.setPosition(positions.at(hit));
        cursor.setPosition(positions.at(hit + needle.size() - 1) + 1, QTextCursor::KeepAnchor);
        reader->setTextCursor(cursor);
        reader->ensureCursorVisible();
    }

    void zoom(int delta) {
        size = qBound(9, size + delta, 21);
        smaller->setEnabled(size > 9);
        larger->setEnabled(size < 21);
        render_page();
    }
    void render_page() {
        const int selected = qMax(0, contents->currentRow());
        const QSignalBlocker blocker(contents);
        contents->clear();
        sections.clear();
        auto* doc = reader->document();
        const bool dark = palette().base().color().lightness() < 128;
        const auto accent = dark ? QStringLiteral("#89c5ff") : QStringLiteral("#175c99");
        QFont body = font();
        body.setPointSize(size);
        doc->setDefaultFont(body);
        doc->setDefaultStyleSheet(
            QStringLiteral("h1 { font-size:%1pt; margin:0px 0px 14px 0px; } "
                           "h2 { font-size:%2pt; color:%3; margin:21px 0px 8px 0px; } "
                           "p { line-height:150%; margin:6px 0px; }")
                .arg(size + 10)
                .arg(size + 4)
                .arg(accent));
        auto rich = html;
        for (auto it = art.keys.cbegin(); it != art.keys.cend(); ++it) {
            const auto url = QStringLiteral("key:") + it.key();
            const auto& image = it.value();
            const int h = qRound(2.2 * size);
            const int w = qRound(h * double(image.width()) / image.height());
            auto key = image.scaled(QSize(w, h) * devicePixelRatioF(), Qt::IgnoreAspectRatio,
                                    Qt::SmoothTransformation);
            key.setDevicePixelRatio(devicePixelRatioF());
            doc->addResource(QTextDocument::ImageResource, QUrl(url), key);
            rich.replace(QStringLiteral("<code>%1</code>").arg(it.key()),
                         QStringLiteral("<img alt=\"%1\" src=\"%2\" width=\"%3\" height=\"%4\" "
                                        "style=\"vertical-align:middle\" />")
                             .arg(it.key(), url)
                             .arg(w)
                             .arg(h));
        }
        if (html.isEmpty()) {
            reader->setPlainText(ui("The user manual could not be loaded."));
            return;
        }
        reader->setHtml(rich);
        for (auto block = doc->begin(); block.isValid(); block = block.next()) {
            const int level = block.blockFormat().headingLevel();
            if (!level)
                continue;
            sections.append(block);
            auto* entry = new QListWidgetItem(block.text(), contents);
            QFont f = font();
            f.setBold(level == 1);
            entry->setFont(f);
            entry->setToolTip(block.text());
        }
        contents->setCurrentRow(qMin(selected, contents->count() - 1));
        jump(contents->currentRow());
    }

    void reload() {
        auto f = QApplication::font();
        if (active_language() == QStringLiteral("zh_CN"))
            f.setFamilies({QStringLiteral("Microsoft YaHei UI"), QStringLiteral("PingFang SC"),
                           QStringLiteral("Noto Sans CJK SC"), QStringLiteral("Source Han Sans SC"),
                           f.family()});
        f.setPointSize(10);
        setFont(f);
        f.setPointSize(14);
        f.setBold(true);
        heading->setFont(f);
        heading->setText(ui("User manual"));
        setWindowTitle(ui("User manual") + QStringLiteral(" - Emu98"));
        const bool dark = palette().base().color().lightness() < 128;
        const auto accent = dark ? QStringLiteral("#89c5ff") : QStringLiteral("#175c99");
        sidebar->setStyleSheet(
            QStringLiteral("QFrame#manual-sidebar { background:%1; border-right:1px solid %2; }"
                           "QListWidget { background:transparent; outline:none; }"
                           "QListWidget::item { padding:9px 10px; border-radius:6px; }"
                           "QListWidget::item:hover { background:%2; }"
                           "QListWidget::item:selected { background:%3; color:%4; }")
                .arg(dark ? QStringLiteral("#252931") : QStringLiteral("#f4f7fb"),
                     dark ? QStringLiteral("#343a45") : QStringLiteral("#e7edf4"),
                     dark ? QStringLiteral("#263f5c") : QStringLiteral("#daeafb"), accent));
        label->setStyleSheet(QStringLiteral("font-weight:bold;color:%1").arg(accent));
        search->setStyleSheet(
            QStringLiteral("QLineEdit { border:1px solid %1; border-radius:6px; padding:1px 8px; }"
                           "QLineEdit:focus { border-color:%2; }")
                .arg(dark ? QStringLiteral("#505967") : QStringLiteral("#c9d3e0"), accent));
        label->setText(ui("Contents"));
        contents->setAccessibleName(ui("Contents"));
        auto search_colors = palette();
        search_colors.setColor(QPalette::PlaceholderText,
                               dark ? QColor("#a9b6c7") : QColor("#647181"));
        search->setPalette(search_colors);
        search->setPlaceholderText(ui("Find on page"));
        search->setAccessibleName(ui("Find on page"));
        previous->setToolTip(ui("Previous match"));
        next->setToolTip(ui("Next match"));
        smaller->setToolTip(ui("Zoom out"));
        larger->setToolTip(ui("Zoom in"));
        for (auto* control : {previous, next, smaller, larger})
            control->setAccessibleName(control->toolTip());
        html = page(active_language());
        refresh_skin();
    }
    void changeEvent(QEvent* event) override {
        QDialog::changeEvent(event);
        if (event->type() == QEvent::LanguageChange || event->type() == QEvent::PaletteChange)
            reload();
    }
};
} // namespace

void update_manual_skin(QWidget* parent) {
    auto* dialog = parent->findChild<QDialog*>(QStringLiteral("user-manual-dialog"));
    if (auto* manual = dynamic_cast<Manual*>(dialog))
        manual->refresh_skin();
}

void show_manual(QWidget* parent) {
    auto* dialog = parent->findChild<QDialog*>(QStringLiteral("user-manual-dialog"));
    if (!dialog)
        dialog = new Manual(parent);
    dialog->showNormal();
    dialog->raise();
    dialog->activateWindow();
}
} // namespace emu98::desktop
