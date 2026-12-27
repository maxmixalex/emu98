#pragma once
#include "macro_script.hpp"
#include <QAbstractItemView>
#include <QCompleter>
#include <QFontDatabase>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QShortcut>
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

namespace emu98::desktop::macros {
inline QStringList commands() {
    return QStringLiteral("NAME TAP WAIT PRESS RELEASE IF THEN AWAKE GIII SH3 ELSE END REPEAT NEXT "
                          "RESTART CONFIRM FACTORY FUNCTION CALL REM")
        .split(QLatin1Char(' '));
}
class Highlighter final : public QSyntaxHighlighter {
  public:
    explicit Highlighter(QPlainTextEdit* editor)
        : QSyntaxHighlighter(editor->document()),
          dark_(editor->palette().color(QPalette::Base).lightness() < 128) {}

  private:
    bool dark_;
    void highlightBlock(const QString& text) override {
        if (text.size() > 2048)
            return;
        if (is_comment(text.simplified())) {
            setFormat(0, int(text.size()), dark_ ? QColor(0x9fcf96) : QColor(0x327046));
            return;
        }
        static const auto keywords = commands();
        int i = 0;
        while (i < text.size()) {
            if (text[i].isSpace()) {
                ++i;
                continue;
            }
            if (text[i] == QLatin1Char('\'')) {
                setFormat(i, int(text.size()) - i, dark_ ? QColor(0x9fcf96) : QColor(0x327046));
                return;
            }
            const auto start = i;
            while (i < text.size() && !text[i].isSpace() && text[i] != QLatin1Char('\''))
                ++i;
            auto token = text.mid(start, i - start).toUpper();
            if (keywords.contains(token)) {
                QTextCharFormat keyword;
                keyword.setFontWeight(QFont::Bold);
                keyword.setForeground(dark_ ? QColor(0x95ccff) : QColor(0x11519d));
                setFormat(start, i - start, keyword);
            } else if (token.front().isDigit())
                setFormat(start, i - start, dark_ ? QColor(0xffc883) : QColor(0xa34b03));
            else if (key_names().contains(token))
                setFormat(start, i - start, dark_ ? QColor(0xdcb1ff) : QColor(0x773b92));
        }
    }
};
class Editor final : public QPlainTextEdit {
  public:
    Editor(QWidget* parent, std::span<const KeyBinding> bindings)
        : QPlainTextEdit(parent), gutter_(this), completion_(&options_, this) {
        for (const auto& binding : bindings)
            keys_ << QString::fromUtf8(binding.name);
        keys_.sort();
        auto fixed = QFontDatabase::systemFont(QFontDatabase::FixedFont);
        fixed.setStyleStrategy(QFont::PreferNoShaping);
        setFont(fixed);
        setLineWrapMode(QPlainTextEdit::NoWrap);
        setTabStopDistance(fontMetrics().horizontalAdvance(QLatin1Char(' ')) * 4);
        new Highlighter(this);
        gutter_.setObjectName(QStringLiteral("macro-line-numbers"));
        gutter_.installEventFilter(this);
        gutter_.setToolTip(ui("Click a chevron to fold or unfold a block."));
        connect(this, &QPlainTextEdit::textChanged, this, [this] {
            stale_ = true;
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
        bind(QStringLiteral("F8"), [this] { jump(error_line_); });
        bind(QStringLiteral("F12"), [this] { go_to_definition(); });
        connect(this, &QPlainTextEdit::blockCountChanged, this, &Editor::resize_gutter);
        connect(this, &QPlainTextEdit::updateRequest, this, [this](const QRect& area, int dy) {
            if (dy)
                gutter_.scroll(0, dy);
            else
                gutter_.update(0, area.y(), gutter_.width(), area.height());
        });
        connect(this, &QPlainTextEdit::cursorPositionChanged, this, &Editor::mark_line);
        resize_gutter();
        mark_line();
        completion_.setObjectName(QStringLiteral("macro-completion"));
        completion_.setWidget(this);
        completion_.setCaseSensitivity(Qt::CaseInsensitive);
        // Keep the C/O in AC/ON from shaping into a percent-sign ligature.
        completion_.popup()->setFont(fixed);
        connect(&completion_, qOverload<const QString&>(&QCompleter::activated), this,
                &Editor::insert_completion);
    }

    const std::vector<Statement>& structure() {
        if (stale_) {
            stale_ = false;
            statements_.clear();
            functions_.clear();
            if (blockCount() <= max_lines && document()->characterCount() <= max_bytes + 1) {
                statements_ = outline(toPlainText().split(QLatin1Char('\n')));
                for (int i = 0; i < int(statements_.size()); ++i) {
                    const auto& s = statements_[std::size_t(i)];
                    if (s.op == QStringLiteral("FUNCTION") && identifier(s.name))
                        functions_.insert(s.name, i);
                }
            }
            apply_folds();
        }
        return statements_;
    }

    void jump(int line) {
        if (line < 1 || line > blockCount())
            return;
        structure();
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

    void set_diagnostic(int line, const QString& message) {
        error_line_ = line;
        setToolTip(message.toHtmlEscaped());
        mark_line();
    }

    void fold_all(bool collapse) {
        structure();
        for (auto block = document()->firstBlock(); block.isValid(); block = block.next()) {
            if (foldable(block.blockNumber()))
                set_folded(block, collapse);
        }
        apply_folds();
    }

    void toggle_comment() {
        if (isReadOnly())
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
                uncomment = uncomment && text[n] == QLatin1Char('\'');
            }
            if (block == last)
                break;
        }
        cursor.beginEditBlock();
        for (auto it = starts.rbegin(); it != starts.rend(); ++it) {
            cursor.setPosition(*it);
            if (uncomment) {
                cursor.deleteChar();
                if (document()->characterAt(*it) == QLatin1Char(' '))
                    cursor.deleteChar();
            } else
                cursor.insertText(QStringLiteral("' "));
        }
        cursor.endEditBlock();
    }
    void toggle_fold(int header) {
        structure();
        if (!foldable(header))
            return;
        auto block = document()->findBlockByNumber(header);
        set_folded(block, !block.userData());
        apply_folds();
    }
    QString signature() {
        structure();
        const int n = textCursor().blockNumber();
        if (n < 0 || n >= int(statements_.size()))
            return {};
        const auto& s = statements_[std::size_t(n)];
        if (s.op != QStringLiteral("CALL"))
            return {};
        const int target = functions_.value(s.name, -1);
        if (target < 0)
            return {};
        return code_part(document()->findBlockByNumber(target).text()) + QStringLiteral("    F12");
    }

  protected:
    // Handle Tab before QWidget can move focus to another control. Arrow keys
    // and mouse selection are handled by QCompleter's normal popup filter.
    bool event(QEvent* event) override {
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

    void resizeEvent(QResizeEvent* event) override {
        QPlainTextEdit::resizeEvent(event);
        resize_gutter();
    }

    bool eventFilter(QObject* target, QEvent* event) override {
        if (target != &gutter_)
            return QPlainTextEdit::eventFilter(target, event);
        if (event->type() == QEvent::MouseButtonPress) {
            const auto* mouse = static_cast<QMouseEvent*>(event);
            if (mouse->button() == Qt::LeftButton) {
                const auto point = mouse->position().toPoint();
                const int n = cursorForPosition({0, point.y()}).blockNumber();
                if (point.x() >= gutter_.width() - fold_width())
                    toggle_fold(n);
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
            painter.setPen(
                palette().color(number == current ? QPalette::Text : QPalette::PlaceholderText));
            if (number + 1 == error_line_)
                painter.setPen(error_color());
            painter.drawText(0, top, gutter_.width() - fold_width() - 3, fontMetrics().height(),
                             Qt::AlignRight | Qt::AlignVCenter, QString::number(number + 1));
            if (foldable(number)) {
                painter.save();
                painter.setRenderHint(QPainter::Antialiasing);
                painter.translate(gutter_.width() - fold_width() / 2,
                                  top + fontMetrics().height() / 2);
                if (block.userData())
                    painter.rotate(-90);
                painter.setPen(QPen(palette().color(QPalette::Text), 1.4, Qt::SolidLine,
                                    Qt::RoundCap, Qt::RoundJoin));
                painter.drawPolyline(QPolygonF{{-4, -2}, {0, 2}, {4, -2}});
                painter.restore();
            }
        }
        return true;
    }

    void paintEvent(QPaintEvent* event) override {
        QPlainTextEdit::paintEvent(event);
        QPainter painter(viewport());
        for (auto block = firstVisibleBlock(); block.isValid(); block = block.next()) {
            if (!block.isVisible())
                continue;
            const auto geometry = blockBoundingGeometry(block).translated(contentOffset());
            if (geometry.top() > event->rect().bottom())
                break;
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

    void keyPressEvent(QKeyEvent* event) override {
        if (event->key() == Qt::Key_Space && event->modifiers() == Qt::ControlModifier) {
            complete(true);
            return;
        }
        QPlainTextEdit::keyPressEvent(event);
        if (event->key() == Qt::Key_Backspace ||
            (!event->text().isEmpty() && event->text().front().isPrint() &&
             !(event->modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier))))
            complete(false);
        else
            completion_.popup()->hide();
    }

  private:
    QWidget gutter_;
    QStringList keys_;
    QStringListModel options_;
    QCompleter completion_;
    std::vector<Statement> statements_;
    QMap<QString, int> functions_;
    int error_line_ = 0;
    bool stale_ = true;

    int fold_width() const {
        return std::max(18, fontMetrics().height());
    }
    QColor error_color() const {
        return palette().color(QPalette::Base).lightness() < 128 ? QColor(0xff9393)
                                                                 : QColor(0xba2828);
    }
    bool foldable(int n) const {
        return n >= 0 && n < int(statements_.size()) && statements_[std::size_t(n)].last > n;
    }
    int parent_header(int n) const {
        return n >= 0 && n < int(statements_.size()) ? statements_[std::size_t(n)].parent : -1;
    }
    void go_to_definition() {
        structure();
        if (!signature().isEmpty())
            jump(functions_.value(statements_[std::size_t(textCursor().blockNumber())].name) + 1);
    }
    static void set_folded(QTextBlock block, bool collapse) {
        // Keeping state on the header block preserves nested folds and lets
        // them follow their source when lines are inserted or removed.
        if (collapse != bool(block.userData()))
            block.setUserData(collapse ? new QTextBlockUserData : nullptr);
    }
    void fold_current(bool collapse) {
        structure();
        int n = textCursor().blockNumber();
        while (n >= 0 &&
               (!foldable(n) || bool(document()->findBlockByNumber(n).userData()) == collapse))
            n = parent_header(n);
        if (n >= 0)
            toggle_fold(n);
    }
    void apply_folds() {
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
                hide_until = statements_[std::size_t(n)].last;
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

    void insert_completion(const QString& completion) {
        if (isReadOnly())
            return;
        auto cursor = textCursor();
        const auto line = cursor.block().text();
        auto end = cursor.positionInBlock();
        const bool call = line.trimmed().startsWith(QStringLiteral("CALL "), Qt::CaseInsensitive);
        while (end < line.size() && !line[end].isSpace() && line[end] != QLatin1Char('\'') &&
               !(call && QStringLiteral("(),").contains(line[end])))
            ++end;
        // Replace the entire token, even when editing in the middle of AC/ON.
        const auto start = cursor.position() - int(completion_.completionPrefix().size());
        cursor.setPosition(cursor.block().position() + end);
        cursor.setPosition(start, QTextCursor::KeepAnchor);
        cursor.insertText(completion);
        setTextCursor(cursor);
    }

    void resize_gutter() {
        const auto rect = contentsRect();
        const int width =
            fontMetrics().horizontalAdvance(QString::number(std::max(99, blockCount()))) + 12 +
            fold_width();
        setViewportMargins(width, 0, 0, 0);
        gutter_.setGeometry(rect.left(), rect.top(), width, rect.height());
    }

    void mark_line() {
        QTextEdit::ExtraSelection line;
        auto tint = palette().color(QPalette::Highlight);
        tint.setAlpha(26);
        line.format.setBackground(tint);
        line.format.setProperty(QTextFormat::FullWidthSelection, true);
        line.cursor = textCursor();
        line.cursor.clearSelection();
        QList<QTextEdit::ExtraSelection> marks{line};
        if (error_line_ > 0 && error_line_ <= blockCount()) {
            QTextEdit::ExtraSelection error;
            error.cursor = QTextCursor(document()->findBlockByNumber(error_line_ - 1));
            error.cursor.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
            error.format.setUnderlineStyle(QTextCharFormat::WaveUnderline);
            error.format.setUnderlineColor(error_color());
            marks.append(error);
        }
        setExtraSelections(marks);
        gutter_.update();
    }

    QStringList candidates(const QStringList& fields) {
        structure();
        const int n = textCursor().blockNumber();
        const int parent = parent_header(n);
        QStringList parameters;
        for (int i = parent; i >= 0; i = parent_header(i)) {
            const auto& header = statements_[std::size_t(i)];
            if (header.op == QStringLiteral("FUNCTION"))
                parameters = header.args;
        }
        if (fields.isEmpty()) {
            auto list = QStringLiteral("TAP PRESS RELEASE WAIT IF REPEAT RESTART CONFIRM CALL REM")
                            .split(QLatin1Char(' '));
            if (!n)
                list.prepend(QStringLiteral("NAME"));
            if (parent < 0)
                list << QStringLiteral("FUNCTION");
            else {
                const auto& header = statements_[std::size_t(parent)];
                if (header.op == QStringLiteral("IF") &&
                    (header.alternative < 0 || header.alternative == n))
                    list << QStringLiteral("ELSE");
                list << (header.op == QStringLiteral("REPEAT") ? QStringLiteral("NEXT")
                                                               : QStringLiteral("END"));
            }
            return list;
        }
        const auto& op = fields.front();
        if (op == QStringLiteral("CALL") && fields.size() == 1)
            return functions_.keys();
        if (n < 0 || n >= int(statements_.size()))
            return {};
        if (op == QStringLiteral("PRESS") || op == QStringLiteral("RELEASE") ||
            op == QStringLiteral("TAP") || op == QStringLiteral("CALL")) {
            auto options = parameters + keys_;
            if (op == QStringLiteral("RELEASE")) {
                QStringList held;
                for (int i = n - 1; i >= 0; --i) {
                    const auto& previous = statements_[std::size_t(i)];
                    if (previous.parent != parent || previous.op == QStringLiteral("RELEASE"))
                        break;
                    if (previous.op == QStringLiteral("PRESS"))
                        held += previous.args;
                }
                options = held + options;
            }
            options.removeDuplicates();
            if (op == QStringLiteral("PRESS") || op == QStringLiteral("RELEASE"))
                for (qsizetype i = 1; i < fields.size(); ++i)
                    options.removeAll(fields[i]);
            return options;
        }
        if (fields.size() == 1) {
            if (op == QStringLiteral("IF"))
                return {QStringLiteral("AWAKE"), QStringLiteral("GIII"), QStringLiteral("SH3")};
            if (op == QStringLiteral("END") && parent >= 0) {
                const auto& header = statements_[std::size_t(parent)];
                return {header.op == QStringLiteral("FUNCTION") ? QStringLiteral("FUNCTION")
                                                                : QStringLiteral("IF")};
            }
            if (op == QStringLiteral("CONFIRM"))
                return {QStringLiteral("FACTORY")};
            if (op == QStringLiteral("WAIT") || op == QStringLiteral("REPEAT"))
                return parameters;
        }
        if (op == QStringLiteral("IF") && fields.size() == 2)
            return {QStringLiteral("THEN")};
        return {};
    }

    void complete(bool manual) {
        const auto cursor = textCursor();
        const auto before = cursor.block().text().left(cursor.positionInBlock());
        auto* popup = completion_.popup();
        if (isReadOnly() || cursor.hasSelection() || before.contains(QLatin1Char('\'')) ||
            is_comment(before.simplified()) || (!manual && before.trimmed().isEmpty())) {
            popup->hide();
            return;
        }
        const bool call = before.trimmed().startsWith(QStringLiteral("CALL "), Qt::CaseInsensitive);
        auto start = int(before.size());
        while (start && !before[start - 1].isSpace() &&
               !(call &&
                 (before[start - 1] == QLatin1Char('(') || before[start - 1] == QLatin1Char(','))))
            --start;
        const auto prefix = before.mid(start);
        auto fields =
            before.left(start).simplified().toUpper().split(QLatin1Char(' '), Qt::SkipEmptyParts);
        if (call && before.left(start).contains(QLatin1Char('(')) && fields.size() == 1)
            fields << QString{};
        const auto list = candidates(fields);
        if (list != options_.stringList())
            options_.setStringList(list);
        completion_.setCompletionPrefix(prefix);
        if (!completion_.completionCount() ||
            (!manual && completion_.completionCount() == 1 &&
             completion_.currentCompletion().compare(prefix, Qt::CaseInsensitive) == 0)) {
            popup->hide();
            return;
        }
        popup->setCurrentIndex(completion_.completionModel()->index(0, 0));
        auto area = cursorRect();
        area.setWidth(std::max(180, popup->sizeHintForColumn(0) + 30));
        area.translate(viewport()->pos());
        completion_.complete(area);
    }
};
} // namespace emu98::desktop::macros
