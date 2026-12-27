#pragma once
#include "code_editor.hpp"
#include "emu98/program_source.hpp"
#include "emu98/runtime.hpp"
#include "localization.hpp"
#include "../../core/basic_tokens.hpp"
#include <QRegularExpression>
#include <QSyntaxHighlighter>
#include <QTextBlock>
#include <QSet>

namespace emu98::desktop {
// Editing and transferring scripts does not require a recognized VM debug
// dispatch site. Leave Python breakpoints gated on the ROM-specific check.
inline bool can_edit_python(const RuntimeObservation& obs) {
    const auto id = obs.profile.id;
    return !obs.loaded || obs.python_available || id == cg50.id || id == cg50au.id ||
           id == graph90e.id || is_cg100_family(id);
}
} // namespace emu98::desktop

namespace emu98::desktop::programs {
inline QString word_at(QTextCursor cursor) {
    cursor.select(QTextCursor::WordUnderCursor);
    return cursor.selectedText();
}
inline QStringList vocabulary(bool python) {
    if (python)
        return QStringLiteral(
                   "def return if elif else for while in break continue range len str int float "
                   "bool list dict tuple set True False None print input enumerate zip map abs min "
                   "max sum round sorted reversed pow type open import from as try except raise "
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
    const auto name = text.trimmed();
    if (name.isEmpty())
        return {};
    if (python) {
        if (name == "print")
            return {"print(value, ...)", ui("Display values in the Python shell."), "print(2 + 3)"};
        if (name == "range")
            return {"range(start, stop, step)",
                    ui("Generate integers up to the stop value, excluding it."),
                    "for i in range(5):\n    print(i)"};
        if (name == "input")
            return {"input(prompt)", ui("Read one line of text."), "n = int(input('n?'))"};
        if (name == "len")
            return {"len(sequence)", ui("Count the items in a sequence."), "len([1, 2, 3])"};
        if (name == "sqrt" || name == "sin" || name == "cos" || name == "tan" || name == "exp" ||
            name == "log" || name == "floor" || name == "ceil" || name == "fabs" ||
            name == "degrees" || name == "radians")
            return {"math." + name + "(x)", {}, "import math\nprint(math." + name + "(1))"};
        if (name == "pi" || name == "e")
            return {"math." + name, {}, "import math\nprint(math." + name + ")"};
        if (name == "randint")
            return {"random.randint(a, b)", {}, "import random\nprint(random.randint(1, 6))"};
        if (name == "def")
            return {"def name(parameters):", ui("Define a function."),
                    "def square(x):\n    return x*x"};
        if (name == "nonlocal")
            return {"nonlocal name", ui("Closure"),
                    "def counter(n):\n    def step():\n        nonlocal n\n        n += 1\n        "
                    "return n\n    return step"};
        if (name == "global")
            return {"global name", ui("Global"), "n = 0\ndef reset():\n    global n\n    n = 0"};
        if (name == "return")
            return {"return [expression]", {}, "def double(x):\n    return 2*x"};
        if (name == "yield")
            return {"yield [expression]",
                    {},
                    "def squares(n):\n    for i in range(n):\n        yield i*i"};
        if (name == "lambda")
            return {"lambda parameters: expression", {}, "square = lambda x: x*x"};
        if (name == "import" || name == "from" || name == "as")
            return {"from module import name [as alias]",
                    {},
                    "import math as m\nfrom math import pi\nprint(m.cos(pi))"};
        if (name == "for" || name == "in" || name == "continue")
            return {"for item in iterable:",
                    {},
                    "for x in range(10):\n    if x == 3:\n        continue\n    print(x)"};
        if (name == "while" || name == "break")
            return {"while condition:", {}, "while True:\n    if input() == 'q':\n        break"};
        if (name == "if" || name == "elif" || name == "else")
            return {"if condition:", ui("Execute a branch according to a condition."),
                    "if x < 0:\n    print(-1)\nelif x == 0:\n    print(0)\nelse:\n    print(1)"};
        if (name == "try" || name == "except" || name == "finally")
            return {"try: … except Exception as error: … finally: …",
                    {},
                    "try:\n    n = int(input())\nexcept ValueError:\n    n = 0"};
        if (name == "del")
            return {"del target", {}, "a = [1, 2, 3]\ndel a[1]"};
        if (name == "set_pixel" || name == "show_screen" || name == "draw_string" ||
            name == "clear_screen" || name == "get_pixel" || name == "casioplot")
            return {name == "draw_string" ? "draw_string(x, y, text, color, size)"
                    : name == "set_pixel" ? "set_pixel(x, y, color)"
                    : name == "get_pixel" ? "get_pixel(x, y)"
                                          : name + "()",
                    ui("Draw on the calculator display with casioplot."),
                    "from casioplot import *\nset_pixel(10, 10)\nshow_screen()"};
    } else {
        if (name == "For" || name == "Next")
            return {"For start→I To end Step n",
                    ui("Repeat the body for each value of the counter."), "For 1→I To 5\nI◢\nNext"};
        if (name == "Locate")
            return {"Locate x,y,value", ui("Display a value at the given column and row."),
                    "Locate 1,1,\"HELLO\""};
        if (name == "If" || name == "Then" || name == "Else" || name == "IfEnd")
            return {"If … Then … Else … IfEnd", ui("Execute a branch according to a condition."),
                    "If A>0\nThen A◢\nIfEnd"};
        if (name == "Prog")
            return {"Prog \"NAME\"", ui("Call a BASIC program from main memory."), "Prog \"TEST\""};
        if (name == "Getkey")
            return {"Getkey", ui("Read the code of the current key, or zero."), "Getkey→K"};
        if (name == "Goto" || name == "Lbl")
            return {"Goto n / Lbl n", ui("Jump to a label in this program."), "Goto 1\nLbl 1"};
        if (name == "→" || name == "->")
            return {"expression→A", ui("Store the value in a variable."), "2+3→A"};
        if (name == "While" || name == "WhileEnd")
            return {"While condition … WhileEnd", ui("Repeat while the condition is true."),
                    "While A<10\nA+1→A\nWhileEnd"};
        if (name == "Do" || name == "LpWhile")
            return {"Do … LpWhile condition", ui("Test the condition after the loop body."),
                    "Do\nA+1→A\nLpWhile A<10"};
        if (name == "List" || name == "Mat" || name == "Dim" || name == "Str")
            return {name,
                    name == "Str"    ? "String"
                    : name == "Mat"  ? "Matrix"
                    : name == "List" ? "List"
                                     : "Integer",
                    name == "Str"    ? "\"ABC\"→Str 1"
                    : name == "Mat"  ? "Mat A[1,2]"
                    : name == "List" ? "{1,2,3}→List 1"
                                     : "Dim List 1→N"};
        if (name == "sin" || name == "cos" || name == "tan" || name == "log" || name == "ln" ||
            name == "Abs" || name == "Int")
            return {name + " x → Real", {}, name + " 1→A"};
        static const auto lookup = [] {
            QHash<QString, u16> table;
            for (const auto& e : basic_tokens::entries) {
                const auto key =
                    QString::fromUtf8(e.text.data(), qsizetype(e.text.size())).trimmed();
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
    }
    return {};
}
inline QVector<int> fold_ranges(const QStringList& rows, bool python) {
    QVector<int> result(rows.size(), -1);
    QList<std::pair<int, int>> stack;
    int last = -1;
    for (int n = 0; n < rows.size(); ++n) {
        auto line = rows[n].trimmed();
        if (line.isEmpty())
            continue;
        if (python) {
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
            if (line.section('#', 0, 0).trimmed().endsWith(':'))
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
        for (const auto& word : vocabulary(value))
            words_.insert(word.trimmed());
        rehighlight();
    }

  protected:
    void highlightBlock(const QString& text) override {

        static const QRegularExpression py(QStringLiteral(
            R"re(#[^\n]*|"(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*'|\b[A-Za-z_]\w*|\b\d+(?:\.\d+)?|[-+*/=<>:])re"));
        static const QRegularExpression basic(QStringLiteral(
            R"re('[^\n]*|"[^"]*"|\b[A-Za-z]+\d*|\d+(?:\.\d+)?|[◢→≠≤≥⇒+*/=<>×÷√−])re"));
        auto matches = (python_ ? py : basic).globalMatch(text);
        while (matches.hasNext()) {
            const auto m = matches.next();
            const auto word = m.captured();
            QTextCharFormat fmt;
            if (word.startsWith(python_ ? '#' : '\''))
                fmt.setForeground(edit_->color(Ink::comment));
            else if (word.startsWith('"') || word.startsWith('\''))
                fmt.setForeground(edit_->color(Ink::string));
            else if (words_.contains(word)) {
                fmt.setForeground(edit_->color(Ink::keyword));
                fmt.setFontWeight(QFont::DemiBold);
            } else if (word.front().isDigit())
                fmt.setForeground(edit_->color(Ink::number));
            else if (!word.front().isLetterOrNumber())
                fmt.setForeground(edit_->color(Ink::op));
            else
                continue;
            setFormat(int(m.capturedStart()), int(m.capturedLength()), fmt);
        }
        const auto marks = edit_->semantic(currentBlock().blockNumber());
        for (const auto& m : marks) {
            if (m.start < 0 || m.start >= text.size() || m.length <= 0 ||
                m.start + m.length > text.size())
                continue;
            auto fmt = format(m.start);
            fmt.setForeground(edit_->color(m.role));
            setFormat(m.start, m.length, fmt);
        }
        if (python_ || !edit_->glyphs().available())
            return;
        for (const auto& t : basic_tokens_in(text.toStdString())) {
            if (!t.code || text[t.start] == '\t')
                continue;
            // Keep the document searchable and accessible. Only glyphs with a
            // verified bitmap are replaced. Preserve all syntax colors.
            auto hide = [this](int pos, int n, u16 code) {
                if (edit_->glyphs().columns(code).empty())
                    return false;
                auto fmt = format(pos);
                fmt.setProperty(QTextFormat::UserProperty, int(code));
                fmt.setProperty(QTextFormat::UserProperty + 1,
                                fmt.hasProperty(QTextFormat::ForegroundBrush)
                                    ? fmt.foreground().color()
                                    : edit_->color(Ink::text));
                if (n > 1) {
                    fmt.setProperty(QTextFormat::UserProperty + 2, n);
                    // An escape is one visual cell even though its source
                    // spelling contains six or eight ASCII characters.
                    const auto advance =
                        QFontMetricsF(edit_->font()).horizontalAdvance(QLatin1Char('0'));
                    fmt.setFontLetterSpacingType(QFont::AbsoluteSpacing);
                    fmt.setFontLetterSpacing(edit_->font().letterSpacing() - advance + advance / n);
                }
                fmt.setForeground(Qt::transparent);
                setFormat(pos, n, fmt);
                return true;
            };
            if ((t.end == t.start + 1 || text[t.start] == '\\') &&
                hide(t.start, t.end - t.start, t.code))
                continue;
            for (int i = t.start; i < t.end; ++i)
                if (text[i].unicode() < 128)
                    hide(i, 1, text[i].unicode());
        }
    }

  private:
    CodeEditor* edit_;
    bool python_ = false;
    QSet<QString> words_;
};
} // namespace emu98::desktop::programs
