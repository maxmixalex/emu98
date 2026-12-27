#pragma once
#include "macro_script.hpp"
#include <QAbstractItemView>
#include <QCompleter>
#include <QFontDatabase>
#include <QKeyEvent>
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
                          "RESTART CONFIRM FACTORY")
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

    void jump(int line) {
        auto block = document()->findBlockByNumber(line - 1);
        if (block.isValid()) {
            setTextCursor(QTextCursor(block));
            centerCursor();
            setFocus();
        }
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
        if (target != &gutter_ || event->type() != QEvent::Paint)
            return QPlainTextEdit::eventFilter(target, event);
        QPainter painter(&gutter_);
        const auto area = static_cast<QPaintEvent*>(event)->rect();
        painter.fillRect(area, palette().alternateBase());
        painter.setPen(palette().mid().color());
        painter.drawLine(gutter_.width() - 1, area.top(), gutter_.width() - 1, area.bottom());
        const int current = textCursor().blockNumber();
        for (auto block = firstVisibleBlock(); block.isValid(); block = block.next()) {
            const auto top = qRound(blockBoundingGeometry(block).translated(contentOffset()).top());
            if (top > area.bottom())
                break;
            const auto number = block.blockNumber();
            painter.setPen(
                palette().color(number == current ? QPalette::Text : QPalette::PlaceholderText));
            painter.drawText(0, top, gutter_.width() - 8, fontMetrics().height(),
                             Qt::AlignRight | Qt::AlignVCenter, QString::number(number + 1));
        }
        return true;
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

    void insert_completion(const QString& completion) {
        if (isReadOnly())
            return;
        auto cursor = textCursor();
        const auto line = cursor.block().text();
        auto end = cursor.positionInBlock();
        while (end < line.size() && !line[end].isSpace() && line[end] != QLatin1Char('\''))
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
            fontMetrics().horizontalAdvance(QString::number(std::max(99, blockCount()))) + 16;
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
        setExtraSelections({line});
        gutter_.update();
    }

    QStringList candidates(const QStringList& fields) const {
        if (fields.isEmpty()) {
            auto list =
                QStringLiteral("TAP PRESS RELEASE WAIT IF ELSE END REPEAT NEXT RESTART CONFIRM")
                    .split(QLatin1Char(' '));
            if (textCursor().blockNumber() == 0)
                list.prepend(QStringLiteral("NAME"));
            return list;
        }
        const auto& op = fields.front();
        if (op == QStringLiteral("PRESS") || op == QStringLiteral("RELEASE") ||
            op == QStringLiteral("TAP"))
            return keys_;
        if (fields.size() == 1) {
            if (op == QStringLiteral("IF"))
                return {QStringLiteral("AWAKE"), QStringLiteral("GIII"), QStringLiteral("SH3")};
            if (op == QStringLiteral("END"))
                return {QStringLiteral("IF")};
            if (op == QStringLiteral("CONFIRM"))
                return {QStringLiteral("FACTORY")};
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
            (!manual && before.trimmed().isEmpty())) {
            popup->hide();
            return;
        }
        auto start = int(before.size());
        while (start && !before[start - 1].isSpace())
            --start;
        const auto prefix = before.mid(start);
        const auto fields =
            before.left(start).simplified().toUpper().split(QLatin1Char(' '), Qt::SkipEmptyParts);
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
