#pragma once
#include "code_editor.hpp"
#include "localization.hpp"
#include <QRegularExpression>
#include <QTextBlock>

namespace emu98::desktop::hints {
inline QString description(const QJsonValue& raw) {
    return (raw.isString() ? raw.toString() : raw["value"].toString()).trimmed();
}

// Match unclosed Python calls, ignoring commas and parentheses in strings and comments.
// Parameter selection itself belongs to the language server (including keyword arguments).
inline QString callee(const QTextCursor& cursor, QTextCursor* symbol) {
    static const QRegularExpression tokens(
        R"re(#[^\n]*|"""[\s\S]*?(?:"""|\z)|'''[\s\S]*?(?:'''|\z)|"(?:\\.|[^"\\\n])*(?:"|$)|'(?:\\.|[^'\\\n])*(?:'|$)|\b[\w.]+\s*(?=\()|[()])re",
        QRegularExpression::MultilineOption | QRegularExpression::UseUnicodePropertiesOption);
    QTextCursor prefix(cursor);
    prefix.setPosition(0, QTextCursor::KeepAnchor);
    auto text = prefix.selectedText().replace(QChar::ParagraphSeparator, '\n');
    auto matches = tokens.globalMatch(text);
    QList<std::pair<QString, int>> stack;
    QString name;
    int position = 0;
    while (matches.hasNext()) {
        const auto match = matches.next();
        const auto part = match.captured();
        if (part == "(") {
            stack.append({name, position});
            name.clear();
        } else if (part == ")") {
            if (!stack.isEmpty())
                stack.removeLast();
        } else if (!part.startsWith('#') && !part.startsWith('"') && !part.startsWith('\'')) {
            name = part.trimmed();
            position = int(match.capturedStart() + name.size() - 1);
        }
    }
    for (auto it = stack.crbegin(); it != stack.crend(); ++it)
        if (!it->first.isEmpty()) {
            symbol->setPosition(it->second);
            return it->first;
        }
    return {};
}

// LSP supports both literal ParameterInformation labels and UTF-16 half-open ranges.
// Resolve the offset before adding a function name or changing whitespace.
inline CodeHint signature(const QJsonObject& reply, int choice, const QString& name) {
    const auto items = reply["signatures"].toArray();
    if (items.isEmpty())
        return {};
    CodeHint info;
    info.total = int(items.size());
    info.overload =
        std::clamp(choice < 0 ? reply["activeSignature"].toInt() : choice, 0, info.total - 1);
    const auto item = items[info.overload].toObject();
    const auto active = item["activeParameter"].toInt(reply["activeParameter"].toInt(0));
    const auto params = item["parameters"].toArray();
    info.signature = item["label"].toString();
    info.description = description(item["documentation"]);
    if (active >= 0 && active < params.size()) {
        const auto opening = info.signature.indexOf('(');
        qsizetype start = 0, end = opening < 0 ? info.signature.indexOf(' ') + 1 : opening + 1;
        for (int i = 0; i <= active; i++) {
            const auto label = params[i]["label"];
            if (label.isArray()) {
                start = label[0].toInt(-1);
                end = label[1].toInt(-1);
            } else {
                const auto part = label.toString();
                start = info.signature.indexOf(part, end, Qt::CaseInsensitive);
                end = start + part.size();
            }
            if (start < 0 || end <= start || end > info.signature.size())
                break;
            if (i == active) {
                info.active_start = int(start);
                info.active_end = int(end);
                const auto docs = description(params[i]["documentation"]);
                if (!docs.isEmpty())
                    info.description = docs + "\n" + info.description;
            }
        }
    }
    if (!name.isEmpty() && info.signature.startsWith('(')) {
        const auto prefix = "def " + name;
        if (info.active_start >= 0) {
            info.active_start += int(prefix.size());
            info.active_end += int(prefix.size());
        }
        info.signature.prepend(prefix);
    }
    return info;
}

// ty represents overloaded completion items as Overload[(...) -> ..., ...].
// Show a complete first alternative. Signature help exposes the other alternatives.
inline QString completion(const QString& name, QString detail, int kind) {
    if (kind != 2 && kind != 3)
        return detail;
    const auto prefix = name + " : ";
    if (detail.startsWith(prefix))
        detail.remove(0, prefix.size());
    if (detail.startsWith("Overload[") && detail.endsWith(']')) {
        detail = detail.mid(9, detail.size() - 10);
        int depth = 0;
        QChar quoted;
        for (qsizetype i = 0; i < detail.size(); ++i) {
            const auto ch = detail[i];
            if (!quoted.isNull()) {
                if (ch == '\\')
                    ++i;
                else if (ch == quoted)
                    quoted = {};
            } else if (ch == '\'' || ch == '"')
                quoted = ch;
            else if (ch == '(' || ch == '[' || ch == '{')
                ++depth;
            else if (ch == ')' || ch == ']' || ch == '}')
                --depth;
            else if (!depth && ch == ',') {
                detail.truncate(i);
                break;
            }
        }
    }
    return detail.startsWith('(') ? "def " + name + detail : detail;
}

inline QString markup(const CodeHint& hint, const QString& language, bool sample = false) {
    const auto& source = sample ? hint.example : hint.signature;
    const bool python = language == "casio-python";
    const bool macro = language == "e98macro";
    const bool function = python && !sample && source.startsWith("def ");
    const bool wrap = function && source.size() > 54 && !source.contains('\n');
    static const QRegularExpression lex(
        R"re(#[^\n]*|"(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*'|\b\d+(?:\.\d+)?|[\p{L}_][\p{L}\d_]*|[ \t]+|\n|->|.)re");
    static const auto keywords =
        QStringLiteral("def class async with return yield if else elif from import as try except "
                       "finally break continue not or and is in for while lambda assert global "
                       "nonlocal del pass raise None True False")
            .split(' ');
    int depth = 0;
    bool type = false, assign = false, indent = false;
    QString last;
    QString html = function ? ("(" + ui("function").toHtmlEscaped() + ") ") : QString{};
    auto matches = lex.globalMatch(source);
    while (matches.hasNext()) {
        const auto m = matches.next();
        auto word = m.captured();
        const auto pos = m.capturedStart();
        const auto ch = word.front();
        if (ch.isSpace()) {
            if (ch == '\n') {
                html += "<br>";
                indent = true;
                type = assign = false;
            } else if (wrap && depth == 1 && (last == "(" || last == ",")) {
                // A synthesized line break already supplied the indentation.
                continue;
            } else if (indent)
                html += QStringLiteral("&nbsp;").repeated(word.replace('\t', "    ").size());
            else
                html += ' ';
            continue;
        }
        indent = false;
        Ink role = Ink::text;
        const auto next = source.mid(m.capturedEnd(), 1);
        if (ch == '#')
            role = Ink::comment;
        else if (ch == '"' || ch == '\'')
            role = Ink::string;
        else if (ch.isDigit())
            role = Ink::number;
        else if (ch.isLetter() || ch == '_') {
            if (python && keywords.contains(word))
                role = Ink::keyword;
            else if (!python && (pos == 0 || (macro && word == word.toUpper())))
                role = Ink::keyword;
            else if (next == "(" || last == "def" || last == "SUB" || last == "CALL")
                role = Ink::function;
            else if (type || (python && ch.isUpper() && !assign))
                role = Ink::type;
            else if (last == ".")
                role = Ink::property;
            else if (next == ".")
                role = Ink::module;
            else if (!sample && (!python || (depth == 1 && !assign)))
                role = Ink::parameter;
            else
                role = Ink::variable;
        } else if (QStringLiteral("|=+-/*→≠≥≤⇒").contains(ch))
            role = Ink::op;
        if (wrap && word == ")" && depth == 1)
            html += "<br>";
        auto css = ink_style(role, language).css();
        if (!sample && pos >= hint.active_start && pos < hint.active_end)
            css += "font-weight:bold;";
        html += QStringLiteral("<span style='color:%1;%2'>%3</span>")
                    .arg(ink(role, language).name(), css, word.toHtmlEscaped());
        if (word == "(" || word == "[" || word == "{")
            ++depth;
        if (word == ")" || word == "]" || word == "}")
            --depth;
        if (word == ":" || word == "->")
            type = true;
        if (word == "=") {
            type = false;
            assign = true;
        }
        if (word == "," && depth == 1)
            type = assign = false;
        if (wrap && depth == 1 && (word == "(" || word == ",")) {
            html += "<br>&nbsp;&nbsp;&nbsp;&nbsp;";
            indent = false;
        }
        last = word;
    }
    return html;
}
} // namespace emu98::desktop::hints
