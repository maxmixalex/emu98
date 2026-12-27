#include "language_server.hpp"
#include "emu98/program_source.hpp"
#include "program_language.hpp"
#include "macro_editor.hpp"
#include <QJsonArray>
#include <QJsonDocument>
#include <QMap>
#include <cstdio>
#ifdef Q_OS_WIN
#include <fcntl.h>
#include <io.h>
#endif

namespace emu98::desktop {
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
    QString name, type, signature, notes;
    int row = 0, col = 0, scope = -1, end = 0;
    int kind = 13; // LSP SymbolKind.Variable
    QStringList types;
    int required = 0;
    bool variadic = false;
};
struct Entry {
    QString signature, example;
};
const QMap<QString, Entry>& python_library() {
    static const QMap<QString, Entry> lib = [] {
        QMap<QString, Entry> m;
        const QString spec = QStringLiteral(
            "abs(x: number) -> number;bool(x=False) -> bool;dict(items=()) -> "
            "dict;enumerate(items, start=0) -> iterator;"
            "float(x=0) -> float;int(x=0, base=10) -> int;list(items=()) -> list;map(function, "
            "*items) -> iterator;"
            "max(items, ...) -> object;min(items, ...) -> object;pow(x, y, mod=None) -> "
            "number;print(*values, sep=' ', end='\\n') -> None;"
            "range(start: int, stop: int, step=1) -> range;reversed(items) -> iterator;round(x, "
            "digits=0) -> number;"
            "sorted(items, key=None, reverse=False) -> list;str(x='') -> str;sum(items, start=0) "
            "-> number;tuple(items=()) -> tuple;"
            "len(sequence) -> int;input(prompt='') -> str;zip(*items) -> iterator;type(value) -> "
            "type;set(items=()) -> set;"
            "list.append(value) -> None;list.extend(items) -> None;list.insert(index: int, value) "
            "-> None;list.pop(index=-1) -> object;"
            "list.remove(value) -> None;list.index(value) -> int;list.sort() -> "
            "None;list.reverse() -> None;list.count(value) -> int;"
            "dict.get(key, default=None) -> object;dict.keys() -> iterable;dict.items() -> "
            "iterable;dict.values() -> iterable;dict.update(other) -> None;"
            "str.strip(chars=None) -> str;str.split(separator=None) -> list;str.join(items) -> "
            "str;str.find(sub: str) -> int;"
            "str.lower() -> str;str.upper() -> str;str.replace(old: str, new: str) -> "
            "str;str.format(*values) -> str;"
            "random.random() -> float;random.randint(a: int, b: int) -> "
            "int;random.randrange(start, stop, step=1) -> int;"
            "random.seed(value) -> None;random.choice(items) -> object;math.atan2(y, x) -> "
            "float;math.pow(x, y) -> float;"
            "casioplot.show_screen() -> None;casioplot.clear_screen() -> "
            "None;casioplot.set_pixel(x: int, y: int, color=(0,0,0)) -> None;"
            "casioplot.get_pixel(x: int, y: int) -> tuple;casioplot.draw_string(x: int, y: int, "
            "text: str, color=(0,0,0), size='medium') -> None");
        for (const auto& fn : spec.split(';'))
            m.insert(fn.section('(', 0, 0), {fn, {}});
        for (const auto& fn :
             QStringLiteral(
                 "sqrt exp log log10 sin cos tan asin acos atan radians degrees floor ceil fabs")
                 .split(' ')) {
            const auto key = "math." + fn;
            m.insert(key,
                     {key + "(x: number) -> " + (fn == "floor" || fn == "ceil" ? "int" : "float"),
                      "import math\nprint(" + key + "(1))"});
        }
        m.insert("math.pi", {"math.pi: float", "3.14159265…"});
        m.insert("math.e", {"math.e: float", "2.71828182…"});
        const auto keyword = [&](const char* names, const char* example) {
            for (const auto& word : QString::fromLatin1(names).split(' '))
                m.insert(word, {word, QString::fromLatin1(example)});
        };
        keyword("for in break continue", "for i in range(5):\n    if i == 3:\n        break");
        keyword("if elif else", "if x > 0:\n    print(x)\nelse:\n    print(0)");
        keyword("while", "while n > 0:\n    n -= 1");
        keyword("import from as", "from math import sqrt as root\nprint(root(4))");
        keyword("try except finally raise",
                "try:\n    n = int(input())\nexcept ValueError:\n    n = 0");
        keyword("return def", "def square(x):\n    return x * x");
        keyword("not and or True False is None",
                "if ready and value is not None:\n    print(value)");
        keyword("class pass", "class Point:\n    pass");
        keyword("lambda", "square = lambda x: x*x");
        return m;
    }();
    return lib;
}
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
QString unquoted(const QString& line, bool py) {
    auto out = line;
    QChar quote;
    for (int i = 0; i < line.size(); ++i) {
        const auto c = line[i];
        if (!quote.isNull()) {
            out[i] = ' ';
            if (c == quote)
                quote = {};
            else if (py && c == '\\' && i + 1 < line.size())
                out[++i] = ' ';
        } else if (c == (py ? '#' : '\'')) {
            out.truncate(i);
            break;
        } else if (c == '"' || (py && c == '\'')) {
            quote = c;
            out[i] = ' ';
        }
    }
    return out;
}
} // namespace

class SourceModel {
    bool py, macro;
    QStringList rows;
    QList<Symbol> symbols;
    QHash<QString, QList<int>> by_name;
    Array problems;
    QString norm(const QString& s) const {
        return py ? s : s.toUpper();
    }
    void add(Symbol symbol) {
        by_name[norm(symbol.name)].append(int(symbols.size()));
        symbols.append(std::move(symbol));
    }
    const Symbol* lookup(const QString& name, int row) const {
        const auto it = by_name.constFind(norm(name));
        if (it == by_name.cend())
            return nullptr;
        const Symbol* best = nullptr;
        for (int i : *it) {
            const auto& s = symbols[i];
            if (s.scope >= 0 && (row < s.scope || row > s.end))
                continue;
            if (s.row > row && s.kind != 12 && s.kind != 6)
                continue;
            if (!best || s.scope >= best->scope)
                best = &s;
        }
        return best;
    }
    QString infer(QString expr, int row) const {
        expr = expr.trimmed();
        if (expr.isEmpty())
            return {};
        if (expr.startsWith('"') || (py && expr.startsWith('\'')))
            return py ? "str" : "String";
        if (expr.startsWith('['))
            return "list";
        if (expr.startsWith('{'))
            return py ? "dict" : "List";
        if (expr.startsWith('(') && expr.contains(','))
            return "tuple";
        if (norm(expr) == (py ? "True" : "TRUE") || norm(expr) == (py ? "False" : "FALSE"))
            return py ? "bool" : "Boolean";
        if (expr == "None")
            return "None";
        bool ok = false;
        expr.toLongLong(&ok);
        if (ok)
            return py ? "int" : "Integer";
        expr.toDouble(&ok);
        if (ok)
            return py ? "float" : "Real";
        if (macro && expr.endsWith('s', Qt::CaseInsensitive) && expr.front().isDigit())
            return "Duration";
        const auto fn = expr.section('(', 0, 0).trimmed();
        if (auto* sym = lookup(fn, row))
            return sym->type;
        if (py && expr.contains('('))
            return python_library().value(fn).signature.section(" -> ", 1);
        return {};
    }
    void issue(int row, int col, int length, const QString& message) {
        for (const auto& prior : std::as_const(problems))
            if (prior.toObject().value("range")["start"]["line"].toInt() == row)
                return;
        if (problems.size() < 128)
            problems.append(Obj{{"range", span(row, col, length)},
                                {"severity", 1},
                                {"source", "Emu98"},
                                {"message", message}});
    }
    void analyze();
    QString qualified(const QString& word, int line, int from) const {
        if (!py || from < 2 || rows[line][from - 1] != '.')
            return word;
        int begin = from - 1;
        while (begin && word_char(rows[line][begin - 1]))
            --begin;
        auto owner = rows[line].mid(begin, from - begin - 1);
        if (const auto* sym = lookup(owner, line))
            owner = sym->type;
        return owner + '.' + word;
    }
    CodeHint help(const QString& word, int line, int from) const;

  public:
    int version;
    QString language;
    SourceModel(const QString& lang, const QString& text, int revision)
        : py(lang == "casio-python" || lang == "python"), macro(lang == "e98macro"),
          rows(text.split('\n')), version(revision), language(lang) {
        analyze();
        if (text.trimmed().isEmpty())
            return;
        try {
            if (macro)
                (void)macros::compile(text, {}, nullptr, false);
            else if (!py)
                (void)basic_code(text.toStdString());
        } catch (const macros::Diagnostic& d) {
            const int line = std::clamp(d.line - 1, 0, int(rows.size()) - 1);
            issue(line, 0, int(rows[line].size()), localized_error(d.what()));
        } catch (const SourceError& e) {
            issue(int(e.line) - 1, int(e.column) - 1, 1, localized_error(e.what()));
        }
    }
    QJsonValue request(const QString& method, const QString& uri, const Obj& position) const;
};

void SourceModel::analyze() {
    static const QRegularExpression python_fn(R"(^(\s*)(?:async\s+)?def\s+(\w+)\s*\()");
    static const QRegularExpression macro_fn(R"(^(\s*)FUNCTION\s+(\w+)\b)",
                                             QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression assignment(R"(^\s*(\w+)\s*(?::\s*([\w.]+))?\s*=(?!=)\s*(.*))");
    static const QRegularExpression stores(
        R"((?:→|->)\s*((?:Str |List |Mat )?[A-Z0-9θ]+)|^\s*Lbl\s+(\w+))");
    static const QRegularExpression alias(R"(^\s*import\s+(\w+)(?:\s+as\s+(\w+))?)");
    static const QRegularExpression parameter(R"(^\s*\**(\w+)(?:(?:\s+AS\s+|\s*:\s*)([\w.]+))?)",
                                              QRegularExpression::CaseInsensitiveOption);
    QList<int> scopes;
    for (int i = 0; i < rows.size(); ++i) {
        const auto& row = rows[i];
        const auto code = unquoted(row, py);
        if (code.trimmed().isEmpty())
            continue;
        while (!scopes.isEmpty() && i > symbols[scopes.last()].end)
            scopes.removeLast();
        Symbol s;
        s.row = i;
        if (!scopes.empty()) {
            s.scope = symbols[scopes.last()].row;
            s.end = symbols[scopes.last()].end;
        }
        if (!py && !macro) {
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
            continue;
        }
        if (py) {
            static const QRegularExpression declaration(R"(^\s*(for|class)\s+(\w+)\b)");
            const auto decl = declaration.match(code);
            if (decl.hasMatch()) {
                s.name = decl.captured(2);
                s.col = int(decl.capturedStart(2));
                const bool cls = decl.captured(1) == "class";
                s.kind = cls ? 5 : 13;
                s.type = cls ? s.name : code.contains("range(") ? "int" : "Any";
                s.signature = cls ? row.trimmed() : s.name + " : " + s.type;
                add(s);
                continue;
            }
        }
        auto m = (py ? python_fn : macro_fn).match(code);
        if (m.hasMatch()) {
            const int indent = int(m.capturedLength(1));
            s.name = m.captured(2);
            s.col = int(m.capturedStart(2));
            s.kind = 12;
            s.signature = row.trimmed();
            int last = i;
            while (s.signature.contains('(') && !s.signature.contains(')') &&
                   last + 1 < rows.size() && last - i < 64)
                s.signature += " " + rows[++last].trimmed();
            const auto open = s.signature.indexOf('('), close = s.signature.lastIndexOf(')');
            const auto params =
                arguments(open >= 0 && close > open ? s.signature.mid(open + 1, close - open - 1)
                                                    : QString{});
            if (py && s.signature.contains("->"))
                s.type = s.signature.section("->", 1).section(':', 0, 0).trimmed();
            s.end = last;
            while (s.end + 1 < rows.size()) {
                const auto& next = rows[s.end + 1];
                const auto trim = next.trimmed();
                if ((py && !trim.isEmpty() && next.indexOf(trim) <= indent &&
                     !trim.startsWith('#')) ||
                    (!py && trim.compare("END FUNCTION", Qt::CaseInsensitive) == 0))
                    break;
                ++s.end;
            }
            if (last + 1 <= s.end) {
                const auto first = rows[last + 1].trimmed();
                if (first.startsWith("\"\"\"") || first.startsWith("'''")) {
                    auto doc = first.mid(3);
                    for (int j = last + 2;
                         j <= s.end && j < last + 12 && !doc.contains(first.left(3)); ++j)
                        doc += "\n" + rows[j].trimmed();
                    s.notes = doc.section(first.left(3), 0, 0).trimmed();
                }
            }
            const int fn = int(symbols.size());
            add(s);
            scopes.append(fn);
            int offset = s.col + int(s.name.size());
            for (const auto& arg : params) {
                auto a = parameter.match(arg);
                if (!a.hasMatch())
                    continue;
                Symbol param;
                param.name = a.captured(1);
                param.type = a.captured(2);
                if (param.type.isEmpty() && arg.contains('='))
                    param.type = infer(arg.section('=', 1), i);
                param.scope = i;
                param.end = s.end;
                param.row = i;
                while (param.row < last && !rows[param.row].mid(offset).contains(param.name)) {
                    ++param.row;
                    offset = 0;
                }
                param.col = std::max(0, int(rows[param.row].indexOf(param.name, offset)));
                offset = param.col + int(param.name.size());
                param.signature = param.name + " : " + (param.type.isEmpty() ? "Any" : param.type);
                symbols[fn].types.append(param.type);
                if (arg.startsWith('*'))
                    symbols[fn].variadic = true;
                else if (!arg.contains('='))
                    ++symbols[fn].required;
                add(param);
            }
            i = last;
        } else if (py) {
            if ((m = assignment.match(code)).hasMatch()) {
                s.name = m.captured(1);
                s.col = int(m.capturedStart(1));
                s.type = m.captured(2);
                const auto type = infer(row.mid(row.indexOf('=') + 1), i);
                if (s.type.isEmpty())
                    s.type = type;
                else if (!type.isEmpty() && type != s.type && !(type == "int" && s.type == "float"))
                    issue(i, s.col, int(s.name.size()),
                          ui("Expected %1, got %2.").arg(s.type, type));
                s.signature = s.name + " : " + (s.type.isEmpty() ? "Any" : s.type);
                add(s);
            } else if ((m = alias.match(code)).hasMatch()) {
                s.name = m.captured(m.lastCapturedIndex());
                s.type = m.captured(1);
                s.col = int(m.capturedStart(m.lastCapturedIndex()));
                s.signature = row.trimmed();
                s.kind = 2;
                add(s);
            } else if (!scopes.empty() && code.trimmed().startsWith("return ")) {
                auto& fn = symbols[scopes.last()];
                if (fn.type.isEmpty()) {
                    fn.type = infer(row.mid(code.indexOf("return ") + 7), i);
                    if (!fn.type.isEmpty())
                        fn.signature += "  → " + fn.type;
                }
            }
        }
    }
    static const QRegularExpression call(R"(\b(\w+)\s*\(([^()]*)\))");
    for (int i = 0; i < rows.size(); ++i) {
        const auto code = unquoted(rows[i], py);
        if (code.trimmed().startsWith("def ") ||
            code.trimmed().startsWith("FUNCTION ", Qt::CaseInsensitive))
            continue;
        auto calls = call.globalMatch(code);
        while (calls.hasNext()) {
            auto m = calls.next();
            const auto* fn = lookup(m.captured(1), i);
            if (!fn || fn->kind != 12)
                continue;
            const auto actual = arguments(rows[i].mid(m.capturedStart(2), m.capturedLength(2)));
            if (actual.size() < fn->required || (!fn->variadic && actual.size() > fn->types.size()))
                issue(i, int(m.capturedStart(1)), int(m.capturedLength(1)),
                      ui("Check the argument count for %1.").arg(fn->name));
            for (int j = 0; j < actual.size() && j < fn->types.size(); ++j) {
                const auto type = infer(actual[j], i), want = fn->types[j];
                if (type.isEmpty() || want.isEmpty() || want == "Key" ||
                    (type == "Integer" && want == "Duration") || (type == "int" && want == "float"))
                    continue;
                if (type.compare(want, Qt::CaseInsensitive) != 0)
                    issue(i, int(m.capturedStart(1)), int(m.capturedLength(1)),
                          ui("Expected %1, got %2.").arg(want, type));
            }
        }
    }
}
CodeHint SourceModel::help(const QString& word, int line, int from) const {
    if (word.isEmpty())
        return {};
    if (const auto* s = lookup(word, line)) {
        auto desc = ui("Defined on line %1").arg(s->row + 1);
        if (!s->notes.isEmpty())
            desc += '\n' + s->notes;
        return {s->signature, desc, {}};
    }
    if (macro)
        return macros::describe(norm(word));
    auto hint = programs::describe(word, py);
    if (py) {
        const auto found = python_library().value(qualified(word, line, from));
        if (!found.signature.isEmpty() && (found.signature != word || hint.signature.isEmpty()))
            hint.signature = found.signature;
        if (!found.example.isEmpty())
            hint.example = found.example;
    }
    return hint;
}

QJsonValue SourceModel::request(const QString& method, const QString& uri,
                                const Obj& position) const {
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
    if (!py && !macro && (method == "hover" || method == "definition")) {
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
        if (py && from > 0 && text[from - 1] == '.') {
            const auto prefix = qualified("", line, from);
            for (auto it = python_library().cbegin(); it != python_library().cend(); ++it)
                if (it.key().startsWith(prefix))
                    names << it.key().mid(prefix.size());
        } else {
            names = macro ? macros::commands() + macros::queries() + macros::parameter_types()
                          : programs::vocabulary(py);
            for (const auto& sym : symbols)
                if (sym.scope < 0 || (sym.scope <= line && line <= sym.end))
                    names << sym.name;
        }
        names.removeDuplicates();
        const auto prefix = text.mid(from, col - from);
        for (const auto& name : names) {
            if (!name.startsWith(prefix, py ? Qt::CaseSensitive : Qt::CaseInsensitive))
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
        auto left = unquoted(text.left(col), py);
        int i = int(left.size()) - 1, depth = 0;
        for (; i >= 0; --i) {
            if (left[i] == ')')
                ++depth;
            if (left[i] == '(' && depth-- == 0)
                break;
        }
        if (i < 1 && !py && !macro) {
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
        const QString syntax = py ? "python" : "basic";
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

Obj LanguageServer::dispatch(const Obj& message) {
    const auto method = message["method"].toString();
    const auto params = message["params"].toObject();
    const auto id = message.value("id");
    const auto error = [&](int code, const QString& text) -> Obj {
        if (id.isUndefined())
            return {};
        return {{"jsonrpc", "2.0"}, {"id", id}, {"error", Obj{{"code", code}, {"message", text}}}};
    };
    const auto ok = [&](const QJsonValue& result) -> Obj {
        if (id.isUndefined())
            return {};
        return {{"jsonrpc", "2.0"}, {"id", id}, {"result", result}};
    };
    if (method == "exit") {
        exiting = true;
        return {};
    }
    if (shutdown_)
        return error(-32600, "Server shut down");
    if (method == "initialize") {
        initialized_ = true;
        const Obj features{{"textDocumentSync", 1},
                           {"hoverProvider", true},
                           {"definitionProvider", true},
                           {"completionProvider", Obj{{"triggerCharacters", Array{"."}}}},
                           {"documentSymbolProvider", true},
                           {"signatureHelpProvider", Obj{{"triggerCharacters", Array{"(", ","}}}},
                           {"diagnosticProvider", Obj{{"interFileDependencies", false},
                                                      {"workspaceDiagnostics", false}}}};
        return ok(Obj{{"capabilities", features}, {"serverInfo", Obj{{"name", "Emu98"}}}});
    }
    if (!initialized_)
        return error(-32002, "Server not initialized");
    if (method == "shutdown") {
        shutdown_ = true;
        return ok({});
    }
    if (!method.startsWith("textDocument/"))
        return error(-32601, "Unknown method");
    auto doc = params["textDocument"].toObject();
    const auto uri = doc["uri"].toString();
    if (uri.isEmpty())
        return error(-32602, "Missing URI");
    if (method == "textDocument/didClose") {
        files_.remove(uri);
        return {};
    }
    if (method == "textDocument/didOpen" || method == "textDocument/didChange") {
        bool change = method.endsWith("Change");
        auto file = files_.value(uri);
        if (change && (!file || doc["version"].toInt() <= file->version))
            return {};
        const auto edits = params["contentChanges"].toArray();
        if (change && edits.empty())
            return {};
        QString text = change ? edits.last()["text"].toString() : doc["text"].toString();
        text.replace("\r\n", "\n");
        if (text.size() > 1024 * 1024) {
            files_.remove(uri);
            return {};
        }
        const auto lang = change ? file->language : doc["languageId"].toString();
        files_[uri] = std::make_shared<SourceModel>(lang, text, doc["version"].toInt());
        return {};
    }
    if (auto docModel = files_.value(uri)) {
        const auto value = docModel->request(method.mid(13), uri, params["position"].toObject());
        if (!value.isUndefined())
            return ok(value);
        return error(-32601, "Unknown request");
    }
    return error(-32602, "Unknown document");
}

namespace {
const QString editor_uri = "untitled:emu98";
}
LanguageClient::LanguageClient() {
    send("initialize", Obj{{"processId", QJsonValue()}, {"capabilities", Obj{}}});
    send("initialized", {}, true);
}
Obj LanguageClient::send(const QString& method, const Obj& params, bool notify) {
    Obj msg{{"jsonrpc", "2.0"}, {"method", method}, {"params", params}};
    if (!notify)
        msg["id"] = ++id_;
    return server_.dispatch(msg);
}
void LanguageClient::open(const QString& language) {
    if (version_)
        send("textDocument/didClose", Obj{{"textDocument", Obj{{"uri", editor_uri}}}}, true);
    version_ = 0;
    revision_ = -1;
    language_ = language;
}
QJsonValue LanguageClient::query(const QString& feature, const QTextCursor& cursor) {
    if (language_.isEmpty() || cursor.isNull())
        return {};
    const Obj doc{{"uri", editor_uri}};
    if (revision_ != cursor.document()->revision()) {
        revision_ = cursor.document()->revision();
        const auto text = cursor.document()->toPlainText();
        if (!version_) {
            send("textDocument/didOpen",
                 Obj{{"textDocument", Obj{{"uri", editor_uri},
                                          {"version", ++version_},
                                          {"languageId", language_},
                                          {"text", text}}}},
                 true);
        } else {
            send("textDocument/didChange",
                 Obj{{"textDocument", Obj{{"uri", editor_uri}, {"version", ++version_}}},
                     {"contentChanges", Array{Obj{{"text", text}}}}},
                 true);
        }
    }
    return send("textDocument/" + feature,
                Obj{{"textDocument", doc},
                    {"position", point(cursor.blockNumber(), cursor.positionInBlock())}})["result"];
}

int serve_language_requests() {
#ifdef Q_OS_WIN
    _setmode(_fileno(stdin), _O_BINARY);
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    LanguageServer server;
    while (!server.exiting) {
        int count = 0;
        char header[1024];
        while (true) {
            if (!std::fgets(header, sizeof(header), stdin))
                return 0;
            const auto line = QByteArray(header).trimmed();
            if (line.isEmpty())
                break;
            if (line.toLower().startsWith("content-length:"))
                count = line.mid(15).trimmed().toInt();
        }
        if (count <= 0 || count > 8 * 1024 * 1024)
            return 1;
        QByteArray body(count, Qt::Uninitialized);
        if (std::fread(body.data(), 1, size_t(count), stdin) != size_t(count))
            return 1;
        const auto json = QJsonDocument::fromJson(body);
        const auto reply = json.isObject()
                               ? server.dispatch(json.object())
                               : Obj{{"jsonrpc", "2.0"},
                                     {"id", QJsonValue()},
                                     {"error", Obj{{"code", -32700}, {"message", "Parse error"}}}};
        if (reply.isEmpty())
            continue;
        const auto out = QJsonDocument(reply).toJson(QJsonDocument::Compact);
        std::fprintf(stdout, "Content-Length: %d\r\n\r\n", int(out.size()));
        std::fwrite(out.constData(), 1, size_t(out.size()), stdout);
        std::fflush(stdout);
    }
    return 0;
}
} // namespace emu98::desktop
