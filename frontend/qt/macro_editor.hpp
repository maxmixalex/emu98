#pragma once
#include "macro_script.hpp"
#include "code_editor.hpp"
#include <QSyntaxHighlighter>
#include <QTextBlock>
#include <algorithm>
namespace emu98::desktop::macros {
inline QStringList commands() {
    return QStringLiteral(
               "NAME TAP WAIT PRESS RELEASE IF THEN TRUE FALSE AND OR NOT ELSE END REPEAT NEXT "
               "RESTART HOLD FOR ALL FUNCTION CALL REM AS")
        .split(QLatin1Char(' '));
}
inline CodeHint describe(const QString& key) {
    if (key == QStringLiteral("TAP"))
        return {QStringLiteral("TAP key [key …]"),
                ui("Tap keys in order. Each key is released automatically."),
                QStringLiteral("TAP 2 + 3 EXE")};
    if (key == QStringLiteral("PRESS"))
        return {QStringLiteral("PRESS key [key …]"),
                ui("Press keys together until a matching RELEASE."),
                QStringLiteral("PRESS COS 7 AC/ON\nWAIT 1300\nRELEASE ALL")};
    if (key == QStringLiteral("HOLD") || key == QStringLiteral("FOR"))
        return {QStringLiteral("HOLD key [key …] FOR duration"),
                ui("Hold a chord for the specified duration and release it."),
                QStringLiteral("HOLD COS 7 AC/ON FOR 1.3s")};
    if (key == QStringLiteral("RELEASE") || key == QStringLiteral("ALL"))
        return {QStringLiteral("RELEASE key [key …] | ALL"),
                ui("Release selected keys or all keys held by this macro."),
                QStringLiteral("RELEASE ALL")};
    if (key == QStringLiteral("WAIT"))
        return {QStringLiteral("WAIT duration"),
                ui("Wait in emulated milliseconds (0–600000) or seconds with the s suffix."),
                QStringLiteral("WAIT 250ms\nWAIT 1.5s")};
    if (key == QStringLiteral("REPEAT") || key == QStringLiteral("NEXT"))
        return {QStringLiteral("REPEAT [count] … NEXT"),
                ui("Repeat the block. Omit the count to repeat until stopped."),
                QStringLiteral("REPEAT 3\n    TAP 1\nEND REPEAT")};
    if (key == QStringLiteral("CALL") || key == QStringLiteral("FUNCTION") || key == "AS" ||
        parameter_types().contains(key))
        return {
            QStringLiteral("FUNCTION name(parameter AS type, …)"),
            ui("Call a named sequence with key or duration arguments. Recursion is disabled."),
            QStringLiteral("FUNCTION Strike(k AS Key)\n    TAP k\nEND FUNCTION\nCALL Strike(EXE)")};
    if (key == QStringLiteral("IF") || key == QStringLiteral("THEN") || key == "ELSE" ||
        key == "AND" || key == "OR" || key == "NOT" || key == "TRUE" || key == "FALSE")
        return {QStringLiteral("IF condition THEN … ELSE … END IF"),
                ui("Test a Boolean expression using ROM and device functions."),
                QStringLiteral("IF IsOn() THEN\n    TAP EXIT\nEND IF")};
    if (key == QStringLiteral("END"))
        return {key, ui("Close the current block."),
                QStringLiteral("END IF\nEND FUNCTION\nEND REPEAT")};
    if (key == QStringLiteral("NAME"))
        return {QStringLiteral("NAME title"), ui("Set a display title on the first line."),
                QStringLiteral("NAME Demo")};
    if (key == QStringLiteral("REM"))
        return {QStringLiteral("REM text"),
                ui("Comment a line or append a note with an apostrophe."),
                QStringLiteral("TAP EXE  ' Run")};
    if (key == QStringLiteral("RESTART"))
        return {key, ui("Keep virtual flash, discard volatile RAM, and restart?"), {}};

    if (key == "ISON")
        return {"IsOn() AS Boolean", ui("Returns TRUE when the calculator is on."),
                "IF IsOn() THEN"};
    if (key == "CPUARCH")
        return {"CpuArch() AS String", ui("Processor architecture."),
                "IF CpuArch() = \"SH3\" THEN"};
    if (key == "CPUMODEL")
        return {"CpuModel() AS String", ui("Processor model."), "IF CpuModel() = \"SH7305\" THEN"};
    if (key == "ROMSERIES")
        return {"RomSeries() AS String", ui("Calculator series identified from the ROM."),
                "IF RomSeries() = \"GIII\" THEN"};
    if (key == "ROMID")
        return {"RomId() AS String", ui("Hardware identifier in the ROM."),
                "IF RomId() <> \"\" THEN"};
    if (key == "OSVERSION")
        return {"OsVersion() AS String", ui("Operating system version."),
                "IF OsVersion() <> \"\" THEN"};
    if (key == "HASSD")
        return {"HasSD() AS Boolean", ui("Returns TRUE if an SD slot was detected."),
                "IF HasSD() THEN"};
    if (key == "EXAMMODE")
        return {"ExamMode() AS Boolean", ui("Returns TRUE in examination mode."),
                "IF NOT ExamMode() THEN"};
    if (key == "RAMBYTES")
        return {"RamBytes() AS Integer", ui("RAM capacity in bytes."),
                "IF RamBytes() >= 524288 THEN"};
    if (key == "FLASHBYTES")
        return {"FlashBytes() AS Integer", ui("Flash capacity in bytes."),
                "IF FlashBytes() >= 8388608 THEN"};
    return {};
}
class Highlighter final : public QSyntaxHighlighter {
  public:
    explicit Highlighter(QPlainTextEdit* editor) : QSyntaxHighlighter(editor->document()) {}

  private:
    void highlightBlock(const QString& text) override {
        if (text.size() > 2048)
            return;
        if (is_comment(text.simplified())) {
            setFormat(0, int(text.size()), ink(Ink::comment));
            return;
        }
        static const auto keywords = commands();
        int i = 0;
        while (i < text.size()) {
            if (text[i].isSpace()) {
                ++i;
                continue;
            }
            if (text[i] == QLatin1Char('\'')) {
                setFormat(i, int(text.size()) - i, ink(Ink::comment));
                return;
            }
            const auto start = i;
            if (text[i] == '"') {
                ++i;
                while (i < text.size() && text[i] != '"')
                    ++i;
                if (i < text.size())
                    ++i;
                setFormat(start, i - start, ink(Ink::string));
                continue;
            }
            if (text[i].isLetterOrNumber() || text[i] == '_') {
                while (i < text.size() &&
                       (text[i].isLetterOrNumber() || text[i] == '_' || text[i] == '.'))
                    ++i;
            } else
                ++i;
            const auto token = text.mid(start, i - start).toUpper();
            if (keywords.contains(token) || queries().contains(token, Qt::CaseInsensitive) ||
                parameter_types().contains(token)) {
                QTextCharFormat keyword;
                keyword.setFontWeight(QFont::Bold);
                keyword.setForeground(ink(Ink::keyword));
                setFormat(start, i - start, keyword);
            } else if (token.front().isDigit())
                setFormat(start, i - start, ink(Ink::number));
            else if (key_names().contains(token))
                setFormat(start, i - start, ink(Ink::string));
        }
    }
};

class Editor final : public CodeEditor {
  public:
    Editor(QWidget* parent, std::span<const KeyBinding> bindings) : CodeEditor(parent) {
        gutter_.setObjectName(QStringLiteral("macro-line-numbers"));
        completer().setObjectName(QStringLiteral("macro-completion"));
        new Highlighter(this);
        for (const auto& binding : bindings)
            keys_ << QString::fromUtf8(binding.name);
        keys_.sort();
        CodeLanguage language;
        language.id = QStringLiteral("e98macro");
        language.comment = QStringLiteral("'");
        language.completions = [this](const QTextCursor& cursor) { return complete_macro(cursor); };
        language.hover = [this](const QTextCursor& cursor) { return hint(cursor); };
        language.documentation = [this](const QString& key) { return describe(key.toUpper()); };
        language.definition = [this](const QTextCursor& cursor) { return definition(cursor); };
        language.token = token_char;
        language.opens_block = [](const QString& prefix) {
            const auto line = prefix.section(QLatin1Char(39), 0, 0).simplified().toUpper();
            return line == "ELSE" || line.startsWith("FUNCTION ") || line == "REPEAT" ||
                   line.startsWith("REPEAT ") || (line.startsWith("IF ") && line.endsWith(" THEN"));
        };
        language.folds = [this](const QStringList&) {
            QVector<int> result;
            for (const auto& item : structure())
                result.push_back(item.alternative >= 0 ? item.alternative - 1 : item.last);
            return result;
        };
        configure(std::move(language));
    }
    const std::vector<Statement>& structure() {
        if (revision_ != document()->revision()) {
            revision_ = document()->revision();
            statements_.clear();
            functions_.clear();
            if (blockCount() <= max_lines && document()->characterCount() <= max_bytes + 1) {
                statements_ = outline(toPlainText().split(QLatin1Char('\n')));
                for (int i = 0; i < int(statements_.size()); ++i) {
                    const auto& s = statements_[std::size_t(i)];
                    if (s.op == QStringLiteral("FUNCTION") && identifier(s.name))
                        functions_.insert(s.name, i);
                }
            }
        }
        return statements_;
    }

    QString signature() {
        structure();
        const int n = textCursor().blockNumber();
        if (n < 0 || n >= int(statements_.size()))
            return {};
        const auto& s = statements_[std::size_t(n)];
        if (s.op != QStringLiteral("CALL"))
            return {};
        const int target = functions_.value(s.name, -1);
        if (target < 0)
            return {};
        return code_part(document()->findBlockByNumber(target).text()) + QStringLiteral("    F12");
    }

  private:
    QStringList keys_;
    std::vector<Statement> statements_;
    QMap<QString, int> functions_;
    int revision_ = -1;
    int parent_header(int n) const {
        return n >= 0 && n < int(statements_.size()) ? statements_[std::size_t(n)].parent : -1;
    }
    static bool token_char(QChar c) {
        return !c.isSpace() && !QStringLiteral("'(),").contains(c);
    }
    QString word(const QTextCursor& cursor) const {
        const auto text = cursor.block().text();
        if (is_comment(text.simplified()))
            return {};
        const int pos = cursor.positionInBlock();
        if (text.left(pos).contains(QLatin1Char('\'')))
            return {};
        int start = pos, end = pos;
        while (start > 0 && token_char(text[start - 1]))
            --start;
        while (end < text.size() && token_char(text[end]))
            ++end;
        return text.mid(start, end - start).toUpper();
    }
    int parameter(const QString& key, int n) const {
        for (int header = n; header >= 0; header = parent_header(header)) {
            const auto& s = statements_[std::size_t(header)];
            if (s.op == QStringLiteral("FUNCTION") && s.args.contains(key))
                return header;
        }
        return -1;
    }
    int definition(const QTextCursor& cursor) {
        structure();
        const auto n = cursor.blockNumber();
        if (n < 0 || n >= int(statements_.size()))
            return 0;
        const auto& s = statements_[std::size_t(n)];
        const auto here = word(cursor);
        const int param = parameter(here, n);
        if (param >= 0)
            return param + 1;
        return s.op == QStringLiteral("CALL") ? functions_.value(s.name, -1) + 1 : 0;
    }
    CodeHint hint(const QTextCursor& cursor) {
        structure();
        const int n = cursor.blockNumber();
        if (n < 0 || n >= int(statements_.size()))
            return {};
        const auto token = word(cursor);
        if (token.isEmpty())
            return {};
        const auto& s = statements_[std::size_t(n)];
        const int param = parameter(token, n);
        if (param >= 0 && token != s.op)
            return {token, ui("Parameter of %1").arg(statements_[std::size_t(param)].name),
                    code_part(document()->findBlockByNumber(param).text())};
        if (s.op == QStringLiteral("CALL") && (token == s.name || token == s.op) &&
            functions_.contains(s.name))
            return function_hint(s.name);
        if ((s.op == QStringLiteral("WAIT") || s.op == QStringLiteral("HOLD")) &&
            token == s.args.value(s.args.size() - 1) && duration(token) >= 0)
            return {ui("Wait %1 ms").arg(duration(token)),
                    ui("Time follows the calculator clock."),
                    {}};
        return describe(token);
    }
    CodeHint function_hint(const QString& token) const {
        const int n = functions_.value(token, -1);
        if (n < 0)
            return {};
        auto doc = document()->findBlockByNumber(n).previous().text().trimmed();
        if (doc.startsWith(QLatin1Char('\'')))
            doc = doc.mid(1).trimmed();
        else if (is_comment(doc.simplified()))
            doc = doc.mid(3).trimmed();
        else
            doc.clear();
        return {code_part(document()->findBlockByNumber(n).text()),
                ui("Defined on line %1").arg(n + 1) +
                    (doc.isEmpty() ? QString{} : QStringLiteral("\n") + doc),
                QStringLiteral("CALL ") + token + QStringLiteral("(") +
                    statements_[std::size_t(n)].args.join(QStringLiteral(", ")) +
                    QStringLiteral(")")};
    }
    CodeHint describe(const QString& key) const {
        auto builtin = macros::describe(key);
        if (!builtin.signature.isEmpty())
            return builtin;
        if (functions_.contains(key))
            return function_hint(key);
        if (keys_.contains(key))
            return {key, ui("Calculator key"), QStringLiteral("TAP ") + key};
        return {};
    }
    QStringList candidates(const QStringList& fields) {
        structure();
        const int n = textCursor().blockNumber();
        const int parent = parent_header(n);
        QStringList parameters;
        for (int i = parent; i >= 0; i = parent_header(i)) {
            const auto& header = statements_[std::size_t(i)];
            if (header.op == QStringLiteral("FUNCTION"))
                parameters = header.args;
        }
        if (fields.isEmpty()) {
            auto list = QStringLiteral("TAP HOLD PRESS RELEASE WAIT IF REPEAT RESTART CALL REM")
                            .split(QLatin1Char(' '));
            if (!n)
                list.prepend(QStringLiteral("NAME"));
            if (parent < 0)
                list << QStringLiteral("FUNCTION");
            else {
                const auto& header = statements_[std::size_t(parent)];
                if (header.op == QStringLiteral("IF") &&
                    (header.alternative < 0 || header.alternative == n))
                    list << QStringLiteral("ELSE");
                if (header.op == QStringLiteral("REPEAT"))
                    list << QStringLiteral("NEXT");
                list << QStringLiteral("END");
            }
            return list;
        }
        const auto& op = fields.front();
        if (op == QStringLiteral("CALL") && fields.size() == 1)
            return functions_.keys();
        if (n < 0 || n >= int(statements_.size()))
            return {};
        if (op == QStringLiteral("HOLD") && fields.contains(QStringLiteral("FOR")))
            return parameters;
        if (op == QStringLiteral("HOLD") || op == QStringLiteral("PRESS") ||
            op == QStringLiteral("RELEASE") || op == QStringLiteral("TAP") ||
            op == QStringLiteral("CALL")) {
            auto options = parameters + keys_;
            if (op == QStringLiteral("HOLD") && fields.size() > 1)
                options.prepend(QStringLiteral("FOR"));
            if (op == QStringLiteral("RELEASE") && fields.size() == 1)
                options.prepend(QStringLiteral("ALL"));
            if (op == QStringLiteral("RELEASE")) {
                QStringList held;
                for (int i = n - 1; i >= 0; --i) {
                    const auto& previous = statements_[std::size_t(i)];
                    if (previous.parent != parent || previous.op == QStringLiteral("RELEASE"))
                        break;
                    if (previous.op == QStringLiteral("PRESS"))
                        held += previous.args;
                }
                options = held + options;
            }
            options.removeDuplicates();
            if (op == QStringLiteral("PRESS") || op == QStringLiteral("RELEASE"))
                for (qsizetype i = 1; i < fields.size(); ++i)
                    options.removeAll(fields[i]);
            return options;
        }
        if (fields.size() == 1) {
            if (op == QStringLiteral("IF"))
                return QStringList(queries()) << QStringLiteral("NOT") << QStringLiteral("TRUE")
                                              << QStringLiteral("FALSE");
            if (op == QStringLiteral("END") && parent >= 0) {
                const auto& header = statements_[std::size_t(parent)];
                return {header.op == QStringLiteral("ELSE") ? QStringLiteral("IF") : header.op};
            }

            if (op == QStringLiteral("WAIT") || op == QStringLiteral("REPEAT"))
                return parameters;
        }
        if (op == "IF") {
            if (fields.last() == "AND" || fields.last() == "OR" || fields.last() == "NOT")
                return queries();
            return {"AND", "OR", "THEN"};
        }
        if (op == "FUNCTION") {
            if (fields.last() == "AS")
                return parameter_types();
            return {"AS"};
        }
        return {};
    }

    QStringList complete_macro(const QTextCursor& cursor) {
        const auto before = cursor.block().text().left(cursor.positionInBlock());
        if (before.contains(QLatin1Char('\'')) || is_comment(before.simplified()))
            return {};
        int start = int(before.size());
        while (start && token_char(before[start - 1]))
            --start;
        auto fields =
            before.left(start).simplified().toUpper().split(QLatin1Char(' '), Qt::SkipEmptyParts);
        if (before.left(start).contains(QLatin1Char('(')) && fields.size() == 1)
            fields << QString{};
        return candidates(fields);
    }
};
} // namespace emu98::desktop::macros
