#pragma once
#include "code_editor.hpp"
#include "localization.hpp"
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
inline int definition(QTextDocument* doc, const QString& word, bool python) {
    if (word.isEmpty())
        return 0;
    const auto match = QRegularExpression(
        python ? QStringLiteral(R"(^\s*(?:(?:def|class)\s+%1\b|%1\s*=(?!=)|for\s+%1\s+in\b))")
                     .arg(QRegularExpression::escape(word))
               : QStringLiteral(R"((?:^\s*Lbl\s+|→|->)\s*%1\b)")
                     .arg(QRegularExpression::escape(word)));
    for (auto b = doc->begin(); b.isValid(); b = b.next())
        if (match.match(b.text()).hasMatch())
            return b.blockNumber() + 1;
    return 0;
}
inline QStringList vocabulary(bool python) {
    if (python)
        return QStringLiteral(
                   "def return if elif else for while in break continue range len str int float "
                   "bool list dict tuple set True False None print input enumerate zip map abs min "
                   "max sum round sorted reversed pow type open import from as try except raise "
                   "finally pass lambda assert yield class with not and or is global math random "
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
inline CodeHint describe(const QString& text, bool python, QTextDocument* doc) {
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
        for (const auto& entry : basic_tokens::entries) {
            auto label =
                QString::fromUtf8(entry.text.data(), qsizetype(entry.text.size())).trimmed();
            if (label == name && (name.size() > 1 || name.front().unicode() > 127))
                return {name,
                        QStringLiteral("CASIO BASIC   0x%1")
                            .arg(entry.code, entry.code > 255 ? 4 : 2, 16, QLatin1Char('0')),
                        {}};
        }
    }
    const int line = definition(doc, name, python);
    if (line > 0)
        return {doc->findBlockByNumber(line - 1).text().trimmed(),
                ui("Defined on line %1").arg(line),
                {}};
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
            if ((word == "Next" || word == "WhileEnd" || word == "IfEnd" || word == "LpWhile") &&
                !stack.empty())
                result[stack.takeLast().first] = n;
            if (word == "For" || word == "While" || word == "If" || word == "Do")
                stack.append({n, 0});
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
        const bool dark = edit_->palette().base().color().lightness() < 128;
        static const QRegularExpression py(QStringLiteral(
            R"re(#[^\n]*|"(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*'|\b[A-Za-z_]\w*|\b\d+(?:\.\d+)?|[-+*/=<>:])re"));
        static const QRegularExpression basic(QStringLiteral(
            R"re('[^\n]*|"[^"]*"|\b[A-Za-z]+\d*|\d+(?:\.\d+)?|[◢→≠≤≥⇒+*/=<>×÷√])re"));
        auto matches = (python_ ? py : basic).globalMatch(text);
        while (matches.hasNext()) {
            const auto m = matches.next();
            const auto word = m.captured();
            QTextCharFormat fmt;
            if (word.startsWith(python_ ? '#' : '\''))
                fmt.setForeground(QColor(dark ? "#80bd90" : "#317040"));
            else if (word.startsWith('"') || word.startsWith('\''))
                fmt.setForeground(QColor(dark ? "#ffbd8e" : "#a34415"));
            else if (words_.contains(word)) {
                fmt.setForeground(QColor(dark ? "#79b8ff" : "#004aaf"));
                fmt.setFontWeight(QFont::DemiBold);
            } else if (word.front().isDigit())
                fmt.setForeground(QColor(dark ? "#b8dda3" : "#147653"));
            else if (!word.front().isLetterOrNumber())
                fmt.setForeground(QColor(dark ? "#df9dff" : "#8a318d"));
            else
                continue;
            setFormat(int(m.capturedStart()), int(m.capturedLength()), fmt);
        }
    }

  private:
    CodeEditor* edit_;
    bool python_ = false;
    QSet<QString> words_;
};
} // namespace emu98::desktop::programs
