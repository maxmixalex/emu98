#include "code_editor.hpp"
#include "manual.hpp"
#include <QDir>
#include "program_language.hpp"
#include <QMimeData>
#include <QToolBar>
#include <QTextDocumentFragment>
#include <QRegularExpression>
#include <QToolButton>
#include "completion_match.hpp"
#include <QStyledItemDelegate>
#include <QUrl>
#include <QScopedValueRollback>
#include "emu98/program_source.hpp"
#include "localization.hpp"
#include <QApplication>
#include <QDesktopServices>
#include <QFile>
#include <QTextBrowser>
#include <QWheelEvent>
#include "signature_help.hpp"
#include <QMessageBox>
#include <QLabel>
#include <QProcess>
#include <QSaveFile>
#include <QScreen>
#include "app_settings.hpp"
#include <QStandardPaths>
#include <QStyle>
#include <QUrl>
#include <QAbstractItemView>
#include <QCompleter>
#include <QFontDatabase>
#include <QKeyEvent>
#include <QJsonArray>
#include <QMouseEvent>
#include <QShortcut>
#include <QContextMenuEvent>
#include <QToolTip>
#include <QHelpEvent>
#include <QMenu>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QComboBox>
#include <QSyntaxHighlighter>
#include <QSignalBlocker>
#include <QTextDocument>
#include <QPlainTextEdit>
#include <QPainter>
#include <QPaintEvent>
#include <QResizeEvent>
#include <QStringListModel>
#include <algorithm>
#include <QSyntaxHighlighter>
#include <QTextBlock>

namespace emu98::desktop {
namespace {
// CompletionItemKind values from the Language Server Protocol.
Ink suggestion_role(int kind) {
    switch (kind) {
    case 2:
    case 3:
    case 4:
        return Ink::function;
    case 5:
    case 10:
        return Ink::property;
    case 6:
        return Ink::variable;
    case 7:
    case 8:
    case 13:
    case 22:
    case 25:
        return Ink::type;
    case 9:
        return Ink::module;
    case 12:
    case 20:
    case 21:
        return Ink::constant;
    case 14:
        return Ink::keyword;
    case 24:
        return Ink::op;
    default:
        return Ink::text;
    }
}
class SuggestionRow final : public QStyledItemDelegate {
  public:
    SuggestionRow(QAbstractItemView* list, const QHash<QString, QJsonObject>& items,
                  const QString& prefix, const QString& language)
        : QStyledItemDelegate(list), items_(items), prefix_(prefix), language_(language) {}
    QSize sizeHint(const QStyleOptionViewItem& opt, const QModelIndex& index) const override {
        auto size = QStyledItemDelegate::sizeHint(opt, index);
        if (items_.isEmpty())
            return size;
        const auto label = index.data().toString();
        auto face = opt.font;
        ink_style(suggestion_role(items_.value(label)["kind"].toInt()), language_).apply(face);
        const QFontMetrics metrics(face);
        return {std::clamp(metrics.horizontalAdvance(label) + 185, 280, 480),
                std::max(metrics.height(), size.height()) + 5};
    }
    void paint(QPainter* painter, const QStyleOptionViewItem& option,
               const QModelIndex& index) const override {
        const auto label = index.data().toString();
        const auto item = items_.value(label);
        if (item.isEmpty()) {
            QStyledItemDelegate::paint(painter, option, index);
            return;
        }
        const auto kind = item["kind"].toInt();
        const bool selected = option.state.testFlag(QStyle::State_Selected);
        const auto fg = option.palette.color(selected ? QPalette::HighlightedText : QPalette::Text);
        const auto bg = option.palette.color(selected ? QPalette::Highlight : QPalette::Base);
        const auto area = option.rect.adjusted(4, 0, -6, 0);
        painter->save();
        painter->setClipRect(option.rect);
        painter->fillRect(option.rect, bg);
        auto face = option.font;
        const auto glyph = [kind]() -> QString {
            switch (kind) {
            case 2:
            case 3:
            case 4:
                return "ƒ";
            case 5:
                return ".";
            case 7:
            case 8:
                return "C";
            case 9:
                return "{}";
            case 12:
            case 21:
                return "=";
            case 14:
                return "<>";
            default:
                return "x";
            }
        }();
        face.setBold(true);
        painter->setFont(face);
        painter->setPen(selected ? fg : option.palette.color(QPalette::Link));
        painter->drawText(QRect(area.topLeft(), QSize(25, area.height())), Qt::AlignCenter, glyph);
        int x = area.left() + 30;
        const auto style = ink_style(suggestion_role(kind), language_);
        style.apply(face);
        qsizetype pos = 0;
        for (const QChar ch : label) {
            const bool matched =
                pos < prefix_.size() && ch.toCaseFolded() == prefix_[pos].toCaseFolded();
            if (matched)
                ++pos;
            face.setBold(matched || style.bold);
            painter->setFont(face);
            painter->setPen(!matched || selected ? fg : option.palette.color(QPalette::Link));
            const int width = painter->fontMetrics().horizontalAdvance(ch);
            painter->drawText(QRect(x, area.top(), width + 2, area.height()), Qt::AlignVCenter,
                              QString(ch));
            x += width;
        }
        auto detail = item["detail"].toString().simplified();
        if (detail.startsWith(label))
            detail.remove(0, label.size());
        x += 16;
        if (area.right() - x > 24) {
            painter->setFont(option.font);
            painter->setPen(fg);
            painter->setOpacity(.74);
            painter->drawText(
                QRect(x, area.top(), area.right() - x, area.height()),
                Qt::AlignRight | Qt::AlignVCenter,
                option.fontMetrics.elidedText(detail, Qt::ElideRight, area.right() - x));
        }
        painter->restore();
    }

  private:
    const QHash<QString, QJsonObject>& items_;
    const QString& prefix_;
    const QString& language_;
};
} // namespace
CodeEditor::CodeEditor(QWidget* parent)
    : QPlainTextEdit(parent), gutter_(this), completion_(&options_, this) {
    show_types_ = AppSettings().value("editor/inlayTypes", true).toBool();
    setLineWrapMode(QPlainTextEdit::NoWrap);
    gutter_.setObjectName(QStringLiteral("code-line-numbers"));
    gutter_.installEventFilter(this);
    gutter_.setToolTip(ui("Click a chevron to fold or unfold a block."));
    connect(this, &QPlainTextEdit::textChanged, this, [this] {
        if (highlighting_)
            return;
        link_start_ = link_end_ = -1;
        stale_ = true;
        issues_ = {};
        analysis_.start(80);
        set_diagnostic(0, {});
    });
    const auto bind = [&](const QString& sequence, auto callback) {
        auto* shortcut = new QShortcut(QKeySequence(sequence), this);
        shortcut->setContext(Qt::WidgetShortcut);
        connect(shortcut, &QShortcut::activated, this, callback);
    };
    bind(QStringLiteral("Ctrl+Shift+["), [this] { fold_current(true); });
    bind(QStringLiteral("Ctrl+Shift+]"), [this] { fold_current(false); });
    bind(QStringLiteral("Ctrl+K, Ctrl+0"), [this] { fold_all(true); });
    bind(QStringLiteral("Ctrl+K, Ctrl+J"), [this] { fold_all(false); });
    bind(QStringLiteral("Ctrl+/"), [this] { toggle_comment(); });
    bind(QStringLiteral("F8"), [this] { next_diagnostic(false); });
    bind(QStringLiteral("Shift+F8"), [this] { next_diagnostic(true); });
    bind(QStringLiteral("F12"), [this] { go_to_definition(); });
    connect(this, &QPlainTextEdit::blockCountChanged, this, &CodeEditor::resize_gutter);
    connect(this, &QPlainTextEdit::updateRequest, this, [this](const QRect& area, int dy) {
        if (dy) {
            // The backing-store scroll is rounded to physical pixels at fractional DPI.
            // Repaint cells and gutter together, including partially exposed lines.
            gutter_.update();
            viewport()->update();
            if (!search_matches_.isEmpty())
                mark_line();
        } else
            gutter_.update(0, area.y(), gutter_.width(), area.height());
    });
    connect(this, &QPlainTextEdit::cursorPositionChanged, this, &CodeEditor::mark_line);
    completion_.setObjectName(QStringLiteral("code-completion"));
    completion_.setWidget(this);
    completion_.setCaseSensitivity(Qt::CaseInsensitive);
    completion_.popup()->setItemDelegate(new SuggestionRow(completion_.popup(), completion_items_,
                                                           completion_prefix_, language_.id));
    refresh_colors();
    connect(&completion_, qOverload<const QString&>(&QCompleter::activated), this,
            &CodeEditor::insert_completion);
    analysis_.setSingleShot(true);
    connect(&analysis_, &QTimer::timeout, this, [this] {
        refresh_folds();
        if (language_.preview_color)
            return;
        issues_ = lsp_.query("diagnostic", textCursor())["items"].toArray();
        analyze_tokens();
        mark_line();
    });
    auto card = [this](const QString& name) {
        auto* view = new QTextBrowser(this);
        view->setWindowFlags(Qt::ToolTip | Qt::FramelessWindowHint);
        view->setAttribute(Qt::WA_ShowWithoutActivating);
        view->setFocusPolicy(Qt::NoFocus);
        view->installEventFilter(this);
        view->setObjectName(name);
        view->setOpenLinks(false);
        view->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        view->setWordWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
        view->document()->setDocumentMargin(8);
        return view;
    };
    popup_ = card(QStringLiteral("code-hover"));
    signature_ = card(QStringLiteral("code-signature"));
    parameters_.setSingleShot(true);
    connect(&parameters_, &QTimer::timeout, this, [this] { signature_help(); });
    connect(this, &QPlainTextEdit::cursorPositionChanged, this, [this] {
        if (signature_->isVisible())
            parameters_.start(45);
    });
    viewport()->setMouseTracking(true);
    hover_.setSingleShot(true);
    connect(&hover_, &QTimer::timeout, this, [this] {
        if (completion_.popup()->isVisible() || signature_->isVisible() || !isVisible())
            return;
        const auto cursor = cursorForPosition(hover_at_);
        const auto rect = cursorRect(cursor);
        if (qAbs(hover_at_.x() - rect.left()) > fontMetrics().height() ||
            hover_at_.y() < rect.top() || hover_at_.y() > rect.bottom())
            return;
        show_hint(hint_at(cursor), viewport()->mapToGlobal(rect.bottomLeft() + QPoint(0, 4)),
                  definition_at(cursor) > 0);
    });
    connect(&completion_, qOverload<const QString&>(&QCompleter::highlighted), this,
            &CodeEditor::show_completion_hint);
    completion_.popup()->installEventFilter(this);
    connect(this, &QPlainTextEdit::cursorPositionChanged, this, &CodeEditor::dismiss_hint);
    external_warning_ = new QLabel(this);
    external_warning_->setObjectName("external-copy-warning");
    external_warning_->setTextFormat(Qt::PlainText);
    external_warning_->setWordWrap(true);
    external_warning_->setMargin(4);
    external_warning_->hide();
    connect(&external_, &QTimer::timeout, this, &CodeEditor::read_external);
}
void CodeEditor::set_source_path(const QString& path) {
    if (language_.path == path)
        return;
    language_.path = path;
    lsp_.open(language_.id, path, language_.graph_modules);
    analysis_.start(0);
}
void CodeEditor::install_wrap_action(QToolBar* toolbar) {
    wrap_ = caption(
        toolbar->addAction(editor_icon(toolbar->palette(), ToolIcon::wrap), ui("Word wrap")),
        "Word wrap");
    wrap_->setObjectName("program-wrap");
    wrap_->setCheckable(true);
    wrap_->setShortcut(QKeySequence("Alt+Z"));
    set_word_wrap(AppSettings().value("editor/wordWrap", false).toBool());
    connect(wrap_, &QAction::toggled, this, [this](bool enabled) {
        AppSettings().setValue("editor/wordWrap", enabled);
        set_word_wrap(enabled);
    });
}
void CodeEditor::set_word_wrap(bool enabled) {
    if (condition_editor_)
        return;
    if (wrap_) {
        const QSignalBlocker block(wrap_);
        wrap_->setChecked(enabled);
    }
    setLineWrapMode(enabled ? QPlainTextEdit::WidgetWidth : QPlainTextEdit::NoWrap);
    gutter_.update();
}
void CodeEditor::set_type_hints(bool enabled) {
    if (show_types_ == enabled)
        return;
    show_types_ = enabled;
    if (language_.id == "casio-python")
        analyze_tokens();
}
QFont CodeEditor::hint_font() const {
    auto f = font();
    f.setPointSizeF(std::max(6.0, f.pointSizeF() * .85));
    text_style(Ink::inlay_type).apply(f);
    return f;
}
int CodeEditor::hint_width(const QString& label) const {
    return QFontMetrics(hint_font(), this).horizontalAdvance(label) + 10;
}
void CodeEditor::analyze_tokens() {
    if (language_.preview_color || language_.id.isEmpty())
        return;
    constexpr std::array roles{Ink::variable, Ink::function, Ink::parameter, Ink::property,
                               Ink::type,     Ink::module,   Ink::keyword,   Ink::number,
                               Ink::string,   Ink::constant, Ink::function};
    const auto tokens = lsp_.query("semanticTokens/full", textCursor())["data"].toArray();
    QHash<int, QList<Semantic>> marks;
    int row = 0, col = 0;
    for (qsizetype i = 0; i + 4 < tokens.size(); i += 5) {
        const auto type = tokens[i + 3].toInt(-1);
        row += tokens[i].toInt();
        col = (tokens[i].toInt() ? 0 : col) + tokens[i + 1].toInt();
        if (type >= 0 && type < int(roles.size()))
            marks[row].append(Semantic{col, tokens[i + 2].toInt(),
                                       type == 1 && (tokens[i + 4].toInt() & 1)
                                           ? Ink::builtin
                                           : roles[std::size_t(type)]});
    }
    QHash<int, QList<TypeHint>> annotations;
    if (show_types_ && language_.id == "casio-python") {
        const auto inlays = lsp_.query("inlayHint", textCursor()).toArray();
        for (const QJsonValue part : inlays) {
            if (part["kind"].toInt() != 1)
                continue;
            QString label = part["label"].toString();
            for (const QJsonValue piece : part["label"].toArray())
                label += piece["value"].toString();
            label = label.trimmed();
            const int line = part["position"]["line"].toInt(-1);
            const int position_in_line = part["position"]["character"].toInt(-1);
            if (label.isEmpty() || position_in_line <= 0 || line < 0 ||
                position_in_line >= document()->findBlockByNumber(line).length())
                continue;
            annotations[line].append(TypeHint{position_in_line, label});
        }
    }
    set_annotations(std::move(marks), std::move(annotations));
}
void CodeEditor::set_annotations(QHash<int, QList<Semantic>> marks,
                                 QHash<int, QList<TypeHint>> annotations) {
    if (semantic_ == marks && annotations == type_hints_)
        return;
    type_hints_ = std::move(annotations);
    semantic_ = std::move(marks);
    QScopedValueRollback guard(highlighting_, true);
    for (auto* item : document()->findChildren<QSyntaxHighlighter*>())
        item->rehighlight();
}
void CodeEditor::refresh_colors() {
    auto colors = palette();
    colors.setColor(QPalette::Base, color(Ink::background));
    colors.setColor(QPalette::Text, color(Ink::text));
    colors.setColor(QPalette::AlternateBase, color(Ink::gutter));
    // Line numbers need the scheme's contrast even if the application
    // palette uses the opposite light/dark setting.
    auto numbers = color(Ink::text);
    numbers.setAlphaF(0.74f);
    colors.setColor(QPalette::PlaceholderText, numbers);
    colors.setColor(QPalette::Highlight, color(Ink::selection));
    colors.setColor(QPalette::HighlightedText,
                    color(Ink::selection).lightness() < 135 ? Qt::white : Qt::black);
    setPalette(colors);
    zoom_to(zoom_points_);
    mark_line();
}
void CodeEditor::contextMenuEvent(QContextMenuEvent* event) {
    auto* menu = new QMenu(this);
    menu->setAttribute(Qt::WA_DeleteOnClose);
    const auto item = [this, menu](const QString& name, QKeySequence::StandardKey key, auto fn,
                                   bool enabled) {
        auto* action = menu->addAction(name, this, fn);
        if (key != QKeySequence::UnknownKey)
            action->setShortcut(QKeySequence(key));
        action->setEnabled(enabled);
    };
    const bool selected = textCursor().hasSelection();
    if (!isReadOnly()) {
        item(ui("Undo"), QKeySequence::Undo, &QPlainTextEdit::undo, document()->isUndoAvailable());
        item(ui("Redo"), QKeySequence::Redo, &QPlainTextEdit::redo, document()->isRedoAvailable());
        menu->addSeparator();
        item(ui("Cut"), QKeySequence::Cut, &QPlainTextEdit::cut, selected);
    }
    item(ui("Copy"), QKeySequence::Copy, &QPlainTextEdit::copy, selected);
    if (!isReadOnly()) {
        item(ui("Paste"), QKeySequence::Paste, &QPlainTextEdit::paste, canPaste());
        item(
            ui("Delete"), QKeySequence::UnknownKey, [this] { textCursor().removeSelectedText(); },
            selected);
    }
    menu->addSeparator();
    item(ui("Select all"), QKeySequence::SelectAll, &QPlainTextEdit::selectAll,
         !document()->isEmpty());
    menu->popup(event->globalPos());
}
void CodeEditor::set_preview_text(const QString& text) {
    if (text == toPlainText())
        return;
    setPlainText(text);
    analysis_.stop();
    refresh_folds();
    for (auto* highlighter : document()->findChildren<QSyntaxHighlighter*>())
        highlighter->rehighlight();
}
void CodeEditor::configure(CodeLanguage language) {
    language_ = std::move(language);
    close_signature();
    lsp_.open(condition_editor_ || language_.preview_color ? QString{} : language_.id,
              language_.path, language_.graph_modules);
    semantic_.clear();
    type_hints_.clear();
    refresh_colors();
    analysis_.start(80);
    issues_ = {};
    stale_ = true;
    completion_.setCaseSensitivity(language_.sensitivity);
    completion_.popup()->hide();
    resize_gutter();
    refresh_folds();
}
void CodeEditor::zoom_to(int points) {
    QScopedValueRollback guard(highlighting_, true);
    zoom_points_ = std::clamp(points, 8, 40);
    auto face = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    text_style(Ink::text).apply(face);
    face.setPointSize(zoom_points_);
    // Keep the C/O in AC/ON from shaping into a percent-sign ligature.
    face.setStyleStrategy(QFont::PreferNoShaping);
    setFont(face);
    // A new tab can attach a document with the application's proportional
    // font while the editor already uses the requested face. In that case
    // QWidget sends no FontChange, so synchronize the document explicitly.
    if (document()->defaultFont() != font())
        document()->setDefaultFont(font());
    completion_.popup()->setFont(face);
    setTabStopDistance(fontMetrics().horizontalAdvance(QLatin1Char(' ')) * 4);
    for (auto* highlighter : document()->findChildren<QSyntaxHighlighter*>())
        highlighter->rehighlight();
    resize_gutter();
    ensureCursorVisible();
    gutter_.update();
    viewport()->update();
}
void CodeEditor::wheelEvent(QWheelEvent* event) {
    if (event->modifiers() != Qt::ControlModifier) {
        QPlainTextEdit::wheelEvent(event);
        return;
    }
    event->accept();
    const int delta = event->angleDelta().y();
    wheel_remainder_ += delta ? delta : event->pixelDelta().y() * 3;
    const int steps = wheel_remainder_ / 120;
    wheel_remainder_ %= 120;
    if (steps)
        zoom_to(zoom_points_ + steps);
}
void CodeEditor::refresh_folds() {
    if (!stale_)
        return;
    stale_ = false;
    ends_.clear();
    parents_.clear();
    if (language_.folds) {
        ends_ = language_.folds(toPlainText().split(QLatin1Char('\n')));
        QVector<int> stack;
        parents_.reserve(blockCount());
        for (int i = 0; i < blockCount(); ++i) {
            while (!stack.empty() && ends_[stack.back()] < i)
                stack.pop_back();
            parents_.push_back(stack.isEmpty() ? -1 : stack.back());
            if (foldable(i))
                stack.push_back(i);
        }
    }
    apply_folds();
}
void CodeEditor::jump(int line) {
    if (line < 1 || line > blockCount())
        return;
    refresh_folds();
    const auto block = document()->findBlockByNumber(line - 1);
    if (!block.isVisible()) {
        for (int n = parent_header(line - 1); n >= 0; n = parent_header(n))
            document()->findBlockByNumber(n).setUserData(nullptr);
        apply_folds();
    }
    setTextCursor(QTextCursor(block));
    centerCursor();
    setFocus();
}

void CodeEditor::set_diagnostic(int line, const QString& message) {
    error_line_ = line;
    diagnostic_ = message;
    mark_line();
}

void CodeEditor::next_diagnostic(bool reverse) {
    if (analysis_.isActive())
        issues_ = lsp_.query("diagnostic", textCursor())["items"].toArray();
    QList<int> positions;
    if (error_line_ > 0 && error_line_ <= blockCount())
        positions.append(document()->findBlockByNumber(error_line_ - 1).position());
    for (const QJsonValue issue : std::as_const(issues_)) {
        const auto start = issue["range"]["start"];
        const auto row = document()->findBlockByNumber(start["line"].toInt(-1));
        const int column = start["character"].toInt(-1);
        if (row.isValid() && column >= 0 && column < row.length())
            positions.append(row.position() + column);
    }
    if (positions.isEmpty())
        return;
    std::ranges::sort(positions);
    const int here = textCursor().position();
    const auto it = reverse ? std::ranges::lower_bound(positions, here)
                            : std::ranges::upper_bound(positions, here);
    const int destination = reverse ? (it == positions.begin() ? positions.last() : *std::prev(it))
                                    : (it == positions.end() ? positions.first() : *it);
    jump(document()->findBlock(destination).blockNumber() + 1);
    auto cursor = textCursor();
    cursor.setPosition(destination);
    setTextCursor(cursor);
}

void CodeEditor::fold_all(bool collapse) {
    refresh_folds();
    for (auto block = document()->firstBlock(); block.isValid(); block = block.next()) {
        if (foldable(block.blockNumber()))
            set_folded(block, collapse);
    }
    apply_folds();
}

void CodeEditor::indent_selection(bool outdent) {
    completion_.popup()->hide();
    auto selection = textCursor();
    const auto first = document()->findBlock(selection.selectionStart());
    // Selection ends are exclusive. A trailing newline belongs to the preceding row.
    auto last = document()->findBlock(selection.selectionEnd() - int(selection.hasSelection()));
    const bool whole_start =
        selection.hasSelection() && selection.selectionStart() == first.position();
    const bool backwards = selection.position() < selection.anchor();
    QTextCursor change(document());
    change.beginEditBlock();
    for (auto row = last; row.isValid(); row = row.previous()) {
        change.setPosition(row.position());
        if (outdent) {
            const auto text = row.text();
            int remove = 0;
            if (text.startsWith('\t'))
                remove = 1;
            else
                while (remove < 4 && remove < text.size() && text[remove] == ' ')
                    ++remove;
            if (remove) {
                change.setPosition(row.position() + remove, QTextCursor::KeepAnchor);
                change.removeSelectedText();
            }
        } else
            change.insertText(QStringLiteral("    "));
        if (row == first)
            break;
    }
    change.endEditBlock();
    if (whole_start) {
        const auto end = selection.selectionEnd();
        selection.setPosition(backwards ? end : first.position());
        selection.setPosition(backwards ? first.position() : end, QTextCursor::KeepAnchor);
    }
    setTextCursor(selection);
}

void CodeEditor::toggle_comment() {
    if (isReadOnly() || language_.comment.isEmpty())
        return;
    completion_.popup()->hide();
    auto cursor = textCursor();
    const int start = cursor.selectionStart();
    const int end = std::max(start, cursor.selectionEnd() - 1);
    const auto first = document()->findBlock(start);
    const auto last = document()->findBlock(end);
    bool uncomment = true;
    std::vector<int> starts;
    for (auto block = first; block.isValid(); block = block.next()) {
        const auto text = block.text();
        int n = 0;
        while (n < text.size() && text[n].isSpace())
            ++n;
        if (n < text.size()) {
            starts.push_back(block.position() + n);
            uncomment = uncomment && text.mid(n).startsWith(language_.comment);
        }
        if (block == last)
            break;
    }
    cursor.beginEditBlock();
    for (auto it = starts.rbegin(); it != starts.rend(); ++it) {
        cursor.setPosition(*it);
        if (uncomment) {
            for (qsizetype n = 0; n < language_.comment.size(); ++n)
                cursor.deleteChar();
            if (document()->characterAt(*it) == QLatin1Char(' '))
                cursor.deleteChar();
        } else
            cursor.insertText(language_.comment + QLatin1Char(' '));
    }
    cursor.endEditBlock();
}
void CodeEditor::toggle_fold(int header) {
    refresh_folds();
    if (!foldable(header))
        return;
    auto block = document()->findBlockByNumber(header);
    set_folded(block, !block.userData());
    apply_folds();
}
// Handle Tab before QWidget can move focus to another control. Arrow keys
// and mouse selection are handled by QCompleter's normal popup filter.
bool CodeEditor::event(QEvent* event) {
    if (event->type() == QEvent::FocusOut || event->type() == QEvent::WindowDeactivate) {
        dismiss_hint();
        if (!completion_.popup()->isVisible())
            close_signature();
    }
    if (event->type() == QEvent::KeyPress && language_.opens_block && !isReadOnly()) {
        const auto* key = static_cast<QKeyEvent*>(event);
        const auto mods = key->modifiers();
        const bool tab = key->key() == Qt::Key_Tab;
        const bool back = key->key() == Qt::Key_Backtab || (tab && mods == Qt::ShiftModifier);
        if ((mods == Qt::NoModifier || mods == Qt::ShiftModifier) &&
            (back || (tab && textCursor().hasSelection()))) {
            indent_selection(back);
            event->accept();
            return true;
        }
    }
    if (event->type() == QEvent::KeyPress && completion_.popup()->isVisible()) {
        const auto key = static_cast<QKeyEvent*>(event)->key();
        if (key == Qt::Key_Escape || key == Qt::Key_Tab || key == Qt::Key_Return ||
            key == Qt::Key_Enter) {
            const auto match = completion_.popup()->currentIndex().data().toString();
            completion_.popup()->hide();
            if (key != Qt::Key_Escape && !match.isEmpty())
                insert_completion(match);
            event->accept();
            return true;
        }
    }
    return QPlainTextEdit::event(event);
}

void CodeEditor::resizeEvent(QResizeEvent* event) {
    QPlainTextEdit::resizeEvent(event);
    resize_gutter();
}

bool CodeEditor::eventFilter(QObject* target, QEvent* event) {
    if (event->type() == QEvent::Leave && target == popup_ && !completion_.popup()->isVisible())
        dismiss_hint();
    if (event->type() == QEvent::Hide && target == completion_.popup())
        dismiss_hint();
    if (target != &gutter_)
        return QPlainTextEdit::eventFilter(target, event);
    if (language_.edit_breakpoint && event->type() == QEvent::ContextMenu) {
        const auto* context = static_cast<QContextMenuEvent*>(event);
        const int line = cursorForPosition({0, context->pos().y()}).blockNumber() + 1;
        const bool set = breakpoint_conditions().contains(line);
        auto* menu = new QMenu(this);
        menu->setAttribute(Qt::WA_DeleteOnClose);
        menu->addAction(set ? ui("Remove breakpoint") : ui("Add breakpoint"), this,
                        [this, line] { language_.breakpoint(line); });
        menu->addAction(set ? ui("Edit breakpoint…") : ui("Add conditional breakpoint…"), this,
                        [this, line] { edit_breakpoint(line); });
        menu->popup(context->globalPos());
        return true;
    }
    if (language_.edit_breakpoint && event->type() == QEvent::ToolTip) {
        const auto* help = static_cast<QHelpEvent*>(event);
        const auto line = cursorForPosition({0, help->pos().y()}).blockNumber() + 1;
        const auto point = breakpoint_conditions().value(line);
        if (!point.expression.empty() && help->pos().x() < gutter_.width() - fold_width()) {
            const auto label = point.hit_count ? ui("Hit count") : ui("Expression");
            QToolTip::showText(
                help->globalPos(),
                label + "  " + QString::fromStdString(point.expression).toHtmlEscaped(), &gutter_);
            return true;
        }
    }
    if (event->type() == QEvent::MouseButtonPress) {
        const auto* mouse = static_cast<QMouseEvent*>(event);
        if (mouse->button() == Qt::LeftButton) {
            const auto point = mouse->position().toPoint();
            const int n = cursorForPosition({0, point.y()}).blockNumber();
            if (point.x() >= gutter_.width() - fold_width())
                toggle_fold(n);
            else if (language_.breakpoint)
                language_.breakpoint(n + 1);
            else
                jump(n + 1);
            return true;
        }
    }
    if (event->type() != QEvent::Paint)
        return QPlainTextEdit::eventFilter(target, event);
    QPainter painter(&gutter_);
    const auto area = static_cast<QPaintEvent*>(event)->rect();
    painter.fillRect(area, palette().alternateBase());
    painter.setPen(palette().mid().color());
    painter.drawLine(gutter_.width() - 1, area.top(), gutter_.width() - 1, area.bottom());
    const int current = textCursor().blockNumber();
    for (auto block = firstVisibleBlock(); block.isValid(); block = block.next()) {
        if (!block.isVisible())
            continue;
        const auto top = qRound(blockBoundingGeometry(block).translated(contentOffset()).top());
        if (top > area.bottom())
            break;
        const auto number = block.blockNumber();
        const auto* lines = block.layout();
        const int height =
            lines->lineCount() ? qRound(lines->lineAt(0).height()) : fontMetrics().height();
        painter.setPen(
            palette().color(number == current ? QPalette::Text : QPalette::PlaceholderText));
        if (number + 1 == error_line_)
            painter.setPen(error_color());
        painter.drawText(0, top, gutter_.width() - fold_width() - 3, height,
                         Qt::AlignRight | Qt::AlignVCenter, QString::number(number + 1));
        const auto marker = std::ranges::find_if(breakpoints_, [number](const auto& point) {
            return point.first.blockNumber() == number;
        });
        if (marker != breakpoints_.end()) {
            painter.save();
            painter.setRenderHint(QPainter::Antialiasing);
            painter.setPen(Qt::NoPen);
            painter.setBrush(color(Ink::breakpoint));
            painter.drawEllipse(QPoint(8, top + height / 2), 5, 5);
            if (!marker->second.expression.empty()) {
                painter.setBrush(palette().alternateBase());
                painter.drawEllipse(QPoint(8, top + height / 2), 2, 2);
            }
            painter.restore();
        }
        if (foldable(number)) {
            painter.save();
            painter.setRenderHint(QPainter::Antialiasing);
            painter.translate(gutter_.width() - fold_width() / 2, top + height / 2);
            if (block.userData())
                painter.rotate(-90);
            painter.setPen(QPen(palette().color(QPalette::Text), 1.4, Qt::SolidLine, Qt::RoundCap,
                                Qt::RoundJoin));
            painter.drawPolyline(QPolygonF{{-4, -2}, {0, 2}, {4, -2}});
            painter.restore();
        }
    }
    return true;
}

void CodeEditor::paintEvent(QPaintEvent* event) {
    QPlainTextEdit::paintEvent(event);
    QPainter painter(viewport());
    for (auto block = firstVisibleBlock(); block.isValid(); block = block.next()) {
        if (!block.isVisible())
            continue;
        const auto geometry = blockBoundingGeometry(block).translated(contentOffset());
        if (geometry.top() > event->rect().bottom())
            break;
        if (glyphs().available())
            paint_tokens(painter, block, geometry.topLeft());
        if (!type_hints_.isEmpty()) {
            painter.save();
            painter.setFont(hint_font());
            const auto items = hints(block.blockNumber());
            for (const auto& hint : items) {
                if (hint.column >= block.length())
                    continue;
                QTextCursor at(block);
                at.setPosition(block.position() + hint.column);
                const auto edge = cursorRect(at);
                const int w = hint_width(hint.label);
                const QRect area(edge.left() - w + 2, edge.top() + 1, w - 4, edge.height() - 2);
                const QColor backdrop = color(Ink::inlay_background);
                painter.setPen(Qt::NoPen);
                painter.setBrush(backdrop);
                painter.drawRoundedRect(area, 3, 3);
                painter.setPen(color(Ink::inlay_type));
                painter.drawText(area, Qt::AlignCenter | Qt::TextSingleLine, hint.label);
            }
            painter.restore();
        }
        if (!block.userData())
            continue;
        QTextCursor end(block);
        end.movePosition(QTextCursor::EndOfBlock);
        auto tag = cursorRect(end).translated(6, 0);
        tag.setWidth(fontMetrics().horizontalAdvance(QStringLiteral(" … ")));
        auto shade = palette().color(QPalette::Highlight);
        shade.setAlpha(48);
        painter.fillRect(tag, shade);
        painter.setPen(palette().color(QPalette::Text));
        painter.drawText(tag, Qt::AlignCenter, QStringLiteral("…"));
    }
}

int CodeEditor::definition_at(const QTextCursor& cursor) const {
    const auto line = target(cursor).value("range")["start"]["line"];
    return line.isDouble()        ? line.toInt() + 1
           : language_.definition ? language_.definition(cursor)
                                  : 0;
}
void CodeEditor::update_pointer(const QPoint& pos, bool ctrl) {
    int start = -1, end = -1;
    if (ctrl && viewport()->rect().contains(pos)) {
        auto cursor = cursorForPosition(pos);
        if (qAbs(cursorRect(cursor).left() - pos.x()) <= fontMetrics().height() &&
            definition_at(cursor) > 0) {
            const auto range = lsp_.query("hover", cursor)["range"];
            if (range.isObject() && range["start"]["line"].toInt() == cursor.blockNumber()) {
                start = cursor.block().position() + range["start"]["character"].toInt();
                end = cursor.block().position() + range["end"]["character"].toInt();
            } else {
                cursor.select(QTextCursor::WordUnderCursor);
                start = cursor.selectionStart();
                end = cursor.selectionEnd();
            }
        }
    }
    if (start != link_start_ || end != link_end_) {
        link_start_ = start;
        link_end_ = end;
        mark_line();
    }
    const auto shape = start >= 0 && end > start ? Qt::PointingHandCursor : Qt::IBeamCursor;
    if (viewport()->cursor().shape() != shape)
        viewport()->setCursor(shape);
}
void CodeEditor::keyReleaseEvent(QKeyEvent* event) {
    if (event->key() == Qt::Key_Control)
        update_pointer({}, false);
    QPlainTextEdit::keyReleaseEvent(event);
}
void CodeEditor::keyPressEvent(QKeyEvent* event) {
    if (event->key() == Qt::Key_Control)
        update_pointer(viewport()->mapFromGlobal(QCursor::pos()), true);
    if (event->key() == Qt::Key_Escape && (signature_->isVisible() || popup_->isVisible())) {
        close_signature();
        dismiss_hint();
        return;
    }
    if (event->key() == Qt::Key_0 && event->modifiers() == Qt::ControlModifier) {
        wheel_remainder_ = 0;
        zoom_to(12);
        return;
    }
    if (event->key() == Qt::Key_Space &&
        event->modifiers() == (Qt::ControlModifier | Qt::ShiftModifier)) {
        signature_help();
        return;
    }
    if (signature_->isVisible() && event->modifiers() == Qt::AltModifier &&
        (event->key() == Qt::Key_Up || event->key() == Qt::Key_Down)) {
        signature_help(event->key() == Qt::Key_Up ? -1 : 1);
        return;
    }
    if ((event->key() == Qt::Key_Down || event->key() == Qt::Key_Up) &&
        (event->modifiers() == Qt::NoModifier || event->modifiers() == Qt::ShiftModifier) &&
        !completion_.popup()->isVisible()) {
        const bool down = event->key() == Qt::Key_Down;
        auto cursor = textCursor();
        auto next = down ? cursor.block().next() : cursor.block().previous();
        while (next.isValid() && !next.isVisible())
            next = down ? next.next() : next.previous();
        const auto* layout = cursor.block().layout();
        const auto visual = layout->lineForTextPosition(cursor.positionInBlock());
        if (!next.isValid() &&
            (!visual.isValid() || visual.lineNumber() == (down ? layout->lineCount() - 1 : 0))) {
            cursor.movePosition(down ? QTextCursor::EndOfBlock : QTextCursor::StartOfBlock,
                                event->modifiers() == Qt::ShiftModifier ? QTextCursor::KeepAnchor
                                                                        : QTextCursor::MoveAnchor);
            setTextCursor(cursor);
            return;
        }
    }
    if (token_editor() && edit_token(event))
        return;
    if (event->key() == Qt::Key_Space && event->modifiers() == Qt::ControlModifier) {
        complete(true);
        return;
    }
    dismiss_hint();
    if (language_.opens_block && !isReadOnly() && event->modifiers() == Qt::NoModifier &&
        !textCursor().hasSelection()) {
        const auto position = textCursor().positionInBlock();
        if (event->key() == Qt::Key_Tab) {
            insertPlainText(QString(4 - position % 4, QLatin1Char(' ')));
            return;
        }
        if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {
            auto cursor = textCursor();
            const auto prefix = cursor.block().text().left(position);
            qsizetype spaces = 0;
            while (spaces < prefix.size() && prefix.at(spaces).isSpace())
                ++spaces;
            auto indent = prefix.left(spaces);
            if (language_.opens_block(prefix.trimmed()))
                indent += QStringLiteral("    ");
            cursor.beginEditBlock();
            cursor.insertBlock();
            cursor.insertText(indent);
            cursor.endEditBlock();
            setTextCursor(cursor);
            return;
        }
    }
    QPlainTextEdit::keyPressEvent(event);
    if (event->text() == "(" || event->text() == "," ||
        (event->text() == " " && language_.id != "casio-python")) {
        if (event->text() == "(")
            overload_ = -1;
        signature_help();
        if (language_.id != "casio-python" && signature_->isVisible() && event->text() != " ") {
            completion_.popup()->hide();
            return;
        }
    }
    if (event->key() == Qt::Key_Backspace ||
        (!event->text().isEmpty() && event->text().front().isPrint() &&
         !(event->modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier))))
        complete(false);
    else
        completion_.popup()->hide();
}

int CodeEditor::fold_width() const {
    return std::max(18, fontMetrics().height());
}
QColor CodeEditor::error_color() const {
    return color(Ink::error);
}
bool CodeEditor::foldable(int n) const {
    return n >= 0 && n < ends_.size() && ends_[n] > n && ends_[n] < blockCount();
}
int CodeEditor::parent_header(int n) const {
    return n >= 0 && n < parents_.size() ? parents_[n] : -1;
}

QJsonObject CodeEditor::target(const QTextCursor& cursor) const {
    auto location = lsp_.query("definition", cursor).toObject();
    const auto uri = location["uri"].toString();
    if (!uri.isEmpty() && uri != lsp_.uri()) {
        const auto file = QUrl(uri).toLocalFile();
        if (!language_.open_definition || !file.endsWith(".py", Qt::CaseInsensitive) ||
            !QFileInfo(file).isFile())
            return {};
    }
    return location;
}
void CodeEditor::follow(const QTextCursor& cursor) {
    const auto location = target(cursor);
    const auto uri = location["uri"].toString();
    if (!uri.isEmpty() && uri != lsp_.uri() && language_.open_definition) {
        const auto open = language_.open_definition;
        open(QUrl(uri).toLocalFile(), location["range"]["start"]["line"].toInt() + 1);
    } else
        jump(definition_at(cursor));
}
QString CodeEditor::manual_symbol() const {
    auto cursor = textCursor();
    const auto line = cursor.block().text();
    const int pos = cursor.positionInBlock();
    if (token_editor()) {
        for (const auto& part : basic_tokens_in(line.toStdString())) {
            if (part.start <= pos && pos < part.end && part.code > 32)
                return line.mid(part.start, part.end - part.start).trimmed().section('(', 0, 0);
        }
    }
    int start = pos, end = pos;
    while (start && token(line[start - 1]))
        --start;
    while (end < line.size() && token(line[end]))
        ++end;
    if (start == end)
        return {};
    auto word = line.mid(start, end - start);
    if (language_.id != "casio-python")
        return word;
    cursor.setPosition(cursor.block().position() + start);
    const auto destination = lsp_.query("definition", cursor);
    const auto uri = destination["uri"].toString();
    // A project definition can shadow a built-in or an imported function.
    if (uri == lsp_.uri() || uri.endsWith(".py", Qt::CaseInsensitive))
        return {};
    if (uri.endsWith(".pyi")) {
        const auto path = QUrl(uri).path();
        auto module = QFileInfo(path).completeBaseName();
        if (module == "__init__")
            module = path.section('/', -2, -2);
        // ty's declaration names retain the actual function in renamed
        // imports (root : def sqrt(...)) and identify bound method owners.
        const auto declaration = lsp_.query("hover", cursor)["contents"][0]["value"].toString();
        static const QRegularExpression function(R"(\bdef\s+(\w+))");
        const auto match = function.match(declaration);
        const auto member = match.hasMatch() ? match.captured(1) : word;
        if (module == "builtins") {
            static const QRegularExpression method(R"(^bound method (\w+))");
            const auto bound = method.match(declaration);
            return bound.hasMatch() ? bound.captured(1) + "." + member : member;
        }
        if (module == "pyplot")
            module = "matplotlib.pyplot";
        return module + "." + member;
    }
    // A fully qualified spelling also works when the server is unavailable.
    while (start && (token(line[start - 1]) || line[start - 1] == '.'))
        --start;
    return line.mid(start, end - start);
}

void CodeEditor::go_to_definition() {
    follow(textCursor());
}
void CodeEditor::set_folded(QTextBlock block, bool collapse) {
    // Keeping state on the header block preserves nested folds and lets
    // them follow their source when lines are inserted or removed.
    if (collapse != bool(block.userData()))
        block.setUserData(collapse ? new QTextBlockUserData : nullptr);
}
void CodeEditor::fold_current(bool collapse) {
    refresh_folds();
    int n = textCursor().blockNumber();
    while (n >= 0 &&
           (!foldable(n) || bool(document()->findBlockByNumber(n).userData()) == collapse))
        n = parent_header(n);
    if (n >= 0)
        toggle_fold(n);
}
void CodeEditor::apply_folds() {
    int hide_until = -1;
    int owner = -1;
    bool changed = false;
    const auto cursor = textCursor().blockNumber();
    int move_to = -1;
    for (auto block = document()->firstBlock(); block.isValid(); block = block.next()) {
        const int n = block.blockNumber();
        const bool visible = n > hide_until;
        if (block.userData() && !foldable(n))
            set_folded(block, false);
        if (visible && block.userData()) {
            hide_until = ends_[n];
            owner = n;
        }
        if (!visible && n == cursor)
            move_to = owner;
        if (block.isVisible() != visible) {
            block.setVisible(visible);
            block.setLineCount(visible ? 1 : 0);
            changed = true;
        }
    }
    if (changed) {
        const QSignalBlocker blocker(this);
        document()->markContentsDirty(0, document()->characterCount());
        document()->documentLayout()->documentSizeChanged(
            document()->documentLayout()->documentSize());
    }
    if (move_to >= 0)
        setTextCursor(QTextCursor(document()->findBlockByNumber(move_to)));
    gutter_.update();
    viewport()->update();
}

void CodeEditor::insert_completion(const QString& completion) {
    if (isReadOnly())
        return;
    auto cursor = textCursor();
    const auto line = cursor.block().text();
    auto end = cursor.positionInBlock();
    while (end < line.size() && token(line[end]))
        ++end;
    // Replace the entire token, even when editing in the middle of AC/ON.
    const auto start = cursor.position() - int(completion_prefix_.size());
    if (start < cursor.block().position())
        return;
    const auto item = completion_items_.value(completion);
    auto replacement = item.value("insertText").toString(completion);
    const auto before = line.left(start - cursor.block().position());
    if (item["kind"].toInt() == 12 && (before.endsWith('"') || before.endsWith('\''))) {
        const auto quote = before.back();
        // ty returns escaped literal contents. Preserve existing escapes
        // (e.g. \n) and protect only an unescaped delimiter of our own.
        for (qsizetype i = 0; i < replacement.size(); ++i) {
            if (replacement.at(i) == '\\')
                ++i;
            else if (replacement.at(i) == quote) {
                replacement.insert(i, '\\');
                ++i;
            }
        }
        for (int i = end; i < line.size(); ++i) {
            if (line.at(i) == '\\')
                ++i;
            else if (line.at(i) == quote) {
                end = i + 1;
                break;
            }
        }
        replacement += quote;
    }
    // LSP ranges are UTF-16 offsets in the original document. Apply them
    // backwards so an import at the start of the token precedes the name.
    struct Edit {
        int first, last;
        QString source;
    };
    QList<Edit> edits;
    const auto offset = [this](const QJsonValue& point) {
        const auto block = document()->findBlockByNumber(point["line"].toInt(-1));
        const int column = point["character"].toInt(-1);
        return !block.isValid() || column < 0 || column >= block.length()
                   ? -1
                   : block.position() + column;
    };
    for (const QJsonValue edit : item["additionalTextEdits"].toArray()) {
        const int first = offset(edit["range"]["start"]), last = offset(edit["range"]["end"]);
        if (first < 0 || first > last || last > start)
            return;
        edits.append({first, last, edit["newText"].toString()});
    }
    std::ranges::stable_sort(edits, {}, &Edit::first);
    cursor.beginEditBlock();
    cursor.setPosition(cursor.block().position() + end);
    cursor.setPosition(start, QTextCursor::KeepAnchor);
    cursor.insertText(replacement);
    for (auto it = edits.crbegin(); it != edits.crend(); ++it) {
        auto where = cursor;
        where.setPosition(it->first);
        where.setPosition(it->last, QTextCursor::KeepAnchor);
        where.insertText(it->source);
    }
    cursor.endEditBlock();
    setTextCursor(cursor);
}

void CodeEditor::resize_gutter() {
    if (condition_editor_) {
        gutter_.hide();
        setViewportMargins(0, 0, 0, 0);
        return;
    }
    const auto rect = contentsRect();
    const auto metrics = fontMetrics();
    int widest = 0;
    for (char digit = '0'; digit <= '9'; ++digit)
        widest = std::max(widest, metrics.horizontalAdvance(QLatin1Char(digit)));
    const int digits = int(QString::number(std::max(99, blockCount())).size());
    const int width = widest * digits + 12 + fold_width() + (language_.breakpoint ? 14 : 0);
    int warning = 0;
    if (external_warning_ && !external_warning_->isHidden()) {
        warning = external_warning_->heightForWidth(rect.width());
        external_warning_->setGeometry(rect.left(), rect.bottom() + 1 - warning, rect.width(),
                                       warning);
    }
    setViewportMargins(width, 0, 0, warning);
    gutter_.setGeometry(rect.left(), rect.top(), width, rect.height() - warning);
}

void CodeEditor::mark_line() {
    QTextEdit::ExtraSelection line;
    auto tint = color(Ink::current);

    line.format.setBackground(tint);
    line.format.setProperty(QTextFormat::FullWidthSelection, true);
    line.cursor = textCursor();
    line.cursor.clearSelection();
    QList<QTextEdit::ExtraSelection> marks{line};
    if (active_line_ > 0 && active_line_ <= blockCount()) {
        line.cursor = QTextCursor(document()->findBlockByNumber(active_line_ - 1));
        auto running = color(Ink::execution);
        running.setAlpha(75);
        line.format.setBackground(running);
        marks.append(line);
    }
    if (error_line_ > 0 && error_line_ <= blockCount()) {
        QTextEdit::ExtraSelection error;
        error.cursor = QTextCursor(document()->findBlockByNumber(error_line_ - 1));
        error.cursor.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
        error.format.setUnderlineStyle(QTextCharFormat::WaveUnderline);
        error.format.setUnderlineColor(error_color());
        marks.append(error);
    }
    for (const QJsonValue issue : std::as_const(issues_)) {
        const auto range = issue["range"];
        const int row = range["start"]["line"].toInt();
        if (row == error_line_ - 1 || row < 0 || row >= blockCount())
            continue;
        const auto block = document()->findBlockByNumber(row);
        QTextEdit::ExtraSelection error;
        error.cursor = QTextCursor(block);
        const auto bound = [&](int offset) {
            return block.position() + std::clamp(offset, 0, block.length() - 1);
        };
        error.cursor.setPosition(bound(range["start"]["character"].toInt()));
        error.cursor.setPosition(bound(range["end"]["character"].toInt()), QTextCursor::KeepAnchor);
        error.format.setUnderlineStyle(QTextCharFormat::WaveUnderline);
        error.format.setUnderlineColor(issue["severity"].toInt(1) == 1 ? error_color()
                                                                       : QColor(192, 128, 24));
        marks.append(error);
    }
    if (link_start_ >= 0 && link_end_ > link_start_ && link_end_ < document()->characterCount()) {
        QTextEdit::ExtraSelection link;
        link.cursor = QTextCursor(document());
        link.cursor.setPosition(link_start_);
        link.cursor.setPosition(link_end_, QTextCursor::KeepAnchor);
        link.format.setUnderlineStyle(QTextCharFormat::SingleUnderline);
        link.format.setUnderlineColor(color(Ink::function));
        marks.append(link);
    }
    if (!search_matches_.isEmpty()) {
        auto search_tint = palette().highlight().color();
        search_tint.setAlpha(80);
        const int end = document()->characterCount();
        // Keep the number of live QTextCursors proportional to the viewport
        // even when a short pattern matches thousands of source lines.
        const auto first = firstVisibleBlock().position();
        const auto last = cursorForPosition(viewport()->rect().bottomRight()).block();
        const int limit = last.position() + last.length();
        auto it = std::lower_bound(search_matches_.cbegin(), search_matches_.cend(), first,
                                   [](const auto& range, int pos) { return range.second < pos; });
        for (; it != search_matches_.cend() && it->first < limit; ++it) {
            const auto [start, stop] = *it;
            if (stop >= end || start == stop)
                continue;
            QTextEdit::ExtraSelection match;
            match.cursor = QTextCursor(document());
            match.cursor.setPosition(start);
            match.cursor.setPosition(stop, QTextCursor::KeepAnchor);
            match.format.setBackground(search_tint);
            marks.append(match);
        }
    }
    setExtraSelections(marks);
    gutter_.update();
}

QList<int> CodeEditor::breakpoint_lines() const {
    return breakpoint_conditions().keys();
}

EditorBreakpoints CodeEditor::breakpoint_conditions() const {
    EditorBreakpoints points;
    for (const auto& [cursor, condition] : breakpoints_) {
        const auto line = cursor.blockNumber() + 1;
        if (line > 0 && (!points.contains(line) || !condition.expression.empty()))
            points.insert(line, condition);
    }
    return points;
}

void CodeEditor::set_breakpoints(const EditorBreakpoints& points, int active) {
    // Keep the condition and marker on one cursor so edits and undo move both.
    breakpoints_.clear();
    for (auto it = points.cbegin(); it != points.cend(); ++it) {
        const auto block = document()->findBlockByNumber(it.key() - 1);
        if (block.isValid())
            breakpoints_.emplaceBack(QTextCursor(block), it.value());
    }
    active_line_ = active;
    mark_line();
}

CodeEditor* CodeEditor::insertion_target() {
    // The strip and the command picker may take focus while an expression
    // is being edited. Never send a symbol to the underlying program then.
    auto* field = dynamic_cast<CodeEditor*>(findChild<QPlainTextEdit*>("breakpoint-condition"));
    return field && field->isVisibleTo(this) ? field : this;
}

void CodeEditor::edit_breakpoint(int line) {
    const auto block = document()->findBlockByNumber(line - 1);
    if (!language_.edit_breakpoint || !block.isValid())
        return;
    if (auto* prev = findChild<QFrame*>("breakpoint-widget"))
        delete prev;
    const auto condition = breakpoint_conditions().value(line);
    auto* bar = new QFrame(this);
    bar->setObjectName("breakpoint-widget");
    bar->setFont(QApplication::font());
    bar->setAutoFillBackground(true);
    bar->setFrameShape(QFrame::StyledPanel);
    auto* layout = new QHBoxLayout(bar);
    layout->setContentsMargins(4, 3, 4, 3);
    auto* kind = new QComboBox(bar);
    kind->setObjectName("breakpoint-kind");
    kind->addItems({ui("Expression"), ui("Hit count")});
    kind->setCurrentIndex(condition.hit_count ? 1 : 0);
    layout->addWidget(kind);
    class ConditionField final : public CodeEditor {
      public:
        using CodeEditor::CodeEditor;
        std::function<void()> submit;
        void keyPressEvent(QKeyEvent* event) override {
            if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {
                event->accept();
                submit();
            } else
                CodeEditor::keyPressEvent(event);
        }
        void insertFromMimeData(const QMimeData* clipboard) override {
            QMimeData line;
            line.setText(clipboard->text().replace('\n', ' ').replace('\r', ' '));
            CodeEditor::insertFromMimeData(&line);
        }
    };
    auto* input = new ConditionField(bar);
    input->condition_editor_ = true;
    input->setObjectName("breakpoint-condition");
    input->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    input->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    input->setTabChangesFocus(true);
    input->zoom_points_ = zoom_points_;
    CodeLanguage expression;
    expression.id = language_.id;
    expression.sensitivity = language_.sensitivity;
    expression.glyphs = language_.glyphs;
    expression.documentation = language_.documentation;
    expression.completions = [this, kind](const QTextCursor&) {
        QStringList names;
        if (kind->currentIndex())
            return names;
        if (token_editor()) {
            for (char letter = 'A'; letter <= 'Z'; ++letter)
                names << QString(QLatin1Char(letter));
            names << "And" << "Or" << "Not";
        } else {
            names << "and" << "or" << "not" << "True" << "False" << "None";
            for (const QJsonValue symbol : lsp_.query("documentSymbol", textCursor()).toArray())
                if (symbol["kind"].toInt() == 13)
                    names << symbol["name"].toString();
            for (auto i = semantic_.cbegin(); i != semantic_.cend(); ++i) {
                const auto code = document()->findBlockByNumber(i.key()).text();
                for (const auto& mark : i.value())
                    if (mark.role == Ink::variable || mark.role == Ink::parameter)
                        names << code.mid(mark.start, mark.length);
            }
            names.removeDuplicates();
        }
        return names;
    };
    input->configure(std::move(expression));
    auto* highlighter = new programs::Highlight(input);
    highlighter->set_python(!token_editor());
    input->setPlainText(QString::fromStdString(condition.expression));
    input->setFixedHeight(input->fontMetrics().height() + 14);
    layout->addWidget(input, 1);
    auto* warning = new QLabel(bar);
    warning->setPixmap(style()->standardIcon(QStyle::SP_MessageBoxWarning).pixmap(16, 16));
    layout->addWidget(warning);
    auto* close = hint(new QToolButton(bar), "Close");
    close->setIcon(style()->standardIcon(QStyle::SP_TitleBarCloseButton));
    close->setAutoRaise(true);
    layout->addWidget(close);
    const auto refresh = [this, input, kind, warning] {
        input->setPlaceholderText(kind->currentIndex() ? QStringLiteral("3")
                                  : token_editor()     ? QStringLiteral("A ≥ 10")
                                                       : QStringLiteral("i % 2 == 0"));
        SourceCondition test(input->toPlainText().trimmed().toStdString(),
                             kind->currentIndex() != 0);
        const auto error = test.valid() ? QString{} : ui("Invalid breakpoint condition.");
        warning->setVisible(!error.isEmpty());
        warning->setToolTip(error);
        input->setToolTip(error);
        input->setAccessibleDescription(error);
    };
    connect(input, &QPlainTextEdit::textChanged, bar, refresh);
    connect(kind, &QComboBox::currentIndexChanged, bar, refresh);
    refresh();
    auto* cancel = new QShortcut(QKeySequence(Qt::Key_Escape), bar);
    cancel->setContext(Qt::WidgetWithChildrenShortcut);
    const auto dismiss = [this, bar] {
        bar->hide();
        bar->deleteLater();
        setFocus();
    };
    connect(cancel, &QShortcut::activated, bar, dismiss);
    connect(close, &QToolButton::clicked, bar, dismiss);
    connect(this, &QPlainTextEdit::textChanged, bar, [this, bar] {
        if (highlighting_)
            return;
        bar->hide();
        bar->deleteLater();
    });
    input->submit = [this, input, kind, line, dismiss] {
        SourceCondition next(input->toPlainText().trimmed().toStdString(),
                             kind->currentIndex() != 0);
        if (!next.valid()) {
            QToolTip::showText(input->mapToGlobal(input->rect().bottomLeft()), input->toolTip(),
                               input);
            return;
        }
        if (next.expression.empty())
            next.hit_count = false;
        language_.edit_breakpoint(line, std::move(next));
        dismiss();
    };
    const auto rect = cursorRect(QTextCursor(block)).translated(viewport()->pos());
    const int h = bar->sizeHint().height();
    const int y = rect.bottom() + h < height() ? rect.bottom() + 1 : rect.top() - h;
    bar->setGeometry(viewport()->x(), std::max(0, y), viewport()->width(), h);
    bar->show();
    input->setFocus();
    input->selectAll();
}

bool CodeEditor::token(QChar c) const {
    return language_.token ? language_.token(c) : c.isLetterOrNumber() || c == QLatin1Char('_');
}

void CodeEditor::complete(bool manual) {
    const auto cursor = textCursor();
    const auto before = cursor.block().text().left(cursor.positionInBlock());
    auto* popup = completion_.popup();
    if (isReadOnly() || cursor.hasSelection() || language_.id.isEmpty()) {
        popup->hide();
        return;
    }
    auto start = int(before.size());
    while (start && token(before[start - 1]))
        --start;
    const bool python = language_.id == "casio-python";
    // For Literal["light-blue", "light-green"], the replacement starts
    // after the opening quote even if the user has already typed "light-".
    QChar delimiter;
    int opening = -1;
    if (python) {
        for (int i = 0; i < before.size(); ++i) {
            const auto ch = before.at(i);
            if (!delimiter.isNull()) {
                if (ch == '\\')
                    ++i;
                else if (ch == delimiter)
                    delimiter = {};
            } else if (ch == '#')
                break;
            else if (ch == '\'' || ch == '"') {
                delimiter = ch;
                opening = i;
            }
        }
    }
    const bool quoted = !delimiter.isNull();
    if (quoted)
        start = opening + 1;
    const auto prefix = before.mid(start);
    const bool argument =
        python && (before.trimmed().endsWith('(') || before.trimmed().endsWith(',') ||
                   before.trimmed().endsWith('='));
    if (!manual && !argument && !quoted && prefix.isEmpty() &&
        (before.trimmed().isEmpty() || (!before.back().isSpace() && before.back() != '.'))) {
        popup->hide();
        return;
    }
    auto list = language_.completions ? language_.completions(cursor) : QStringList{};
    completion_hints_.clear();
    completion_items_.clear();
    const auto candidates = lsp_.query("completion", cursor).toArray();
    const bool only_choices = quoted || (argument && !manual && prefix.isEmpty());
    if (only_choices)
        list.clear();
    if (language_.id == "casio-python" && start > 0 && before[start - 1] == '.' &&
        !candidates.empty())
        list.clear();
    for (const QJsonValue candidate : candidates) {
        if (only_choices && candidate["kind"].toInt() != 12)
            continue;
        const auto key = candidate["label"].toString();
        if ((python || language_.id == "lua") && !key.isEmpty())
            completion_items_.insert(key, candidate.toObject());
        if (!key.isEmpty()) {
            if (!list.contains(key))
                list.append(key);
            auto detail = candidate["detail"].toString();
            if (language_.id == "lua" && detail.isEmpty())
                detail = candidate["labelDetails"]["description"].toString();
            if (language_.id == "casio-python")
                detail = hints::completion(key, detail, candidate["kind"].toInt());
            completion_hints_[key] = {detail, hints::description(candidate["documentation"]), {}};
        }
    }
    if (language_.id == "casio-python" && !manual && !prefix.isEmpty() && list.contains(prefix)) {
        // A complete identifier is an expression, not a request to replace y with yield.
        popup->hide();
        dismiss_hint();
        return;
    }
    // Qt's prefix proxy would discard boundary matches such as spx for
    // set_pixel. Keep the actual typed prefix for replacement and undo.
    if (python) {
        list.removeIf([&](const QString& label) {
            return quoted ? !label.startsWith(prefix) : completion_score(label, prefix) < 0;
        });
        std::ranges::stable_sort(
            list, {}, [&](const QString& label) { return completion_score(label, prefix); });
    }
    completion_.setCompletionMode(python ? QCompleter::UnfilteredPopupCompletion
                                         : QCompleter::PopupCompletion);
    if (list != options_.stringList())
        options_.setStringList(list);
    completion_prefix_ = prefix;
    completion_.setCompletionPrefix(python ? QString{} : prefix);
    if (!completion_.completionCount() ||
        (!manual && completion_.completionCount() == 1 &&
         completion_.currentCompletion().compare(prefix, language_.sensitivity) == 0)) {
        popup->hide();
        return;
    }
    popup->setCurrentIndex(completion_.completionModel()->index(0, 0));
    auto area = cursorRect();
    area.setWidth(std::max(180, popup->sizeHintForColumn(0) + 30));
    area.translate(viewport()->pos());
    completion_.complete(area);
    show_completion_hint(completion_.currentCompletion());
}

bool CodeEditor::viewportEvent(QEvent* event) {
    switch (event->type()) {
    case QEvent::MouseMove: {
        const auto* mouse = static_cast<QMouseEvent*>(event);
        if (mouse->buttons() == Qt::NoButton) {
            const auto at = mouse->position().toPoint();
            update_pointer(at, mouse->modifiers().testFlag(Qt::ControlModifier));
            if ((at - hover_at_).manhattanLength() > 2 ||
                (!hover_.isActive() && !popup_->isVisible())) {
                dismiss_hint();
                hover_at_ = at;
                hover_.start(320);
            }
        }
        break;
    }
    case QEvent::MouseButtonPress: {
        dismiss_hint();
        const auto* mouse = static_cast<QMouseEvent*>(event);
        if (mouse->button() == Qt::LeftButton && mouse->modifiers() == Qt::ControlModifier &&
            !language_.id.isEmpty()) {
            const int line = definition_at(cursorForPosition(mouse->position().toPoint()));
            if (line > 0) {
                update_pointer({}, false);
                follow(cursorForPosition(mouse->position().toPoint()));
                return true;
            }
        }
        break;
    }
    case QEvent::ToolTip:
        // Avoid the platform's separate tooltip obscuring the definition card.
        return true;
    case QEvent::Leave:
        hover_.stop();
        QTimer::singleShot(180, this, [this] {
            if (!popup_->underMouse() && !viewport()->underMouse() &&
                !completion_.popup()->isVisible())
                dismiss_hint();
        });
        update_pointer({}, false);
        break;
    case QEvent::Hide:
    case QEvent::Wheel:
        close_signature();
        update_pointer({}, false);
        dismiss_hint();
        break;
    default:
        break;
    }
    return QPlainTextEdit::viewportEvent(event);
}

void CodeEditor::dismiss_hint() {
    hover_.stop();
    if (popup_)
        popup_->hide();
}

CodeHint CodeEditor::hint_at(const QTextCursor& cursor) const {
    auto info = language_.hover ? language_.hover(cursor) : CodeHint{};
    const auto values = lsp_.query("hover", cursor)["contents"].toArray();
    const auto declaration =
        values.isEmpty() ? QString{} : values.first().toObject().value("value").toString();
    const bool live =
        info.live && !declaration.startsWith("def ") && !declaration.startsWith("class ");
    const auto location =
        language_.id == "casio-python" && !values.isEmpty() ? target(cursor) : QJsonObject{};
    if (!live && (info.live || !location.isEmpty()))
        info = {};
    if (!values.isEmpty()) {
        bool signature = false;
        for (const QJsonValue part : values) {
            if (part.isString()) {
                if (!live && !info.description.contains(part.toString())) {
                    if (!info.description.isEmpty() && !part.toString().contains(info.description))
                        info.description += "\n" + part.toString();
                    else
                        info.description = part.toString();
                }
            } else if (!signature) {
                if (!live)
                    info.signature = part["value"].toString();
                signature = true;
            } else
                info.example = part["value"].toString();
        }
    }
    if (language_.id == "lua") {
        // EmmyLua returns MarkupContent. Split the fenced signature from
        // the prose so the same card renderer can style both languages.
        if (!values.isEmpty() && values.first()["kind"].toString() == "markdown") {
            auto markdown = info.signature.trimmed();
            info.signature.clear();
            if (markdown.startsWith("```lua\n")) {
                const auto end = markdown.indexOf("\n```", 7);
                if (end >= 0) {
                    info.signature = markdown.mid(7, end - 7).trimmed();
                    markdown = markdown.mid(end + 4).trimmed();
                    if (markdown.startsWith("---"))
                        markdown = markdown.mid(3).trimmed();
                }
            }
            info.description = markdown;
        }
        static const QRegularExpression key(R"lua((["'])([^"'\\\s]+)\1)lua");
        const auto text = cursor.block().text();
        auto match = key.globalMatch(text);
        while (match.hasNext()) {
            const auto item = match.next();
            if (cursor.positionInBlock() < item.capturedStart() ||
                cursor.positionInBlock() >= item.capturedEnd())
                continue;
            const auto label = item.captured(2);
            if (key_images_.isEmpty()) {
                auto* owner = parentWidget();
                while (owner && owner->parentWidget())
                    owner = owner->parentWidget();
                auto* body = owner ? owner->findChild<QWidget*>("calculator-body") : nullptr;
                if (body) {
                    key_images_ = skin_key_images(parentWidget());
                    if (!key_images_.isEmpty())
                        connect(body, &QObject::destroyed, this, [this] { key_images_.clear(); });
                }
            }
            const auto keycap = key_images_.value(label);
            if (!keycap.isNull()) {
                // A literal hover already contains its value. Show the key
                // only once, preserving any diagnostics appended below.
                info = {};
                info.key_image = keycap;
                info.signature = label;
            }
            break;
        }
    }
    if (token_editor()) {
        for (const auto& t : basic_tokens_in(cursor.block().text().toStdString())) {
            if (cursor.positionInBlock() < t.start || cursor.positionInBlock() >= t.end ||
                t.code <= 32)
                continue;
            const auto hex =
                QStringLiteral("0x") +
                QString::number(t.code, 16).toUpper().rightJustified(t.code > 255 ? 4 : 2, '0');
            if (info.signature.isEmpty())
                info.signature = cursor.block().text().mid(t.start, t.end - t.start).trimmed();
            if (!info.description.contains(hex, Qt::CaseInsensitive))
                info.description += (info.description.isEmpty() ? QString{} : "\n") +
                                    QStringLiteral("Casio BASIC   ") + hex;
            break;
        }
    }
    if (language_.id == "casio-python" && !info.signature.isEmpty()) {
        const auto dest = location["uri"].toString();
        if (!dest.isEmpty()) {
            auto ref = ui("Defined on line %1").arg(location["range"]["start"]["line"].toInt() + 1);
            if (dest != lsp_.uri())
                ref = QFileInfo(QUrl(dest).toLocalFile()).fileName() + "  " + ref;
            info.description += (info.description.isEmpty() ? QString{} : "\n") + ref;
        }
    }
    for (const QJsonValue issue : std::as_const(issues_)) {
        auto range = issue["range"];
        if (range["start"]["line"].toInt() != cursor.blockNumber() ||
            range["start"]["character"].toInt() > cursor.positionInBlock() ||
            range["end"]["character"].toInt() < cursor.positionInBlock())
            continue;
        if (!info.description.contains(issue["message"].toString()))
            info.description += "\n" + issue["message"].toString();
    }
    if (cursor.blockNumber() + 1 == error_line_ && !diagnostic_.isEmpty()) {
        if (!info.description.isEmpty())
            info.description.append(QLatin1Char('\n'));
        info.description.append(diagnostic_);
    }
    return info;
}

void CodeEditor::close_signature() {
    parameters_.stop();
    overload_ = -1;
    if (signature_)
        signature_->hide();
}
void CodeEditor::signature_help(int step) {
    parameters_.stop();
    const auto cursor = textCursor();
    if (cursor.hasSelection() || !isVisible()) {
        close_signature();
        return;
    }
    const auto reply = lsp_.query("signatureHelp", cursor).toObject();
    const auto count = int(reply["signatures"].toArray().size());
    if (!count) {
        close_signature();
        return;
    }
    if (step) {
        const auto current = overload_ >= 0 ? overload_ : reply["activeSignature"].toInt();
        overload_ = (current + step + count) % count;
    }
    auto symbol = cursor;
    const auto name = language_.id == "casio-python" ? hints::callee(cursor, &symbol) : QString{};
    auto info = hints::signature(reply, overload_, name);
    if (language_.documentation && !name.isEmpty()) {
        const auto entry = language_.documentation(name.section('.', -1));
        // User-defined functions can shadow a built-in of the same name.
        if (!entry.description.isEmpty() && target(symbol).isEmpty())
            info.description = entry.description;
    }
    if (!completion_.popup()->isVisible())
        dismiss_hint();
    display(signature_, info, viewport()->mapToGlobal(cursorRect().topLeft() - QPoint(0, 4)),
            false);
}
void CodeEditor::show_hint(const CodeHint& info, const QPoint& anchor, bool has_definition) {
    dismiss_hint();
    display(popup_, info, anchor, has_definition, completion_.popup()->isVisible());
}
// ty expands type aliases and truncates large Literal unions in its LSP labels.
// Keep offsets in the original signature; compact only the visible copy.
static CodeHint display_label(CodeHint info) {
    auto& label = info.signature;
    const auto replace_type = [&](const QString& type, const QString& alias) {
        const int at = int(label.indexOf(type));
        if (at < 0 || type.isEmpty())
            return;
        const int delta = int(alias.size() - type.size());
        if (info.active_start > at)
            info.active_start += delta;
        if (info.active_end > at)
            info.active_end += delta;
        label.replace(at, type.size(), alias);
    };
    if (label.startsWith("def open(") &&
        label.contains("file: int | str | bytes | PathLike[str] | PathLike[bytes]")) {
        replace_type("int | str | bytes | PathLike[str] | PathLike[bytes]", "FileDescriptorOrPath");
        replace_type("((str, int, /) -> int)", "_Opener");
        static const QRegularExpression modes(R"(mode: (Literal\[[^\]]+\]))");
        const auto match = modes.match(label);
        if (match.hasMatch() && label.contains(" -> TextIOWrapper"))
            replace_type(match.captured(1), "OpenTextMode");
    }
    static const QRegularExpression omitted(R"(, \.\.\. omitted \d+ literals)");
    const auto truncation = omitted.match(label);
    if (truncation.hasMatch())
        replace_type(truncation.captured(), ", …");
    return info;
}
void CodeEditor::display(QTextBrowser* view, const CodeHint& info, const QPoint& anchor,
                         bool has_definition, bool beside) {
    if (info.signature.isEmpty() && info.description.isEmpty()) {
        view->hide();
        return;
    }
    const auto bg = color(Ink::background);
    const auto fg = color(Ink::text);
    const auto tint = [&](int percent) {
        const auto blend = [&](int a, int b) { return (a * percent + b * (100 - percent)) / 100; };
        return QColor(blend(fg.red(), bg.red()), blend(fg.green(), bg.green()),
                      blend(fg.blue(), bg.blue()))
            .name();
    };
    view->setStyleSheet(
        QStringLiteral(
            "QTextBrowser { color:%1; background:%2; border:1px solid %3; border-radius:5px; }")
            .arg(fg.name(), tint(4), tint(24)));
    InkStyle base;
    base.family = font().family();
    const auto visible = display_label(info);
    view->setAccessibleDescription(info.signature);
    const auto code = [&](bool sample) {
        return QStringLiteral("<div style=\"%1font-size:%2pt;\">%3</div>")
            .arg(base.css(), QString::number(std::min(zoom_points_, 22)),
                 hints::markup(visible, language_.id, sample));
    };
    QStringList pieces;
    if (!info.key_image.isNull()) {
        const auto size = info.key_image.size().scaled(92, 44, Qt::KeepAspectRatio);
        view->document()->addResource(QTextDocument::ImageResource, QUrl("emu98:key"),
                                      info.key_image.scaled(size * view->devicePixelRatioF(),
                                                            Qt::KeepAspectRatio,
                                                            Qt::SmoothTransformation));
        pieces << QStringLiteral("<img src='emu98:key' width='%1' height='%2' valign='middle'> %3")
                      .arg(size.width())
                      .arg(size.height())
                      .arg(info.signature.toHtmlEscaped());
    } else if (!info.signature.isEmpty())
        pieces << code(false);
    if (!info.description.trimmed().isEmpty()) {
        if ((language_.id == "casio-python" || language_.id == "lua") &&
            info.description.contains('\x60')) {
            QTextDocument detail;
            auto body_font = QApplication::font();
            body_font.setPointSize(std::clamp(zoom_points_ - 1, 10, 16));
            detail.setDefaultFont(body_font);
            detail.setMarkdown(info.description.trimmed(), QTextDocument::MarkdownNoHTML);
            for (auto block = detail.begin(); block.isValid(); block = block.next()) {
                for (auto it = block.begin(); !it.atEnd(); ++it) {
                    const auto fragment = it.fragment();
                    if (!fragment.isValid() || !fragment.charFormat().fontFixedPitch())
                        continue;
                    QTextCursor cursor(&detail);
                    cursor.setPosition(fragment.position());
                    cursor.setPosition(fragment.position() + fragment.length(),
                                       QTextCursor::KeepAnchor);
                    QTextCharFormat code_format;
                    code_format.setFontPointSize(body_font.pointSize() + 1);
                    cursor.mergeCharFormat(code_format);
                }
            }
            auto html = QTextDocumentFragment(&detail).toHtml();
            // The fragment contains a complete HTML document. Keep just its body
            // so the active editor theme still governs the surrounding hint.
            pieces << html.section("<!--StartFragment-->", -1).section("<!--EndFragment-->", 0, 0);
        } else
            pieces << info.description.trimmed().toHtmlEscaped().replace('\n', "<br>");
    }
    if (!info.example.isEmpty())
        pieces << code(true);
    if (has_definition)
        pieces << ui("Go to definition (F12 or Ctrl+click)").toHtmlEscaped();
    if (info.total > 1)
        pieces << QStringLiteral("<span style='color:%1'>%2 / %3 &nbsp; Alt+↑ &nbsp; Alt+↓</span>")
                      .arg(tint(75))
                      .arg(info.overload + 1)
                      .arg(info.total);
    const auto available = screen()->availableGeometry().adjusted(6, 6, -6, -6);
    const int cap = std::min(available.width(), beside ? 485 : 680);
    auto prose = QApplication::font();
    prose.setPointSizeF(std::clamp(zoom_points_ - 1, 10, 16));
    view->setFont(prose);
    view->setHtml(pieces.join(QStringLiteral("<hr style='background-color:%1'>").arg(tint(19))));
    auto* doc = view->document();
    doc->setTextWidth(cap - 6);
    const int width = std::min(cap, std::max(260, qCeil(doc->idealWidth()) + 30));
    doc->setTextWidth(width - 24);
    const int height = std::min({available.height(), std::max(175, available.height() * 2 / 3),
                                 qCeil(doc->size().height()) + 6});
    view->resize(width, height);
    auto point = anchor;
    if (view == signature_) {
        point.ry() -= height;
        if (point.y() < available.top())
            point.setY(anchor.y() + fontMetrics().height() + 8);
    } else if (!beside && point.y() + height > available.bottom()) {
        point.ry() -= height + fontMetrics().height() + 8;
    }
    point.setX(std::clamp(point.x(), available.left(), available.right() - width + 1));
    point.setY(std::clamp(point.y(), available.top(), available.bottom() - height + 1));
    view->move(point);
    view->show();
}

void CodeEditor::show_completion_hint(const QString& keyword) {
    const auto* list = completion_.popup();
    if (!language_.documentation || !list->isVisible())
        return;
    const auto right = list->mapToGlobal(QPoint(list->width() + 4, 0));
    const auto available = screen()->availableGeometry();
    const auto anchor =
        right.x() + 480 < available.right() ? right : list->mapToGlobal(QPoint(-494, 0));
    auto hint = language_.documentation(keyword);
    const auto extra = completion_hints_.value(keyword);
    if (!extra.signature.isEmpty())
        hint.signature = extra.signature;
    if (!extra.description.isEmpty() &&
        (hint.description.isEmpty() ||
         (language_.id == "casio-python" && extra.signature.startsWith("def ") &&
          !target(textCursor()).isEmpty()))) {
        hint.description = extra.description;
        hint.example = extra.example;
    }
    show_hint(hint, anchor, false);
}

CodeEditor::WorkingCopy CodeEditor::suspend_external() {
    WorkingCopy copy{std::move(directory_), std::move(external_path_), std::move(external_saved_)};
    detach_external();
    return copy;
}
void CodeEditor::resume_external(WorkingCopy copy) {
    directory_ = std::move(copy.folder);
    if (!copy.path.isEmpty()) {
        watch_external(copy.path, copy.saved);
        read_external();
    }
}
void CodeEditor::detach_external() {
    external_.stop();
    failed_reads_ = 0;
    external_warning_->hide();
    resize_gutter();
    directory_.reset();
    external_path_.clear();
    external_saved_.clear();
}

// Split the command line first. Substitutions are literal fragments of one
// argument, including when a filename contains whitespace or percent signs.
QStringList external_editor_arguments(const QString& pattern, const QString& path, int line,
                                      int column) {
    auto args = QProcess::splitCommand(pattern);
    const auto file = QDir::toNativeSeparators(path);
    bool named = false;
    for (auto& arg : args) {
        QString out;
        for (qsizetype i = 0; i < arg.size(); ++i) {
            if (arg.at(i) == '%' && i + 1 < arg.size()) {
                const auto code = arg.at(i + 1);
                if (code == 'f') {
                    named = true;
                    out += file;
                } else if (code == 'l')
                    out += QString::number(std::max(1, line));
                else if (code == 'c')
                    out += QString::number(std::max(1, column));
                else if (code == '%')
                    out += '%';
                else {
                    out += '%';
                    continue;
                }
                ++i;
            } else
                out += arg.at(i);
        }
        arg = out;
    }
    if (!named)
        args.append(file);
    return args;
}
static QString external_program() {
    auto program = AppSettings().value("editor/externalExecutable").toString().trimmed();
    if (!program.isEmpty())
        return program;
#if defined(Q_OS_WIN)
    program = QStandardPaths::findExecutable(QStringLiteral("notepad.exe"));
#elif defined(Q_OS_MACOS)
    program = QStringLiteral("/usr/bin/open");
#else
    for (const auto& editor :
         {QStringLiteral("code"), QStringLiteral("kate"), QStringLiteral("gedit"),
          QStringLiteral("gnome-text-editor"), QStringLiteral("mousepad"), QStringLiteral("xed")}) {
        program = QStandardPaths::findExecutable(editor);
        if (!program.isEmpty())
            break;
    }
#endif
    return program;
}
bool open_external_editor(const QString& path, int line, int column) {
    const auto program = external_program();
    if (program.isEmpty())
        return path.endsWith(".txt", Qt::CaseInsensitive) &&
               QDesktopServices::openUrl(QUrl::fromLocalFile(path));
    auto args = external_editor_arguments(
        AppSettings().value("editor/externalArguments").toString(), path, line, column);
#ifdef Q_OS_MACOS
    if (AppSettings().value("editor/externalExecutable").toString().trimmed().isEmpty())
        args.prepend("-t");
#endif
    return QProcess::startDetached(program, args);
}

// Always edit a private text copy. Never dispatch a .py through its shell
// association, which on some platforms runs it instead of opening an editor.
void CodeEditor::open_external(const QString& suffix, const QString& name) {
    if (isReadOnly())
        return;
    const auto failed = [&] {
        QMessageBox::warning(this, ui("Open in external editor"),
                             ui("Could not open the working copy in an external editor."));
    };
    if (!directory_)
        directory_ = std::make_unique<QTemporaryDir>();
    if (!directory_->isValid()) {
        failed();
        return;
    }
    // Reopening must never overwrite a working copy we could not import.
    if (!external_path_.isEmpty() && !read_external())
        return;
    auto file = QFileInfo(name).fileName();
    if (file.endsWith(suffix, Qt::CaseInsensitive))
        file.chop(suffix.size());
    static const QRegularExpression invalid(R"([<>:"/\\|?*\x00-\x1f])");
    static const QRegularExpression device(R"(^(?:CON|PRN|AUX|NUL|COM[0-9]|LPT[0-9])(?:\.|$))",
                                           QRegularExpression::CaseInsensitiveOption);
    file = file.trimmed().replace(invalid, "_");
    if (file.isEmpty() || file == "." || file == "..")
        file = QStringLiteral("Emu98");
    if (device.match(file).hasMatch())
        file.prepend('_');
    while (file.toUtf8().size() > 235)
        file.chop(1);
    if (suffix == QStringLiteral(".py") || suffix == QStringLiteral(".bas") ||
        suffix == QStringLiteral(".lua"))
        file += suffix;
    if (external_program().isEmpty())
        file += QStringLiteral(".txt");
    const auto path = external_path_.isEmpty() ? directory_->filePath(file) : external_path_;
    QSaveFile copy(path);
    const auto text = toPlainText();
    const auto bytes = text.toUtf8();
    if (!copy.open(QIODevice::WriteOnly) || copy.write(bytes) != bytes.size() || !copy.commit()) {
        failed();
        return;
    }
    const auto cursor = textCursor();
    const bool ok =
        open_external_editor(path, cursor.blockNumber() + 1, cursor.positionInBlock() + 1);
    if (!ok) {
        failed();
        return;
    }
    watch_external(path, text);
}

void CodeEditor::watch_external(const QString& path, const QString& initial) {
    external_path_ = path;
    external_saved_ = initial;
    external_.start(700);
}

// A save, switch or close may run before the polling timer sees the last write.
// Never remove an unreadable working copy without an explicit decision.
bool CodeEditor::sync_external(bool allow_discard) {
    if (external_path_.isEmpty() || isReadOnly())
        return true;
    failed_reads_ = 1;
    if (read_external())
        return true;
    if (!allow_discard || external_warning_->isHidden())
        return false;
    if (QMessageBox::warning(this, ui("Open in external editor"),
                             external_warning_->text() + "\n" +
                                 ui("Discard the external working copy?"),
                             QMessageBox::Discard | QMessageBox::Cancel,
                             QMessageBox::Cancel) != QMessageBox::Discard)
        return false;
    detach_external();
    return true;
}

bool CodeEditor::read_external() {
    if (isReadOnly() ||
        (QApplication::activeModalWidget() && QApplication::activeModalWidget() != window()))
        return false;
    // Atomic saves can briefly remove the path. Only warn on a repeated failure.
    const auto failure = [this](const QString& message) {
        if (failed_reads_ < 2)
            ++failed_reads_;
        if (failed_reads_ == 2 &&
            (external_warning_->isHidden() || external_warning_->text() != message)) {
            external_warning_->setText(message);
            external_warning_->setToolTip(external_path_);
            external_warning_->show();
            resize_gutter();
        }
        return false;
    };
    constexpr auto limit = 1024 * 1024;
    QFile file(external_path_);
    if (!file.open(QIODevice::ReadOnly))
        return failure(ui("Sync paused. Cannot read the external working copy."));
    const auto bytes = file.read(limit + 1);
    if (file.error() != QFileDevice::NoError)
        return failure(ui("Sync paused. Cannot read the external working copy."));
    if (bytes.size() > limit)
        return failure(ui("Sync paused. The external working copy exceeds 1 MiB."));
    if (bytes.contains('\0') || !bytes.isValidUtf8())
        return failure(
            ui("Sync paused. Save the external working copy as UTF-8 without NUL characters."));
    failed_reads_ = 0;
    if (!external_warning_->isHidden()) {
        external_warning_->hide();
        resize_gutter();
    }
    const auto text =
        QString::fromUtf8(bytes).replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    if (text == external_saved_)
        return true;
    const auto previous = toPlainText();
    const auto base = external_saved_;
    external_saved_ = text;
    if (text == previous)
        return true;
    if (previous != base && QMessageBox::question(this, ui("Open in external editor"),
                                                  ui("Both editors changed this text. Load the "
                                                     "external version? You can undo this change."),
                                                  QMessageBox::Yes | QMessageBox::No,
                                                  QMessageBox::No) != QMessageBox::Yes)
        return true;
    // Preserve cursor and marker positions in unchanged leading and trailing lines.
    int first = 0;
    while (first < previous.size() && first < text.size() && previous[first] == text[first])
        ++first;
    int old_end = int(previous.size()), new_end = int(text.size());
    while (old_end > first && new_end > first && previous[old_end - 1] == text[new_end - 1]) {
        --old_end;
        --new_end;
    }
    QTextCursor change(document());
    change.setPosition(first);
    change.setPosition(old_end, QTextCursor::KeepAnchor);
    change.insertText(text.mid(first, new_end - first));
    return true;
}

} // namespace emu98::desktop
