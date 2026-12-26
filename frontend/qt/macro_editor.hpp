#pragma once
#include "macro_script.hpp"
#include <QAbstractItemView>
#include <QCompleter>
#include <QFontDatabase>
#include <QKeyEvent>
#include <QPlainTextEdit>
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
    explicit Editor(QWidget* parent)
        : QPlainTextEdit(parent), completion_(commands() + key_names(), this) {
        auto fixed = QFontDatabase::systemFont(QFontDatabase::FixedFont);
        fixed.setStyleStrategy(QFont::PreferNoShaping);
        setFont(fixed);
        setLineWrapMode(QPlainTextEdit::NoWrap);
        setTabStopDistance(fontMetrics().horizontalAdvance(QLatin1Char(' ')) * 4);
        setTabChangesFocus(true);
        new Highlighter(this);
        completion_.setWidget(this);
        completion_.setCaseSensitivity(Qt::CaseInsensitive);
        connect(&completion_, qOverload<const QString&>(&QCompleter::activated), this,
                [this](const QString& completion) {
                    auto cursor = textCursor();
                    cursor.movePosition(QTextCursor::Left, QTextCursor::KeepAnchor,
                                        int(completion_.completionPrefix().size()));
                    cursor.insertText(completion);
                    setTextCursor(cursor);
                });
    }
    void jump(int line) {
        auto block = document()->findBlockByNumber(line - 1);
        if (block.isValid()) {
            setTextCursor(QTextCursor(block));
            centerCursor();
            setFocus();
        }
    }
    void complete() {
        if (isReadOnly())
            return;
        setFocus();
        const auto cursor = textCursor();
        const auto prefix = cursor.block()
                                .text()
                                .left(cursor.positionInBlock())
                                .section(QLatin1Char(' '), -1)
                                .section(QLatin1Char('\t'), -1);
        completion_.setCompletionPrefix(prefix);
        if (!completion_.completionCount()) {
            completion_.popup()->hide();
            return;
        }
        completion_.popup()->setCurrentIndex(completion_.completionModel()->index(0, 0));
        auto area = cursorRect();
        area.setWidth(std::max(180, completion_.popup()->sizeHintForColumn(0) + 30));
        completion_.complete(area);
    }

  protected:
    void keyPressEvent(QKeyEvent* event) override {
        if (completion_.popup()->isVisible() &&
            (event->key() == Qt::Key_Enter || event->key() == Qt::Key_Return ||
             event->key() == Qt::Key_Escape || event->key() == Qt::Key_Tab ||
             event->key() == Qt::Key_Backtab)) {
            event->ignore();
            return;
        }
        if (event->key() == Qt::Key_Space && event->modifiers() == Qt::ControlModifier) {
            complete();
            return;
        }
        QPlainTextEdit::keyPressEvent(event);
        if (event->text().isEmpty() || !event->text().front().isLetterOrNumber()) {
            completion_.popup()->hide();
            return;
        }
        const auto cursor = textCursor();
        const auto before = cursor.block().text().left(cursor.positionInBlock());
        if (!before.contains(QLatin1Char('\'')) && before.size() > 1 &&
            before[before.size() - 2].isLetter())
            complete();
    }

  private:
    QCompleter completion_;
};
} // namespace emu98::desktop::macros
