#pragma once

#include "macro_script.hpp"
#include "code_editor.hpp"
#include <QJsonArray>
#include <QMap>

namespace emu98::desktop::macros {
inline CodeHint describe(QString key) {
    key = key.toUpper();
    if (key == "RUN")
        return {"RUN cycles", ui("Run the test calculator for the specified number of CPU cycles."),
                "RUN 1000"};
    if (key == "DOWN" || key == "UP")
        return {key + " key",
                key == "DOWN" ? ui("Press a key until UP releases it.")
                              : ui("Release a key pressed with DOWN."),
                "DOWN SHIFT\nRUN 1000\nUP SHIFT"};
    if (key == "ASSERT")
        return {"ASSERT target = expected",
                ui("Compare a register, memory or the LCD with the expected value."),
                "ASSERT REG PC = A0000000"};
    if (key == "REG")
        return {"ASSERT REG register = value", ui("Compare a register with a hexadecimal value."),
                "ASSERT REG PC = A0000000"};
    if (key == "MEM")
        return {"ASSERT MEM address = bytes",
                ui("Compare consecutive bytes at a hexadecimal address."),
                "ASSERT MEM 88000000 = 1234"};
    if (key == "LCD")
        return {"ASSERT LCD = digest",
                ui("Compare the LCD SHA-256 digest with 64 hexadecimal digits."),
                {}};
    if (key == "WAIT")
        return {"WAIT duration",
                ui("Wait in emulated milliseconds (0–600000) or seconds with the s suffix."),
                "WAIT 900ms\nWAIT 2.45s"};
    if (key == "HOLD" || key == "FOR")
        return {"HOLD key [, key …] FOR duration",
                ui("Hold a chord for the specified duration and release it."),
                "HOLD OPTN, EXP, AC/ON FOR 1.3s"};
    if (key == "TAP")
        return {"TAP key", ui("Tap a single calculator key."), "TAP EXE"};
    if (key == "IF" || key == "AND" || key == "THEN" || key == "<>")
        return {"IF condition [AND condition …] THEN",
                ui("Run the block only if all conditions hold."),
                "IF Calc.IsOn AND Calc.Rom.Series <> \"GII\" THEN\n    TAP EXIT\nEND IF"};
    if (key == "SELECT" || key == "CASE" || key == "SELECT CASE" || key == "CASE CALC.ROM.SERIES")
        return {"SELECT CASE Calc.Rom.Series", ui("Run only the matching CASE block."),
                "SELECT CASE Calc.Rom.Series\n    CASE \"GIII\"\n        TAP F1\n    CASE "
                "\"GII\"\n        TAP 5\nEND SELECT"};
    if (key == "SUB" || key == "CALL")
        return {"SUB name", ui("Call a parameterless subroutine. Recursion is disabled."),
                "CALL GoBack\n\nSUB GoBack\n    TAP EXIT\nEND SUB"};
    if (key == "STOP")
        return {"STOP", ui("End the entire macro, even inside a subroutine."),
                "IF Calc.IsOn THEN\n    STOP\nEND IF"};
    if (key == "END" || key.startsWith("END "))
        return {"END IF | END SELECT | END SUB", ui("Close the current block."), {}};
    if (key == "CALC")
        return {"Calc", ui("Read-only calculator properties."), "Calc.IsOn\nCalc.Rom.Series"};
    if (key == "CALC.ISON" || key == "ISON")
        return {"Calc.IsOn : Boolean", ui("Returns TRUE when the calculator is on."),
                "IF Calc.IsOn THEN\n    TAP SHIFT\nEND IF"};
    if (key == "CALC.ROM" || key == "ROM" || key == "CALC.ROM.SERIES" || key == "SERIES")
        return {"Calc.Rom.Series : String", ui("Calculator series identified from the ROM."),
                "\"G\"    \"GII\"    \"GIII\""};
    if (key_names().contains(key))
        return {key, ui("Calculator key"), "TAP " + key};
    return {};
}

struct Lexeme {
    int start, size;
    Ink color;
    int semantic = -1;
};

// Keep properties and procedure names distinct from key labels. Folded text
// still participates in navigation and semantic highlighting.
inline std::vector<Lexeme> lex(const QString& text) {
    std::vector<Lexeme> result;
    if (text.size() > 2048)
        return result;
    QString op;
    bool reg = false;
    int index = 0;
    for (int i = 0; i < text.size();) {
        if (text[i].isSpace()) {
            ++i;
            continue;
        }
        const int start = i;
        const auto c = text[i++];
        if (c == '\'') {
            result.push_back({start, int(text.size()) - start, Ink::comment});
            break;
        }
        if (c == '"') {
            while (i < text.size() && text[i] != '"')
                ++i;
            if (i < text.size())
                ++i;
            result.push_back({start, i - start, Ink::string, 8});
            ++index;
            continue;
        }
        if (c.isLetterOrNumber() || c == '_') {
            while (
                i < text.size() &&
                (text[i].isLetterOrNumber() || text[i] == '_' || (c.isDigit() && text[i] == '.') ||
                 ((op == "TAP" || op == "HOLD" || op == "DOWN" || op == "UP") && text[i] == '/')))
                ++i;
        } else if (c == '<' && i < text.size() && text[i] == '>')
            ++i;
        const auto token = text.mid(start, i - start).toUpper();
        if (!index)
            op = token;
        const auto add = [&](Ink color, int kind = -1) {
            result.push_back({start, i - start, color, kind});
        };
        if (index == 1 && (op == "CALL" || op == "SUB"))
            add(Ink::function, 1);
        else if (index && (op == "TAP" || op == "HOLD" || op == "DOWN" || op == "UP") &&
                 key_names().contains(token))
            add(Ink::constant, 9);
        else if (index == 1 && op == "ASSERT") {
            reg = token == "REG";
            add(Ink::keyword, 6);
        } else if (index >= 2 && op == "ASSERT" && c.isLetterOrNumber()) {
            if (reg && index == 2)
                add(Ink::constant, 9);
            else
                add(Ink::number, 7);
        } else if (commands().contains(token))
            add(Ink::keyword, 6);
        else if (op == "HOLD" && token == "," && !(index % 2))
            add(Ink::op);
        else if (token == "CALC")
            add(Ink::module, 5);
        else if (token == "ISON" || token == "ROM" || token == "SERIES")
            add(Ink::property, 3);
        else if (c.isDigit())
            add(Ink::number, 7);
        else if (!c.isLetterOrNumber())
            add(Ink::op);
        else
            add(Ink::text);
        ++index;
    }
    return result;
}

inline bool token_char(QChar c) {
    return c.isLetterOrNumber() || c == '_' || c == '/';
}
inline int prefix_start(const QString& left) {
    int start = int(left.size());
    while (start && token_char(left[start - 1]))
        --start;
    return start;
}

// Shared, source-aware projection for the editor and the standalone server.
// Invalid statements remain available to completion while a user edits them.
class Outline {
  public:
    QStringList rows;
    std::vector<Statement> code;
    QMap<QString, int> definitions;
    explicit Outline(const QString& text = {}) {
        if (text.size() > max_bytes || text.count('\n') >= max_lines)
            return;
        rows = text.split('\n');
        code = outline(rows);
        for (int i = 0; i < int(code.size()); ++i) {
            const auto& s = code[std::size_t(i)];
            if (s.op == "SUB" && identifier(s.args))
                definitions.insert(s.args.toUpper(), i);
        }
    }
    int definition(const QString& name) const {
        return definitions.value(name.toUpper(), -1);
    }
    CodeHint description(const QString& name, bool sub) const {
        const int at = sub ? definition(name) : -1;
        if (at < 0)
            return describe(name);
        auto doc = ui("Defined on line %1").arg(at + 1);
        int first = at;
        while (first && rows[first - 1].trimmed().startsWith(QLatin1Char(39)))
            --first;
        for (int i = first; i < at; ++i)
            doc += '\n' + rows[i].trimmed().mid(1).trimmed();
        return {code_part(rows[at]), doc, "CALL " + code[std::size_t(at)].args};
    }
    QStringList candidates(int row, int column, const QStringList& keys) const {
        if (row < 0 || row >= rows.size())
            return {};
        const auto left = rows[row].left(column);
        if (left.contains(QLatin1Char(39)) || left.count('"') % 2)
            return {};
        const auto before = left.left(prefix_start(left)).simplified().toUpper();
        int parent = code[std::size_t(row)].parent;
        const auto block = parent < 0 ? QString{} : code[std::size_t(parent)].op;
        if (before.isEmpty()) {
            if (block == "SELECT")
                return {"CASE", "END SELECT"};
            QStringList list{"TAP",  "HOLD", "WAIT", "IF", "SELECT CASE", "STOP",
                             "CALL", "RUN",  "DOWN", "UP", "ASSERT"};
            if (block.isEmpty())
                list << "SUB";
            else if (block == "CASE")
                list << "CASE" << "END SELECT";
            else
                list << "END " + block;
            return list;
        }
        if (before == "CALL") {
            QStringList names;
            for (int n : definitions)
                names << code[std::size_t(n)].args;
            return names;
        }
        if (before == "END" && parent >= 0)
            return {block == "CASE" ? QStringLiteral("SELECT") : block};
        if (before == "ASSERT")
            return {"REG", "MEM", "LCD"};
        if (before == "ASSERT REG") {
            QStringList names{"PC", "PR", "SR", "GBR", "VBR", "SPC", "SSR", "MACH", "MACL"};
            for (int i = 0; i < 16; ++i)
                names << QStringLiteral("R%1").arg(i);
            return names;
        }
        if (before == "TAP" || before == "HOLD" || before == "DOWN" || before == "UP")
            return keys;
        if (before.startsWith("HOLD ")) {
            if (before.contains(" FOR ") || before.endsWith(" FOR"))
                return {};
            if (before.endsWith(',')) {
                auto available = keys;
                for (const auto& k : before.mid(5).split(','))
                    available.removeAll(k.trimmed());
                return available;
            }
            return {"FOR"};
        }
        if (before == "SELECT")
            return {"CASE Calc.Rom.Series"};
        if (before == "CASE" || before.endsWith("<>"))
            return {"\"G\"", "\"GII\"", "\"GIII\""};
        const bool select = before.startsWith("SELECT CASE");
        if (before == "IF" || before.endsWith(" AND") || before == "SELECT CASE")
            return select ? QStringList{"Calc.Rom.Series"}
                          : QStringList{"Calc.IsOn", "Calc.Rom.Series"};
        if (before.endsWith(" CALC."))
            return select ? QStringList{"Rom"} : QStringList{"IsOn", "Rom"};
        if (before.endsWith(" CALC.ROM."))
            return {"Series"};
        if (!before.startsWith("IF "))
            return {};
        if (before.endsWith(" CALC.ROM.SERIES"))
            return {"<>"};
        if (before.endsWith(" CALC.ISON") || before.endsWith('"'))
            return {"THEN", "AND"};
        return {};
    }
};

class LanguageModel {
    using Obj = QJsonObject;
    using Array = QJsonArray;
    Outline source_;
    Array problems_;
    static Obj point(int row, int col) {
        return {{"line", row}, {"character", col}};
    }
    static Obj span(int row, int from, int width) {
        return {{"start", point(row, from)}, {"end", point(row, from + width)}};
    }
    Obj declaration(int row) const {
        const auto& s = source_.code[std::size_t(row)];
        const auto& line = source_.rows[row];
        // A trailing comment may repeat the name. Point at the declaration.
        const auto begin = line.indexOf("SUB", 0, Qt::CaseInsensitive);
        return span(row, int(line.indexOf(s.args, begin + 3)), int(s.args.size()));
    }
    Obj tokens() const {
        Array data;
        int previous = 0, offset = 0;
        for (int row = 0; row < source_.rows.size(); ++row) {
            for (auto t : lex(source_.rows[row])) {
                if (t.semantic < 0)
                    continue;
                data.append(row - previous);
                data.append(t.start - (row == previous ? offset : 0));
                data.append(t.size);
                data.append(t.semantic);
                data.append(0);
                previous = row;
                offset = t.start;
            }
        }
        return {{"data", data}};
    }

  public:
    explicit LanguageModel(const QString& text) : source_(text) {
        try {
            (void)compile(text, {}, nullptr, false);
        } catch (const Diagnostic& e) {
            const int n = std::max(e.line - 1, 0);
            const auto row = source_.rows.value(n);
            problems_.append(Obj{{"range", span(n, 0, int(row.size()))},
                                 {"severity", 1},
                                 {"source", "e98 BASIC"},
                                 {"message", QString::fromUtf8(e.what())}});
        }
    }
    QJsonValue request(const QString& method, const QString& uri, const Obj& position) const {
        if (method == "diagnostic")
            return Obj{{"kind", "full"}, {"items", problems_}};
        if (method == "semanticTokens/full")
            return tokens();
        if (method == "documentSymbol") {
            Array symbols;
            for (int n : source_.definitions) {
                const auto& s = source_.code[std::size_t(n)];
                const auto last = std::max(n, s.last);
                symbols.append(
                    Obj{{"name", s.args},
                        {"kind", 12},
                        {"detail", code_part(source_.rows[n])},
                        {"selectionRange", declaration(n)},
                        {"range", Obj{{"start", point(n, 0)},
                                      {"end", point(last, int(source_.rows[last].size()))}}}});
            }
            return symbols;
        }
        const int row = position["line"].toInt(-1), col = position["character"].toInt(-1);
        if (row < 0 || row >= source_.rows.size() || col < 0 || col > source_.rows[row].size())
            return {};
        const auto& text = source_.rows[row];
        const auto& s = source_.code[std::size_t(row)];
        if (method == "completion") {
            Array result;
            const auto left = text.left(col);
            const int from = prefix_start(left);
            for (const auto& key : source_.candidates(row, col, key_names())) {
                if (!key.startsWith(left.mid(from), Qt::CaseInsensitive))
                    continue;
                const auto hint = source_.description(key, s.op == "CALL");
                result.append(Obj{{"label", key},
                                  {"kind", s.op == "CALL"            ? 3
                                           : key.startsWith("Calc.") ? 10
                                                                     : 14},
                                  {"detail", hint.signature},
                                  {"documentation", hint.description},
                                  {"insertText", key}});
            }
            return result;
        }
        if (method == "signatureHelp") {
            if (text.left(col).contains(QLatin1Char(39)))
                return {};
            const auto left = code_part(text.left(col)).toUpper();
            const bool hold = s.op == "HOLD";
            if (!hold && s.op != "CALL" && s.op != "TAP" && s.op != "WAIT" && s.op != "DOWN" &&
                s.op != "UP" && s.op != "RUN" && s.op != "ASSERT")
                return {};
            const auto target = left.section(' ', 1, 1);
            const bool specific =
                s.op == "ASSERT" && (target == "REG" || target == "MEM" || target == "LCD");
            const auto desc = source_.description(specific         ? target
                                                  : s.op == "CALL" ? s.args
                                                                   : s.op,
                                                  s.op == "CALL");
            if (desc.signature.isEmpty())
                return {};
            if (s.op == "CALL")
                return Obj{{"signatures", Array{Obj{{"label", desc.signature},
                                                    {"documentation", desc.description},
                                                    {"parameters", Array{}}}}},
                           {"activeSignature", 0}};
            Array params;
            int active = 0;
            if (s.op == "ASSERT") {
                if (target != "LCD") {
                    params.append(Obj{{"label", target == "REG"   ? "register"
                                                : target == "MEM" ? "address"
                                                                  : "target"}});
                    active = left.contains('=') ? 1 : 0;
                }
                params.append(Obj{{"label", target == "REG"   ? "value"
                                            : target == "MEM" ? "bytes"
                                            : target == "LCD" ? "digest"
                                                              : "expected"}});
            } else {
                params.append(Obj{{"label", s.op == "RUN"    ? "cycles"
                                            : s.op == "WAIT" ? "duration"
                                                             : "key"}});
                if (hold) {
                    params.append(Obj{{"label", "duration"}});
                    active = (left.contains(" FOR ") || left.endsWith(" FOR")) ? 1 : 0;
                }
            }
            return Obj{{"signatures", Array{Obj{{"label", desc.signature},
                                                {"documentation", desc.description},
                                                {"parameters", params}}}},
                       {"activeSignature", 0},
                       {"activeParameter", active}};
        }
        if (method != "definition" && method != "hover")
            return QJsonValue(QJsonValue::Undefined);
        for (const auto t : lex(text)) {
            if (t.start > col || t.start + t.size < col || t.color == Ink::comment ||
                t.color == Ink::op)
                continue;
            const auto word = text.mid(t.start, t.size);
            if (method == "definition") {
                const int target = t.semantic == 1 ? source_.definition(word) : -1;
                if (target >= 0)
                    return Obj{{"uri", uri}, {"range", declaration(target)}};
                continue;
            }
            auto hint = source_.description(word, t.semantic == 1);
            if (t.color == Ink::constant && key_names().contains(word.toUpper()))
                hint = {word, ui("Calculator key"), "TAP " + word};
            if (t.color == Ink::number && (s.op == "WAIT" || s.op == "HOLD") &&
                duration(word.toUpper()) >= 0)
                hint = {ui("Wait %1 ms").arg(duration(word.toUpper())),
                        ui("Time follows the calculator clock."),
                        {}};
            if (hint.signature.isEmpty())
                continue;
            Array contents{Obj{{"language", "basic"}, {"value", hint.signature}}, hint.description};
            if (!hint.example.isEmpty())
                contents.append(Obj{{"language", "basic"}, {"value", hint.example}});
            return Obj{{"range", span(row, t.start, t.size)}, {"contents", contents}};
        }
        return {};
    }
};
} // namespace emu98::desktop::macros
