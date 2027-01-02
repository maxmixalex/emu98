#pragma once

#include "code_editor.hpp"
#include "search_icons.hpp"
#include "localization.hpp"
#include "validated_input.hpp"
#include <QApplication>
#include <QFrame>
#include <QSignalBlocker>
#include <QGridLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QPainter>
#include <QBitArray>
#include "emu98/program_source.hpp"
#include <QLineEdit>
#include <QRegularExpression>
#include <QScopedValueRollback>
#include <QShortcut>
#include "app_settings.hpp"
#include <QStyle>
#include <QTextBlock>
#include <QToolButton>

namespace emu98::desktop {
// A child of the editor, not its scrolling viewport. The source remains
// editable and single and bulk replacements share the document's undo stack.
class EditorFind final : public QFrame {
  public:
    explicit EditorFind(CodeEditor* editor) : QFrame(editor), editor_(editor) {
        hide();
        setObjectName("editor-find");
        setAutoFillBackground(true);
        setFrameShape(QFrame::StyledPanel);
        setFont(QApplication::font());
        auto* layout = new QGridLayout(this);
        layout->setSpacing(2);
        layout->setContentsMargins(3, 3, 3, 3);
        auto button = [&](const char* id, const QString& text, const char* tip, int col,
                          bool check = false, int row = 0) {
            auto* b = hint(new QToolButton(this), tip);
            b->setObjectName(id);
            b->setAccessibleName(ui(tip));
            b->setText(text);
            b->setAutoRaise(true);
            b->setCheckable(check);
            b->setFocusPolicy(Qt::NoFocus);
            layout->addWidget(b, row, col);
            return b;
        };
        expand_ = button("find-expand", {}, "Replace with", 0, true);
        expand_->setIcon(search_chevron(palette(), Qt::RightArrow));
        query_ = placeholder(new QLineEdit(this), "Find in source");
        query_->setObjectName("find-text");
        warning_ = input_warning(query_);
        layout->addWidget(query_, 0, 1);
        layout->setColumnStretch(1, 1);
        sensitive_ = button("find-case", "Aa", "Match case", 2, true);
        sensitive_->setChecked(AppSettings().value("editor/findCaseSensitive", false).toBool());
        connect(sensitive_, &QToolButton::toggled, this,
                [](bool checked) { AppSettings().setValue("editor/findCaseSensitive", checked); });
        whole_ = button("find-whole", "ab", "Match whole word", 3, true);
        auto underlined = whole_->font();
        underlined.setUnderline(true);
        whole_->setFont(underlined);
        regex_ = button("find-regex", ".*", "Use regular expression", 4, true);
        count_ = new QLabel(this);
        count_->setObjectName("find-count");
        count_->setAlignment(Qt::AlignCenter);
        count_->setMinimumWidth(fontMetrics().horizontalAdvance(ui("No matches")) + 6);
        layout->addWidget(count_, 0, 5);
        previous_ = button("find-previous", {}, "Previous match", 6);
        previous_->setIcon(search_chevron(palette(), Qt::UpArrow));
        next_ = button("find-next", {}, "Next match", 7);
        next_->setIcon(search_chevron(palette(), Qt::DownArrow));
        auto* close = button("find-close", {}, "Close", 8);
        close->setIcon(style()->standardIcon(QStyle::SP_TitleBarCloseButton));
        replace_ = placeholder(new QLineEdit(this), "Replace with");
        replace_->setObjectName("replace-text");
        layout->addWidget(replace_, 1, 1, 1, 4);
        once_ = button("replace-once", {}, "Replace match", 6, false, 1);
        all_ = button("replace-all", {}, "Replace all", 7, false, 1);
        once_->setIcon(replace_icon(false));
        all_->setIcon(replace_icon(true));
        for (auto* control : {previous_, next_, close, once_, all_})
            control->setFixedSize(query_->sizeHint().height(), query_->sizeHint().height());
        connect(expand_, &QToolButton::toggled, this, [this] { set_expanded(); });
        connect(query_, &QLineEdit::textChanged, this, [this] { scan(true); });
        for (auto* toggle : {sensitive_, whole_, regex_})
            connect(toggle, &QToolButton::toggled, this, [this] { scan(true); });
        connect(editor_, &QPlainTextEdit::textChanged, this, [this] {
            if (!changing_ && !isHidden())
                scan(false);
        });
        connect(previous_, &QToolButton::clicked, this, [this] { navigate(true); });
        connect(next_, &QToolButton::clicked, this, [this] { navigate(false); });
        connect(once_, &QToolButton::clicked, this, [this] { replace(false); });
        connect(all_, &QToolButton::clicked, this, [this] { replace(true); });
        connect(close, &QToolButton::clicked, this, [this] { dismiss(); });
        editor->installEventFilter(this);
        query_->installEventFilter(this);
        replace_->installEventFilter(this);
        auto bind = [this](const char* keys, const auto& fn) {
            auto* shortcut = new QShortcut(QKeySequence(QString::fromLatin1(keys)), this);
            shortcut->setContext(Qt::WidgetWithChildrenShortcut);
            connect(shortcut, &QShortcut::activated, this, fn);
        };
        bind("Ctrl+Alt+Return", [this] { replace(true); });
        bind("Alt+C", [this] { sensitive_->toggle(); });
        bind("Alt+W", [this] { whole_->toggle(); });
        bind("Alt+R", [this] { regex_->toggle(); });
    }

    void open(bool replace) {
        const bool seed = isHidden() || editor_->hasFocus();
        expand_->setEnabled(!editor_->isReadOnly());
        expand_->setChecked(replace && !editor_->isReadOnly());
        show();
        raise();
        set_expanded();
        if (seed) {
            auto cursor = editor_->textCursor();
            if (!cursor.hasSelection())
                cursor.select(QTextCursor::WordUnderCursor);
            const auto word = cursor.selectedText();
            if (!word.isEmpty() && !word.contains(QChar::ParagraphSeparator)) {
                const QSignalBlocker block(query_);
                query_->setText(regex_->isChecked() ? QRegularExpression::escape(word) : word);
            }
        }
        scan(true);
        auto* field = expand_->isChecked() && !query_->text().isEmpty() ? replace_ : query_;
        field->setFocus();
        field->selectAll();
    }

    void dismiss() {
        if (isHidden())
            return;
        hide();
        editor_->set_search_matches({});
        matches_.clear();
        editor_->setFocus();
    }

    void navigate(bool backwards) {
        if (isHidden()) {
            if (query_->text().isEmpty()) {
                open(false);
                return;
            }
            // F3 resumes the previous query even after moving to a different
            // word or closing the widget. Re-scan against the current undo state.
            scan(false);
            editor_->set_search_matches({});
        }
        if (matches_.isEmpty())
            return;
        const int pos = editor_->textCursor().selectionStart();
        const auto at =
            std::lower_bound(matches_.cbegin(), matches_.cend(), pos,
                             [](const auto& m, int p) { return m.capturedStart() < p; });
        const auto n = at - matches_.cbegin();
        const bool on_match = at != matches_.cend() && at->capturedStart() == pos &&
                              at->capturedEnd() == editor_->textCursor().selectionEnd();
        select(backwards ? n - 1 : n + int(on_match));
    }

  protected:
    bool eventFilter(QObject* target, QEvent* event) override {
        if (!isHidden() && target == editor_ && event->type() == QEvent::Resize)
            position();
        if (isHidden() || event->type() != QEvent::KeyPress)
            return false;
        const auto* key = static_cast<QKeyEvent*>(event);
        if (key->key() == Qt::Key_Escape) {
            dismiss();
            return true;
        }
        if (target != editor_ && (key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter)) {
            if (target == replace_)
                replace(key->modifiers() == (Qt::ControlModifier | Qt::AltModifier));
            else
                navigate(key->modifiers().testFlag(Qt::ShiftModifier));
            return true;
        }
        return false;
    }

  private:
    CodeEditor* editor_;
    QLineEdit *query_, *replace_;
    QLabel* count_;
    QAction* warning_;
    QToolButton *expand_, *sensitive_, *whole_, *regex_, *previous_, *next_, *once_, *all_;
    QList<QRegularExpressionMatch> matches_;
    bool changing_ = false;

    QIcon replace_icon(bool all) const {
        QPixmap image(40, 40);
        image.setDevicePixelRatio(2);
        image.fill(Qt::transparent);
        QPainter p(&image);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(QPen(palette().windowText(), 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawRoundedRect(QRectF(3, 3, 7, 4), 1, 1);
        if (all) {
            p.drawLine(12, 3, 16, 3);
            p.drawPolyline(QPolygonF{{12, 7}, {16, 7}, {16, 5}});
        }
        p.drawPolyline(QPolygonF{{3, 10}, {3, 14}, {8, 14}});
        p.drawPolyline(QPolygonF{{6, 12}, {8, 14}, {6, 16}});
        p.setPen(Qt::NoPen);
        p.setBrush(palette().highlight());
        p.drawRoundedRect(QRectF(10, 11, 8, 6), 1, 1);
        return QIcon(image);
    }
    void position() {
        const auto area = editor_->viewport()->geometry();
        const int w = std::min(area.width(), sizeHint().width() + 48);
        const int h = sizeHint().height();
        const auto cursor = editor_->cursorRect().translated(area.topLeft());
        QRect panel(area.right() - w + 1, area.top(), w, h);
        if (panel.intersects(cursor) && area.height() > h * 2)
            panel.moveBottom(area.bottom());
        setGeometry(panel);
    }
    void set_expanded() {
        const bool expanded = expand_->isChecked();
        expand_->setIcon(search_chevron(palette(), expanded ? Qt::DownArrow : Qt::RightArrow));
        replace_->setVisible(expanded);
        once_->setVisible(expanded);
        all_->setVisible(expanded);
        position();
    }

    void select(qsizetype index) {
        if (matches_.isEmpty())
            return;
        const auto n = matches_.size();
        index = (index + n) % n;
        const auto& m = matches_.at(index);
        QTextCursor cursor(editor_->document());
        cursor.setPosition(int(m.capturedStart()));
        cursor.setPosition(int(m.capturedEnd()), QTextCursor::KeepAnchor);
        auto* focus = QApplication::focusWidget();
        if (!cursor.block().isVisible())
            editor_->jump(cursor.blockNumber() + 1);
        editor_->setTextCursor(cursor);
        editor_->ensureCursorVisible();
        if (focus && isAncestorOf(focus))
            focus->setFocus();
        count_->setText(QString::number(index + 1) + " / " + QString::number(n));
        position();
    }

    void scan(bool move) {
        const auto needle = query_->text();
        QString pattern = regex_->isChecked() ? needle : QRegularExpression::escape(needle);
        if (whole_->isChecked())
            pattern = "(?<!\\w)(?:" + pattern + ")(?!\\w)";
        QRegularExpression re(pattern, QRegularExpression::UseUnicodePropertiesOption |
                                           QRegularExpression::MultilineOption);
        if (!sensitive_->isChecked())
            re.setPatternOptions(re.patternOptions() | QRegularExpression::CaseInsensitiveOption);
        show_input_warning(query_, warning_, re.isValid() ? QString{} : re.errorString());
        matches_.clear();
        QList<QPair<int, int>> ranges;
        const int pos = editor_->textCursor().selectionStart();
        qsizetype first = 0;
        if (!needle.isEmpty() && re.isValid()) {
            // Multi-character BASIC commands occupy a single calculator token.
            // Reject partial matches without retokenizing the block per hit.
            QBitArray interior;
            if (editor_->token_editor()) {
                interior.resize(editor_->document()->characterCount());
                for (auto block = editor_->document()->firstBlock(); block.isValid();
                     block = block.next()) {
                    const auto line = block.text();
                    for (const auto& token : basic_tokens_in(line.toStdString())) {
                        // Commands such as Locate include a trailing separator.
                        // Keep it in place when replacing the command by name.
                        int end = token.end;
                        while (end > token.start && line.at(end - 1).isSpace())
                            --end;
                        for (int i = token.start + 1; i < end; ++i)
                            interior.setBit(block.position() + i);
                    }
                }
            }
            auto it = re.globalMatch(editor_->toPlainText());
            while (it.hasNext()) {
                auto m = it.next();
                const int start = int(m.capturedStart());
                const int end = int(m.capturedEnd());
                if (!interior.isEmpty() && (interior.testBit(start) || interior.testBit(end)))
                    continue;
                if (start < pos)
                    ++first;
                ranges.append({start, end});
                matches_.append(std::move(m));
            }
        }
        editor_->set_search_matches(ranges);
        const bool found = !matches_.isEmpty();
        previous_->setEnabled(found);
        next_->setEnabled(found);
        once_->setEnabled(found && !editor_->isReadOnly());
        all_->setEnabled(once_->isEnabled());
        count_->setText(needle.isEmpty() ? QString{}
                        : !re.isValid()  ? ui("Invalid pattern")
                        : !found         ? ui("No matches")
                                         : QString::number(matches_.size()));
        if (move && found)
            select(first);
        else
            position();
    }

    QString replacement(const QRegularExpressionMatch& m) const {
        if (!regex_->isChecked())
            return replace_->text();
        const auto text = replace_->text();
        QString result;
        for (qsizetype i = 0; i < text.size(); ++i) {
            if (i + 1 < text.size()) {
                const auto next = text.at(i + 1);
                if (text.at(i) == '$' && (next == '$' || next == '&' || next.isDigit())) {
                    ++i;
                    if (next == '$')
                        result += '$';
                    else
                        result += m.captured(next == '&' ? 0 : next.digitValue());
                    continue;
                }
                if (text.at(i) == '\\' && (next == 'n' || next == 't' || next == '\\')) {
                    ++i;
                    result += next == 'n' ? '\n' : next == 't' ? '\t' : '\\';
                    continue;
                }
            }
            result += text.at(i);
        }
        return result;
    }

    void replace(bool all) {
        if (!expand_->isChecked() || editor_->isReadOnly() || matches_.isEmpty())
            return;
        auto cursor = editor_->textCursor();
        const auto n = matches_.size();
        qsizetype target = 0;
        if (!all) {
            while (target < n && matches_.at(target).capturedStart() < cursor.selectionStart())
                ++target;
            if (target == n || matches_.at(target).capturedStart() != cursor.selectionStart() ||
                matches_.at(target).capturedEnd() != cursor.selectionEnd()) {
                select(target);
                return;
            }
        }
        const QScopedValueRollback guard(changing_, true);
        editor_->set_search_matches({});
        cursor.beginEditBlock();
        for (auto i = all ? n : target + 1; i > target;) {
            const auto& m = matches_.at(--i);
            cursor.setPosition(int(m.capturedStart()));
            cursor.setPosition(int(m.capturedEnd()), QTextCursor::KeepAnchor);
            cursor.insertText(replacement(m));
        }
        cursor.endEditBlock();
        editor_->setTextCursor(cursor);
        scan(!all);
    }
};
} // namespace emu98::desktop
