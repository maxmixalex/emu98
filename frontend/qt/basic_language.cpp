#include "basic_language.hpp"
#include "emu98/program_source.hpp"
#include "program_language.hpp"

#include <QJsonArray>
#include <QJsonDocument>
#include <QMap>
namespace emu98::desktop::basic {
namespace {
using Obj = QJsonObject;
using Array = QJsonArray;
Obj point(int line, int column) {
    return {{"line", line}, {"character", column}};
}
Obj span(int line, int col, int length) {
    return {{"start", point(line, col)}, {"end", point(line, col + length)}};
}
struct Symbol {
    QString name, type, signature;
    int row = 0, col = 0;
    int kind = 13; // LSP SymbolKind.Variable
};
// Split actual parameters without treating commas inside literals, tuples or
// nested calls as argument boundaries. Also used on incomplete calls.
QStringList arguments(const QString& text) {
    QStringList result;
    int depth = 0, begin = 0;
    QChar quote;
    for (int i = 0; i < text.size(); ++i) {
        const auto c = text[i];
        if (!quote.isNull()) {
            if (c == '\\')
                ++i;
            else if (c == quote)
                quote = {};
        } else if (c == '"' || c == '\'')
            quote = c;
        else if (c == '(' || c == '[' || c == '{')
            ++depth;
        else if (c == ')' || c == ']' || c == '}')
            --depth;
        else if (c == ',' && !depth) {
            result << text.mid(begin, i - begin).trimmed();
            begin = i + 1;
        }
    }
    if (begin || !text.trimmed().isEmpty())
        result << text.mid(begin).trimmed();
    return result;
}
bool word_char(QChar c) {
    return c.isLetterOrNumber() || c == '_';
}
QString unquoted(const QString& line) {
    auto out = line;
    QChar quote;
    for (int i = 0; i < line.size(); ++i) {
        const auto c = line[i];
        if (!quote.isNull()) {
            out[i] = ' ';
            if (c == quote)
                quote = {};
        } else if (c == '\'') {
            out.truncate(i);
            break;
        } else if (c == '"') {
            quote = c;
            out[i] = ' ';
        }
    }
    return out;
}
} // namespace
struct LanguageModel::Data {
    QStringList rows;
    QList<Symbol> symbols;
    QHash<QString, QList<int>> by_name;
    Array problems, semantic;
    void add(const Symbol& symbol) {
        by_name[symbol.name].append(int(symbols.size()));
        symbols.append(symbol);
    }
    const Symbol* lookup(const QString& name, int row) const {
        const auto it = by_name.constFind(name);
        if (it == by_name.cend())
            return nullptr;
        for (auto i = it->crbegin(); i != it->crend(); ++i) {
            const auto& s = symbols[*i];
            if (s.row <= row || s.kind == 6)
                return &s;
        }
        return nullptr;
    }
    CodeHint help(const QString& word, int line, int) const {
        if (const auto* s = lookup(word, line))
            return {s->signature, ui("Defined on line %1").arg(s->row + 1), {}};
        return programs::describe(word, false);
    }
    explicit Data(const QString& text) : rows(text.split('\n')) {
        if (!text.trimmed().isEmpty()) {
            try {
                (void)basic_code(text.toStdString());
            } catch (const SourceError& e) {
                problems.append(Obj{{"range", span(int(e.line) - 1, int(e.column) - 1, 1)},
                                    {"severity", 1},
                                    {"source", "Casio BASIC"},
                                    {"message", localized_error(e.what())}});
            }
        }
        static const QRegularExpression stores(
            R"((?:→|->)\s*((?:Str |List |Mat )?[A-Z0-9θ]+)|^\s*Lbl\s+(\w+))");

        static const QRegularExpression variables(
            R"(\b(?:(?:Str|List|Mat)\s+[A-Z0-9]+|[A-Zθ])\b|\b(?:Lbl|Goto)\s+\w+)");
        int lastLine = 0, lastCol = 0;
        for (int i = 0; i < rows.size(); ++i) {
            const auto code = unquoted(rows[i]);
            Symbol s;
            s.row = i;
            auto it = stores.globalMatch(code);
            while (it.hasNext()) {
                const auto m = it.next();
                s.name = m.captured(m.lastCapturedIndex());
                s.col = int(m.capturedStart(m.lastCapturedIndex()));
                s.kind = m.hasCaptured(2) ? 6 : 13;
                s.type = s.kind == 6                  ? "Lbl"
                         : s.name.startsWith("Str ")  ? "String"
                         : s.name.startsWith("Mat ")  ? "Matrix"
                         : s.name.startsWith("List ") ? "List"
                                                      : "Real";
                s.signature = s.name + " : " + s.type;
                add(s);
            }

            auto matches = variables.globalMatch(code);
            while (matches.hasNext()) {
                const auto m = matches.next();
                const int begin = int(m.capturedStart());
                const bool label =
                    m.captured().startsWith("Lbl ") || m.captured().startsWith("Goto ");
                const int name = label ? begin + int(m.captured().lastIndexOf(' ')) + 1 : begin;
                semantic.append(i - lastLine);
                semantic.append(i == lastLine ? name - lastCol : name);
                semantic.append(int(m.capturedEnd()) - name);
                semantic.append(label ? 1 : 0);
                semantic.append(0);
                lastCol = name;
                lastLine = i;
            }
        }
    }
    QJsonValue request(const QString& method, const QString& uri, const Obj& position) const {
        if (method == "semanticTokens/full")
            return Obj{{"data", semantic}};
        if (method == "diagnostic")
            return Obj{{"kind", "full"}, {"items", problems}};
        if (method == "documentSymbol") {
            Array list;
            for (const auto& s : symbols) {
                auto range = span(s.row, s.col, int(s.name.size()));
                list.append(Obj{{"name", s.name},
                                {"kind", s.kind},
                                {"detail", s.signature},
                                {"range", range},
                                {"selectionRange", range}});
            }
            return list;
        }
        const int line = position["line"].toInt(-1), col = position["character"].toInt(-1);
        if (line < 0 || line >= rows.size() || col < 0 || col > rows[line].size())
            return {};
        const auto& text = rows[line];
        int from = col, to = col;
        while (from && word_char(text[from - 1]))
            --from;
        while (to < text.size() && word_char(text[to]))
            ++to;
        if ((method == "hover" || method == "definition")) {
            static const QRegularExpression composite(R"(\b(?:List|Str|Mat)\s+[A-Z0-9]+\b)");
            auto names = composite.globalMatch(text);
            while (names.hasNext()) {
                const auto match = names.next();
                if (match.capturedStart() <= col && col <= match.capturedEnd()) {
                    from = int(match.capturedStart());
                    to = int(match.capturedEnd());
                    break;
                }
            }
        }
        const auto word = text.mid(from, to - from);
        if (method == "completion") {
            Array items;
            QStringList names;
            names = programs::vocabulary(false);
            for (const auto& sym : symbols)
                names << sym.name;
            names.removeDuplicates();
            const auto prefix = text.mid(from, col - from);
            for (const auto& name : names) {
                if (!name.startsWith(prefix, Qt::CaseInsensitive))
                    continue;
                const auto hint = help(name.trimmed(), line, from);
                const auto* sym = lookup(name, line);
                const bool fn = hint.signature.contains('(');
                items.append(Obj{{"label", name},
                                 {"detail", hint.signature},
                                 {"kind", fn    ? 3
                                          : sym ? 6
                                                : 14},
                                 {"documentation", hint.description},
                                 {"insertText", name}});
            }
            return items;
        }
        if (method == "signatureHelp") {
            auto left = unquoted(text.left(col));
            int i = int(left.size()) - 1, depth = 0;
            for (; i >= 0; --i) {
                if (left[i] == ')')
                    ++depth;
                if (left[i] == '(' && depth-- == 0)
                    break;
            }
            if (i < 1) {
                const auto input = text.left(col).trimmed();
                const auto command = input.section(' ', 0, 0);
                const auto hint = help(command, line, 0);
                if (!hint.signature.contains(','))
                    return {};
                Array labels;
                for (const auto& arg : arguments(hint.signature.section(' ', 1)))
                    labels.append(Obj{{"label", arg}});
                int index = std::max(0, int(arguments(input.section(' ', 1)).size()) - 1);
                return Obj{{"signatures", Array{Obj{{"label", hint.signature},
                                                    {"documentation", hint.description},
                                                    {"parameters", labels}}}},
                           {"activeSignature", 0},
                           {"activeParameter", index}};
            }
            if (i < 1)
                return {};
            int start = i;
            while (start && word_char(left[start - 1]))
                --start;
            auto info = help(left.mid(start, i - start), line, start);
            if (!info.signature.contains('('))
                return {};
            Array parameters;
            const auto begin = info.signature.indexOf('(') + 1;
            for (const auto& arg :
                 arguments(info.signature.mid(begin, info.signature.lastIndexOf(')') - begin)))
                parameters.append(Obj{{"label", arg}});
            const int index = std::max(0, int(arguments(text.mid(i + 1, col - i - 1)).size()) - 1);
            return Obj{{"signatures", Array{Obj{{"label", info.signature},
                                                {"documentation", info.description},
                                                {"parameters", parameters}}}},
                       {"activeSignature", 0},
                       {"activeParameter", index}};
        }
        if (method == "definition") {
            if (const auto* s = lookup(word, line))
                return Obj{{"uri", uri}, {"range", span(s->row, s->col, int(s->name.size()))}};
            return {};
        }
        if (method == "hover") {
            auto hint = help(word, line, from);
            for (const auto& problem : problems) {
                const auto p = problem.toObject();
                if (p["range"]["start"]["line"].toInt() == line) {
                    hint.description +=
                        (hint.description.isEmpty() ? QString{} : "\n") + p["message"].toString();
                    break;
                }
            }
            if (hint.signature.isEmpty() && hint.description.isEmpty())
                return {};
            const QString syntax = "basic";
            Array parts;
            if (!hint.signature.isEmpty())
                parts.append(Obj{{"language", syntax}, {"value", hint.signature}});
            if (!hint.description.isEmpty())
                parts.append(hint.description);
            if (!hint.example.isEmpty())
                parts.append(Obj{{"language", syntax}, {"value", hint.example}});
            return Obj{{"contents", parts}, {"range", span(line, from, to - from)}};
        }
        return QJsonValue(QJsonValue::Undefined);
    }
};
LanguageModel::LanguageModel(const QString& text) : data(std::make_shared<Data>(text)) {}
QJsonValue LanguageModel::request(const QString& method, const QString& uri,
                                  const QJsonObject& position) const {
    return data->request(method, uri, position);
}
} // namespace emu98::desktop::basic
