#pragma once
#include <QRegularExpression>
#include <utility>
namespace emu98::desktop::hints {
// Match unclosed Python calls, ignoring commas and parentheses in strings and comments.
// Parameter selection itself belongs to the language server (including keyword arguments).
inline std::pair<QString, int> call_site(const QString& text) {
    static const QRegularExpression tokens(
        R"re(#[^\n]*|"""[\s\S]*?(?:"""|\z)|'''[\s\S]*?(?:'''|\z)|"(?:\\.|[^"\\\n])*(?:"|$)|'(?:\\.|[^'\\\n])*(?:'|$)|\b[\w.]+\s*(?=\()|[()])re",
        QRegularExpression::MultilineOption | QRegularExpression::UseUnicodePropertiesOption);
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
        if (!it->first.isEmpty())
            return *it;
    return {};
}

} // namespace emu98::desktop::hints
