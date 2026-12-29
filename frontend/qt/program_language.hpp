#pragma once
#include <QFontDatabase>
#include "code_editor.hpp"
#include "emu98/program_source.hpp"
#include "localization.hpp"
#include "program_hints.hpp"
#include "../../core/basic_tokens.hpp"
#include <QRegularExpression>
#include <QSyntaxHighlighter>
#include <QTextBlock>
#include <QSet>

namespace emu98::desktop::programs {
inline QString word_at(QTextCursor cursor) {
    cursor.select(QTextCursor::WordUnderCursor);
    return cursor.selectedText();
}
inline bool python_builtin_function(const QString& word) {
    // The calculator's callable types (e.g. list, str) keep their type style.
    static const QSet<QString> functions{
        "abs",     "all",        "any",        "bin",       "callable", "chr",    "dir",  "divmod",
        "eval",    "exec",       "getattr",    "globals",   "hasattr",  "hash",   "hex",  "id",
        "input",   "isinstance", "issubclass", "iter",      "len",      "locals", "max",  "min",
        "next",    "oct",        "open",       "ord",       "pow",      "print",  "repr", "round",
        "setattr", "sorted",     "sum",        "__import__"};
    return functions.contains(word);
}
inline QStringList vocabulary(bool python) {
    if (python)
        return QStringLiteral(
                   "def return if elif else for while in break continue range len str int float "
                   "bool list dict tuple set True False None print input zip map abs min "
                   "max sum round sorted pow type open import from as try except raise "
                   "finally pass lambda assert yield class with not and or is global nonlocal del "
                   "math random "
                   "casioplot show_screen clear_screen draw_string set_pixel get_pixel sqrt pi sin "
                   "cos tan log exp floor ceil randint append extend split join")
            .split(' ');
    static const auto tokens = [] {
        QStringList words;
        for (const auto& entry : basic_tokens::entries) {
            auto name = QString::fromUtf8(entry.text.data(), qsizetype(entry.text.size()));
            if (!name.isEmpty() && name.front().isLetter() && name.size() > 1)
                words << name;
        }
        words.removeDuplicates();
        words.sort(Qt::CaseInsensitive);
        return words;
    }();
    return tokens;
}
inline CodeHint describe(const QString& text, bool python) {
    auto name = text.trimmed();
    if (name.endsWith('('))
        name.chop(1);
    if (name.isEmpty())
        return {};
    if (python) {
        const auto dot = name.lastIndexOf('.');
        auto result = reference::lookup(name.mid(dot + 1), true);
        if (dot >= 0 && !result.signature.startsWith(name + '(') &&
            !result.signature.startsWith(name + ':'))
            return {};
        return result;
    }
    auto topic = reference::lookup(name, false);
    if (!topic.signature.isEmpty())
        return topic;
    // Keep the token number available for less common calculator commands.
    static const auto lookup = [] {
        QHash<QString, u16> table;
        for (const auto& e : basic_tokens::entries) {
            auto key = QString::fromUtf8(e.text.data(), qsizetype(e.text.size())).trimmed();
            if (key.endsWith('('))
                key.chop(1);
            if (!key.isEmpty() && !table.contains(key))
                table.insert(key, e.code);
        }
        return table;
    }();
    if (const auto code = lookup.value(name);
        code && (name.size() > 1 || name.front().unicode() > 127))
        return {name,
                QStringLiteral("CASIO BASIC   0x%1")
                    .arg(code, code > 255 ? 4 : 2, 16, QLatin1Char('0')),
                {}};
    return {};
}
// The last non-space character must be a colon outside a string or comment.
// Keep triple-quoted strings and backslash continuations across physical lines.
struct PythonLine {
    bool header, in_code;
};
inline PythonLine scan_python_line(QStringView text, QString& quote) {
    bool colon = false;
    for (qsizetype i = 0; i < text.size(); ++i) {
        const auto c = text.at(i);
        if (!quote.isEmpty()) {
            if (c == '\\') {
                if (++i == text.size())
                    return {false, false};
            } else if (c == quote.front() && text.mid(i).startsWith(quote)) {
                i += quote.size() - 1;
                quote.clear();
            }
        } else if (c == '#')
            return {colon, false};
        else if (c == '"' || c == '\'') {
            quote = text.mid(i, 1).toString();
            if (text.mid(i).startsWith(quote.repeated(3))) {
                quote = quote.repeated(3);
                i += 2;
            }
            colon = false;
        } else if (!c.isSpace())
            colon = c == ':';
    }
    const bool in_code = quote.isEmpty();
    if (quote.size() == 1)
        quote.clear();
    return {colon, in_code};
}
inline bool python_header(const QString& text, QString& quote) {
    return scan_python_line(text, quote).header;
}
inline bool python_code_at(QStringView source, int line, int column) {
    QString quote;
    for (int i = 0; i < line; ++i) {
        const auto end = source.indexOf('\n');
        if (end < 0)
            return false;
        scan_python_line(source.left(end), quote);
        source = source.sliced(end + 1);
    }
    return column >= 0 && column <= source.size() &&
           scan_python_line(source.left(column), quote).in_code;
}

inline QVector<int> fold_ranges(const QStringList& rows, bool python) {
    QVector<int> result(rows.size(), -1);
    QList<std::pair<int, int>> stack;
    int last = -1;
    QString quote;
    for (int n = 0; n < rows.size(); ++n) {
        auto line = rows[n].trimmed();
        if (line.isEmpty())
            continue;
        if (python) {
            const bool continued = !quote.isEmpty();
            const bool header = python_header(rows[n], quote);
            if (continued) {
                last = n;
                continue;
            }
            if (line.startsWith('#'))
                continue;
            int depth = 0;
            for (auto c : rows[n]) {
                if (!c.isSpace())
                    break;
                depth += c == '\t' ? 4 : 1;
            }
            while (!stack.empty() && stack.back().second >= depth) {
                const int start = stack.takeLast().first;
                if (last > start)
                    result[start] = last;
            }
            if (header)
                stack.append({n, depth});
        } else {
            if (line.startsWith('\''))
                continue;
            const auto word = line.section(' ', 0, 0);
            if (word == "Else" && !stack.empty() && stack.last().second == 1) {
                const int start = stack.last().first;
                if (n > start + 1)
                    result[start] = n - 1;
                stack.last() = {n, 2};
            }
            if ((word == "Next" || word == "WhileEnd" || word == "IfEnd" || word == "LpWhile") &&
                !stack.empty())
                result[stack.takeLast().first] = n;
            if (word == "For" || word == "While" || word == "If" || word == "Do")
                stack.append({n, word == "If" ? 1 : 0});
        }
        last = n;
    }
    if (python)
        for (const auto& row : stack)
            if (last > row.first)
                result[row.first] = last;
    return result;
}
class Highlight final : public QSyntaxHighlighter {
  public:
    explicit Highlight(CodeEditor* edit) : QSyntaxHighlighter(edit->document()), edit_(edit) {}
    void set_python(bool value) {
        python_ = value;
        words_.clear();
        for (const auto& word : vocabulary(value)) {
            auto name = word.trimmed();
            if (!value && name.endsWith('('))
                name.chop(1);
            words_.insert(name);
        }
        rehighlight();
    }

  protected:
    void highlightBlock(const QString& text) override {

        static const QRegularExpression py(QStringLiteral(
            R"re(#[^\n]*|"(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*'|\b[A-Za-z_]\w*|\b\d+(?:\.\d+)?|[-+*/=<>:])re"));
        static const QRegularExpression basic(QStringLiteral(
            R"re('[^\n]*|"[^"]*"|\b[A-Za-z]+\d*|\d+(?:\.\d+)?|[◢→≠≤≥⇒+*/=<>×÷√−])re"));
        const auto styled = [&](Ink role) {
            QTextCharFormat fmt;
            fmt.setForeground(edit_->color(role));
            edit_->text_style(role).apply(fmt);
            return fmt;
        };
        auto matches = (python_ ? py : basic).globalMatch(text);
        while (matches.hasNext()) {
            const auto m = matches.next();
            const auto word = m.captured();
            QTextCharFormat fmt;
            if (word.startsWith(python_ ? '#' : '\''))
                fmt = styled(Ink::comment);
            else if (word.startsWith('"') || word.startsWith('\''))
                fmt = styled(Ink::string);
            else if (python_ && python_builtin_function(word))
                fmt = styled(Ink::builtin);
            else if (words_.contains(word)) {
                static const QSet<QString> control{
                    "If",   "Then",  "Else",     "IfEnd", "For",     "To",    "Step",
                    "Next", "While", "WhileEnd", "Do",    "LpWhile", "Break", "Return",
                    "Stop", "Goto",  "Lbl",      "Prog",  "Menu",    "And",   "Or",
                    "Not",  "Xor",   "List",     "Mat",   "Str",     "Ans"};
                fmt = styled(python_ || control.contains(word) ? Ink::keyword : Ink::builtin);
            } else if (word.front().isDigit())
                fmt = styled(Ink::number);
            else if (!word.front().isLetterOrNumber())
                fmt = styled(Ink::op);
            else
                continue;
            setFormat(int(m.capturedStart()), int(m.capturedLength()), fmt);
        }
        const auto marks = edit_->semantic(currentBlock().blockNumber());
        for (const auto& m : marks) {
            if (m.start < 0 || m.start >= text.size() || m.length <= 0 ||
                m.start + m.length > text.size())
                continue;
            setFormat(m.start, m.length, styled(m.role));
        }
        // Reserve space in the layout without adding bytes or cursor stops.
        if (python_) {
            const auto hints = edit_->hints(currentBlock().blockNumber());
            for (const auto& hint : hints) {
                if (hint.column > text.size())
                    continue;
                const auto pos = hint.column - 1;
                auto fmt = format(pos);
                fmt.setFontLetterSpacingType(QFont::AbsoluteSpacing);
                fmt.setFontLetterSpacing(edit_->hint_width(hint.label));
                setFormat(pos, 1, fmt);
            }
            return;
        }
        if (!edit_->glyphs().available())
            return;
        const bool use_text_font = !edit_->text_style(Ink::text).family.isEmpty();
        // The transparent text below a native ROM bitmap supplies its caret
        // cells. A proportional theme font must not distort their advances.
        auto grid = QFontDatabase::systemFont(QFontDatabase::FixedFont);
        grid.setPointSizeF(edit_->font().pointSizeF());
        const auto advance = QFontMetricsF(grid).horizontalAdvance(QLatin1Char('0'));
        for (const auto& t : basic_tokens_in(text.toStdString())) {
            if (!t.code || text[t.start] == '\t')
                continue;
            // Keep the document searchable and accessible. Only glyphs with a
            // verified bitmap are replaced. Preserve all syntax colors.
            auto hide = [this, &grid, advance, use_text_font, &text](int pos, int n, u16 code) {
                auto fmt = format(pos);
                // A scoped family overrides the ROM bitmap. Escape sequences
                // without a Unicode spelling still represent one calculator glyph.
                if ((use_text_font || fmt.hasProperty(QTextFormat::FontFamilies)) &&
                    !(n > 1 && text[pos] == '\\'))
                    return false;
                const auto bitmap = edit_->glyphs().columns(code);
                if (bitmap.empty())
                    return false;
                fmt.setFontFamilies(grid.families());
                fmt.setProperty(QTextFormat::UserProperty, int(code));
                fmt.setProperty(QTextFormat::UserProperty + 1,
                                fmt.hasProperty(QTextFormat::ForegroundBrush)
                                    ? fmt.foreground().color()
                                    : edit_->color(Ink::text));
                if (n > 1 || bitmap.size() > 6) {
                    fmt.setProperty(QTextFormat::UserProperty + 2, n);
                    // Width follows display cells, independently of escape or UTF-16 length.
                    fmt.setFontLetterSpacingType(QFont::AbsoluteSpacing);
                    fmt.setFontLetterSpacing(edit_->font().letterSpacing() - advance +
                                             advance * (qreal(bitmap.size()) / 6.0) / n);
                }
                fmt.setForeground(Qt::transparent);
                setFormat(pos, n, fmt);
                return true;
            };
            if ((t.end == t.start + 1 ||
                 (t.end == t.start + 2 && text[t.start].isHighSurrogate()) ||
                 text[t.start] == '\\') &&
                hide(t.start, t.end - t.start, t.code))
                continue;
            for (int i = t.start; i < t.end;) {
                const int n = text[i].isHighSurrogate() && i + 1 < t.end ? 2 : 1;
                if (text[i].unicode() < 128) {
                    hide(i, 1, text[i].unicode());
                } else {
                    const auto part = basic_tokens_in(text.mid(i, n).toStdString());
                    if (!part.empty() && part.front().code)
                        hide(i, n, part.front().code);
                }
                i += n;
            }
        }
    }

  private:
    CodeEditor* edit_;
    bool python_ = false;
    QSet<QString> words_;
};
} // namespace emu98::desktop::programs
