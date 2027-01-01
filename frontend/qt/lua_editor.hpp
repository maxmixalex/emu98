#pragma once

#include "code_editor.hpp"
#include <QSet>
#include <QRegularExpression>
#include <QSyntaxHighlighter>
#include <QTextBlock>

namespace emu98::desktop::lua {
// A local lexical pass keeps color previews and incomplete source responsive
// while the language server resolves declarations. Positive block states
// encode a Lua long bracket's delimiter length and whether it is a comment.
inline const QRegularExpression& tokens() {
    static const QRegularExpression pattern(
        R"lua(--\[(=*)\[|--.*|\[(=*)\[|"(?:[^"\\]|\\.)*+"?|'(?:[^'\\]|\\.)*+'?|0[xX](?:[\da-fA-F]+\.?[\da-fA-F]*|\.[\da-fA-F]+)(?:[pP][-+]?\d+)?|(?:\d+\.?\d*|\.\d+)(?:[eE][-+]?\d+)?|[a-zA-Z_]\w*|\S)lua");
    return pattern;
}
template <typename F> int scan(const QString& text, int state, F emit_token) {
    int pos = 0;
    while (pos < text.size()) {
        if (state > 0) {
            const bool comment = (state & 1) != 0;
            const auto close = "]" + QString(state / 2 - 1, '=') + "]";
            const int end = int(text.indexOf(close, pos));
            const int after = end < 0 ? int(text.size()) : end + int(close.size());
            emit_token(pos, after - pos, comment ? Ink::comment : Ink::string);
            if (end < 0)
                return state;
            pos = after;
            state = 0;
            continue;
        }
        const auto match = tokens().match(text, pos);
        if (!match.hasMatch())
            break;
        pos = int(match.capturedEnd());
        const auto word = match.capturedView();
        const bool comment = word.startsWith(u"--");
        const int delimiter = comment ? 1 : 2;
        if (match.capturedStart(delimiter) >= 0)
            state = (1 + int(match.capturedLength(delimiter))) * 2 + int(comment);
        const auto first = word.front();
        auto role = Ink::op;
        if (comment)
            role = Ink::comment;
        else if (state || first == '"' || first == '\'')
            role = Ink::string;
        else if (first.isDigit() || (first == '.' && word.size() > 1))
            role = Ink::number;
        else if (first.isLetter() || first == '_') {
            static const QSet<QString> keywords{
                "and", "break", "do",  "else", "elseif", "end",    "for",  "function", "goto", "if",
                "in",  "local", "not", "or",   "repeat", "return", "then", "until",    "while"};
            role = word == u"true" || word == u"false" || word == u"nil" ? Ink::constant
                   : keywords.contains(word.toString())                  ? Ink::keyword
                                                                         : Ink::variable;
        }
        emit_token(int(match.capturedStart()), int(word.size()), role);
    }
    return state;
}
class Highlighter final : public QSyntaxHighlighter {
  public:
    explicit Highlighter(CodeEditor* editor)
        : QSyntaxHighlighter(editor->document()), editor_(editor) {}

  private:
    CodeEditor* editor_;
    void highlightBlock(const QString& text) override {
        const auto paint = [this](int pos, int size, Ink role) {
            QTextCharFormat format;
            format.setForeground(editor_->color(role));
            editor_->text_style(role).apply(format);
            setFormat(pos, size, format);
        };
        setCurrentBlockState(scan(text, std::max(previousBlockState(), 0), paint));
        for (const auto& mark : editor_->semantic(currentBlock().blockNumber()))
            paint(mark.start, mark.length, mark.role);
    }
};

inline CodeLanguage editor_language(const QString& path = {}) {
    CodeLanguage lang;
    lang.id = "lua";
    lang.path = path;
    lang.comment = "--";
    lang.sensitivity = Qt::CaseSensitive;
    lang.opens_block = [](const QString& prefix) {
        static const QRegularExpression block(
            R"((?:\b(?:then|do|repeat|else)|\bfunction\b[^()]*\([^()]*\)|\{)\s*(?:--.*)?$)");
        return block.match(prefix).hasMatch();
    };
    lang.folds = [](const QStringList& lines) {
        QVector<int> result(lines.size(), -1), stack;
        int state = 0;
        for (int row = 0; row < lines.size(); ++row) {
            const auto& text = lines[row];
            state = scan(text, state, [&](int pos, int length, Ink role) {
                if (role != Ink::keyword && role != Ink::op)
                    return;
                const auto token = QStringView(text).mid(pos, length);
                if (token == u"function" || token == u"do" || token == u"repeat" ||
                    token == u"if" || token == u"{")
                    stack.push_back(row);
                else if ((token == u"end" || token == u"until" || token == u"}") &&
                         !stack.isEmpty())
                    result[stack.takeLast()] = row;
            });
        }
        return result;
    };
    return lang;
}
} // namespace emu98::desktop::lua
