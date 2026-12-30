#pragma once

#include "emu98/keymap.hpp"
#include "emu98/profile.hpp"
#include "localization.hpp"
#include <QHash>
#include <QRegularExpression>
#include <QSet>
#include <QStringList>
#include <algorithm>
#include <optional>
#include <utility>
#include <vector>

// A line-oriented keyboard language. The editor and language server use the
// same tolerant outline as the compiler, even while a block is unfinished.
namespace emu98::desktop::macros {
constexpr int max_events = 4096, max_delay = 600000, max_bytes = 1024 * 1024;
constexpr int max_lines = 65536;
enum class Op : u8 { tap, wait, hold, test };
struct Step {
    Op op;
    int line;
    QStringList keys;
    int milliseconds = 0;
};
struct PreviewLine {
    int depth = 0;
    bool active = false;
    QString heading;
    std::optional<Step> step;
    u64 first_ms = 0;
    int executions = 0;
};
inline const QStringList& key_names() {
    static const auto names = [] {
        QStringList result;
        for (const auto profile :
             {gii_sh4a.id, fx_sh3_slim_boot.id, std::string_view("fx-fd10-pro")})
            for (const auto& binding : key_bindings(profile))
                result << QString::fromStdString(std::string(binding.name));
        result.removeDuplicates();
        result.sort();
        return result;
    }();
    return names;
}
struct Diagnostic final : Fault {
    int line;
    Diagnostic(int n, const QString& message)
        : Fault(
              (n ? ui("Line %1").arg(n) + QStringLiteral("  ") + message : message).toStdString()),
          line(n) {}
};
inline void check(bool ok, int line = 0, const QString& problem = {}) {
    if (!ok)
        throw Diagnostic(line, problem.isEmpty() ? ui("Invalid keyboard macro") : problem);
}
inline QString source(const QByteArray& bytes) {
    check(bytes.size() <= max_bytes && bytes.isValidUtf8() && !bytes.contains('\0'));
    return QString::fromUtf8(bytes);
}
struct Context {
    bool awake = false;
    QString series;
};
inline const QStringList& commands() {
    static const auto names = QStringLiteral("TAP HOLD FOR WAIT IF AND THEN END SELECT CASE STOP "
                                             "SUB CALL RUN DOWN UP ASSERT REG MEM LCD")
                                  .split(' ');
    return names;
}
inline bool identifier(const QString& text) {
    return !text.isEmpty() && text.size() <= 64 && !text[0].isDigit() &&
           !commands().contains(text, Qt::CaseInsensitive) &&
           text.compare("Calc", Qt::CaseInsensitive) != 0 &&
           std::ranges::all_of(text, [](QChar c) { return c.isLetterOrNumber() || c == '_'; });
}
inline QString code_part(const QString& line) {
    // Quoted strings only contain a ROM series name.
    return line.section(QLatin1Char(39), 0, 0).simplified();
}
inline bool is_test(const QString& script) {
    static const QRegularExpression pattern(R"(^\s*(?:RUN|DOWN|UP|ASSERT)\b)",
                                            QRegularExpression::MultilineOption |
                                                QRegularExpression::CaseInsensitiveOption);
    return pattern.match(script).hasMatch();
}
inline int duration(const QString& text) {
    // Parse base 10 exactly. Millisecond precision without binary rounding.
    static const QRegularExpression ms(R"(^([0-9]+)MS$)");
    static const QRegularExpression sec(R"(^([0-9]+)(?:\.([0-9]{1,3}))?S$)");
    const auto seconds = text.endsWith('S') && !text.endsWith("MS");
    const auto match = (seconds ? sec : ms).match(text);
    if (!match.hasMatch())
        return -1;
    bool ok = false;
    const int whole = match.captured(1).toInt(&ok);
    if (!ok || whole > (seconds ? max_delay / 1000 : max_delay))
        return -1;
    const int n = seconds ? whole * 1000 + match.captured(2).leftJustified(3, '0').toInt() : whole;
    return n <= max_delay ? n : -1;
}

struct Statement {
    QString op, args;
    int parent = -1, last = -1;
    bool balanced = true;
    std::optional<Step> action;
    bool test_power = false;
    QStringList exclude;
    QHash<QString, int> cases;
};
inline std::vector<Statement> outline(const QStringList& lines) {
    std::vector<Statement> code(std::size_t(lines.size()));
    std::vector<int> stack;
    // A CASE is a fold and tree parent, but the matching END SELECT belongs
    // to its SELECT. Popping a case closes only its own group of operations.
    for (int i = 0; i < int(lines.size()); ++i) {
        auto& s = code[std::size_t(i)];
        const auto text = code_part(lines[i]);
        s.op = text.section(' ', 0, 0).toUpper();
        s.args = text.section(' ', 1);
        if ((s.op == "CASE" || s.op == "END") && !stack.empty() &&
            code[std::size_t(stack.back())].op == "CASE") {
            code[std::size_t(stack.back())].last = i - 1;
            stack.pop_back();
        }
        s.parent = stack.empty() ? -1 : stack.back();
        const auto parent = s.parent < 0 ? QString{} : code[std::size_t(s.parent)].op;
        if (s.op == "END") {
            s.balanced = s.parent >= 0 && parent == s.args.toUpper();
            if (s.balanced) {
                code[std::size_t(s.parent)].last = i;
                stack.pop_back();
            }
            continue;
        }
        if (parent == "SELECT" && !s.op.isEmpty() && s.op != "CASE")
            s.balanced = false;
        if (s.op == "IF" || s.op == "SELECT" || s.op == "SUB" || s.op == "CASE") {
            if ((s.op == "SUB" && s.parent >= 0) || (s.op == "CASE" && parent != "SELECT") ||
                stack.size() >= 8)
                s.balanced = false;
            else
                stack.push_back(i);
        }
    }
    return code;
}

inline QString series_name(const QString& token, int line) {
    check(token == "\"G\"" || token == "\"GII\"" || token == "\"GIII\"", line,
          ui("Expected a quoted ROM series."));
    return token.mid(1, token.size() - 2);
}

inline void condition(Statement& s, int line) {
    auto expr = s.args.toUpper();
    const auto expect = [line](bool ok) { check(ok, line, ui("Expected a Boolean expression.")); };
    expect(expr.endsWith(" THEN"));
    expr.chop(5);
    static const QRegularExpression comparison(R"(^CALC\.ROM\.SERIES *<> *(.*)$)");
    for (const auto& term : expr.split(QStringLiteral(" AND "))) {
        if (term == "CALC.ISON") {
            s.test_power = true;
        } else {
            const auto match = comparison.match(term);
            expect(match.hasMatch());
            s.exclude << series_name(match.captured(1), line);
        }
    }
}

inline QString describe_control(const Statement& s) {
    if (s.op == "IF") {
        QStringList parts;
        if (s.test_power)
            parts << ui("the calculator is on");
        for (const auto& name : s.exclude)
            parts << ui("the ROM series is not %1").arg(name);
        return ui("If %1").arg(parts.join(ui(" and ")));
    }
    if (s.op == "END") {
        const auto block = s.args.toUpper();
        if (block == "IF")
            return ui("End condition");
        if (block == "SELECT")
            return ui("End selection");
        return ui("End subroutine");
    }
    if (s.op == "SELECT")
        return ui("Select by ROM series");
    if (s.op == "CASE")
        return ui("For series %1").arg(s.args.mid(1, s.args.size() - 2).toUpper());
    if (s.op == "SUB")
        return ui("Subroutine %1").arg(s.args);
    if (s.op == "CALL")
        return ui("Call %1").arg(s.args);
    if (s.op == "STOP")
        return ui("Stop playback");
    return {};
}
inline QStringList chord(const QString& text, int line) {
    // A literal comma in key position is the comma key. A comma after a
    // complete key is the separator, so even punctuation chords round-trip.
    QStringList keys;
    const auto expect = [line](bool ok) { check(ok, line, ui("Use HOLD key, key FOR duration.")); };
    int i = 0;
    for (;;) {
        while (i < text.size() && text[i].isSpace())
            ++i;
        expect(i < text.size());
        int start = i;
        if (text[i] == ',')
            ++i;
        else
            while (i < text.size() && text[i] != ',' && !text[i].isSpace())
                ++i;
        auto key = text.mid(start, i - start);
        check(key_names().contains(key), line, ui("Unknown key %1").arg(key));
        check(!keys.contains(key), line, ui("Duplicate key %1.").arg(key));
        keys << key;
        while (i < text.size() && text[i].isSpace())
            ++i;
        if (i >= text.size())
            return keys;
        expect(text[i++] == ',');
    }
}

struct Program {
    std::vector<Statement> code;
    QHash<QString, int> definitions;
    std::vector<Step> steps;
    bool factory = false, truncated = false;
};

class Cursor {
    std::vector<int> returns_;
    int pc_ = 0, matched_ = -1;
    u64 elapsed_ = 0;
    void inspect(const Step& step) {
        if (step.op == Op::wait || step.op == Op::test)
            return;
        if (step.keys.contains("OPTN") && step.keys.contains("EXP") &&
            step.keys.contains("AC/ON")) {
            matched_ = 0;
            return;
        }
        if (matched_ < 0)
            return;
        static const QStringList suffix{"F1", "9", "3"};
        if (!step.keys.contains(suffix[matched_]))
            matched_ = -1;
        else if (++matched_ == suffix.size()) {
            factory = true;
            matched_ = -1;
        }
    }

  public:
    bool factory = false;
    bool can_queue_tap_or_wait(const Program& program) const {
        if (pc_ >= int(program.code.size()))
            return false;
        const auto& op = program.code[std::size_t(pc_)].op;
        return op == "TAP" || op == "WAIT";
    }
    std::optional<Step> next(const Program& program, const Context& context,
                             std::vector<PreviewLine>* preview = nullptr) {
        const auto used = [&](int i, bool action = false) {
            if (!preview)
                return;
            auto& row = preview->at(std::size_t(i));
            row.active = true;
            if (action && !row.executions++)
                row.first_ms = elapsed_;
        };
        const auto& code = program.code;
        // Also bound work between yields when a call graph fans out into
        // many empty or inactive branches.
        int budget = max_lines * 2;
        while (pc_ < int(code.size())) {
            const int i = pc_++;
            check(--budget > 0, i + 1, ui("Too many instructions between operations."));
            const auto& s = code[std::size_t(i)];
            if (s.op == "SUB") {
                pc_ = s.last + 1;
                continue;
            }
            if (s.op != "CASE")
                used(i, s.action.has_value() || s.op == "CALL");
            if (s.op == "STOP") {
                pc_ = int(code.size());
                return {};
            }
            if (s.op == "IF") {
                if ((s.test_power && !context.awake) || s.exclude.contains(context.series))
                    pc_ = s.last;
            } else if (s.op == "SELECT") {
                const int branch = s.cases.value(context.series, -1);
                if (branch >= 0)
                    used(branch);
                pc_ = branch < 0 ? s.last : branch + 1;
            } else if (s.op == "CASE")
                pc_ = code[std::size_t(s.parent)].last;
            else if (s.op == "CALL") {
                const int entry = program.definitions.value(s.args.toUpper());
                used(entry);
                returns_.push_back(pc_);
                pc_ = entry + 1;
            } else if (s.op == "END" && s.args.toUpper() == "SUB") {
                pc_ = returns_.back();
                returns_.pop_back();
            } else if (s.action) {
                if (context.series == "GIII")
                    inspect(*s.action);
                elapsed_ += u64(s.action->milliseconds);
                return s.action;
            }
        }
        return {};
    }
};

inline Program compile(const QString& script, const Context& context,
                       std::vector<PreviewLine>* preview = nullptr, bool sample = true) {
    check(script.size() <= max_bytes && script.count('\n') < max_lines &&
          !script.contains(QChar::Null));
    const auto lines = script.split('\n');
    Program program;
    auto& code = program.code;
    code = outline(lines);
    if (preview)
        preview->assign(code.size(), PreviewLine{});
    for (int i = 0; i < int(code.size()); ++i) {
        auto& s = code[std::size_t(i)];
        const int line = i + 1;
        const auto& op = s.op;
        const auto args = s.args.toUpper();
        check(lines[i].size() <= 2048 && s.balanced, line);
        if (op == "SUB" || op == "SELECT" || op == "IF")
            check(s.last >= 0, line, ui("Expected END %1.").arg(op));
        if (op == "SUB" || op == "CALL") {
            check(identifier(s.args), line, ui("Expected a subroutine name."));
            if (op == "SUB") {
                check(!program.definitions.contains(args), line,
                      ui("Duplicate subroutine %1.").arg(s.args));
                program.definitions.insert(args, i);
            }
        } else if (op == "STOP")
            check(args.isEmpty(), line);
        else if (op == "IF")
            condition(s, line);
        else if (op == "SELECT") {
            check(args == "CASE CALC.ROM.SERIES", line,
                  ui("Expected SELECT CASE Calc.Rom.Series."));
        } else if (op == "CASE") {
            const auto key = series_name(args, line);
            auto& cases = code[std::size_t(s.parent)].cases;
            check(!cases.contains(key), line, ui("Duplicate CASE %1.").arg(args));
            cases.insert(key, i);
        } else if (op == "ASSERT") {
            static const QRegularExpression assertion(
                R"(^(?:(REG) (R[0-9]|R1[0-5]|PC|PR|SR|GBR|VBR|SPC|SSR|MACH|MACL) *= *([0-9A-F]{1,8})|(MEM) ([0-9A-F]{1,8}) *= *((?:[0-9A-F]{2})+)|(LCD) *= *([0-9A-F]{64}))$)");
            const auto m = assertion.match(args);
            check(m.hasMatch(), line, ui("Invalid assertion"));
            const auto k = !m.captured(1).isEmpty() ? 1 : !m.captured(4).isEmpty() ? 4 : 7;
            s.action =
                Step{Op::test, line,
                     k == 7 ? QStringList{"LCD", m.captured(8).toLower()}
                            : QStringList{m.captured(k), m.captured(k + 1), m.captured(k + 2)}};
        } else if (op == "RUN" || op == "UP" || op == "DOWN") {
            if (op == "RUN") {
                bool ok = false;
                const auto n = args.toUInt(&ok, 10);
                check(ok && n > 0 && n <= 200000000, line, ui("Invalid cycle count"));
            } else {
                check(key_names().contains(args), line, ui("Unknown key %1").arg(s.args));
            }
            s.action = Step{Op::test, line, {op, args}};
        } else if (op == "TAP") {
            check(key_names().contains(args), line, ui("Unknown key %1").arg(s.args));
            s.action = Step{Op::tap, line, {args}};
        } else if (op == "WAIT" || op == "HOLD") {
            const int sep = int(args.lastIndexOf(" FOR "));
            const bool hold = op == "HOLD";
            check(!hold || sep > 0, line, ui("Use HOLD key, key FOR duration."));
            const auto ms = duration(hold ? args.mid(sep + 5) : args);
            check(ms >= (hold ? 1 : 0), line, ui("Expected a duration in ms or s, up to 600 s."));
            s.action = Step{hold ? Op::hold : Op::wait, line,
                            hold ? chord(args.left(sep), line) : QStringList{}, ms};
        } else if (op != "END" && !op.isEmpty())
            throw Diagnostic(line, ui("Unknown command %1.").arg(op));
        if (preview) {
            auto& row = preview->at(std::size_t(i));
            if (s.parent >= 0)
                row.depth = preview->at(std::size_t(s.parent)).depth + 1;
            row.step = s.action;
            if (!s.action)
                row.heading = describe_control(s);
        }
    }

    // Reject recursion and undefined references even in unreachable code.
    std::vector<int> heights(code.size());
    const auto link = [&](auto&& self, int begin, int end, int depth) -> int {
        int height = 0;
        for (int i = begin; i < end; ++i) {
            const auto& s = code[std::size_t(i)];
            if (s.op == "SUB") {
                i = s.last;
                continue;
            }
            if (s.op == "SELECT")
                check(!s.cases.empty(), i + 1, ui("Expected CASE."));
            if (s.op != "CALL")
                continue;
            const auto target = program.definitions.value(s.args.toUpper(), -1);
            check(target >= 0, i + 1, ui("Unknown subroutine %1.").arg(s.args));
            const auto& def = code[std::size_t(target)];
            int& h = heights[std::size_t(target)];
            const auto error = ui("Recursive or excessively nested call to %1.").arg(s.args);
            check(h >= 0 && depth < 16, i + 1, error);
            if (!h) {
                h = -1;
                h = 1 + self(self, target + 1, def.last, depth + 1);
            }
            check(h + depth <= 16, i + 1, error);
            height = std::max(height, h);
        }
        return height;
    };
    link(link, 0, int(code.size()), 0);
    for (int target : std::as_const(program.definitions))
        if (!heights[std::size_t(target)])
            link(link, target + 1, code[std::size_t(target)].last, 0);
    if (sample) {
        Cursor cursor;
        while (program.steps.size() < max_events) {
            auto step = cursor.next(program, context, preview);
            if (!step)
                break;
            program.steps.push_back(std::move(*step));
        }
        program.factory = cursor.factory;
        // A full preview can still be complete. Inspect one more action
        // without adding a time or visit to the previewed lines.
        program.truncated =
            program.steps.size() == max_events && cursor.next(program, context).has_value();
    }
    return program;
}
// Record the matrix as intervals of constant contacts. Staggered chords
// become consecutive HOLD statements. A complete click with no elapsed
// emulated millisecond becomes TAP, never an invalid zero-length hold.
inline QString recorded(const auto& events) {
    QString result;
    QStringList held;
    QSet<QString> sampled;
    for (const auto& e : events) {
        for (u64 remaining = e.delay_ms; remaining;) {
            const auto chunk = std::min<u64>(remaining, max_delay);
            remaining -= chunk;
            const auto time = QString::number(qulonglong(chunk)) + QStringLiteral("ms\n");
            if (held.empty())
                result += QStringLiteral("WAIT ") + time;
            else {
                result += QStringLiteral("HOLD ") + held.join(QStringLiteral(", ")) +
                          QStringLiteral(" FOR ") + time;
                for (const auto& name : std::as_const(held))
                    sampled.insert(name);
            }
        }
        const auto key = QString::fromStdString(e.key);
        if (e.down) {
            if (!held.contains(key))
                held << key;
        } else if (held.removeOne(key) && !sampled.remove(key))
            result += QStringLiteral("TAP ") + key + '\n';
    }
    return result;
}
} // namespace emu98::desktop::macros
