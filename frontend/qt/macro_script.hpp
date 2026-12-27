#pragma once
#include "emu98/keymap.hpp"
#include "emu98/profile.hpp"
#include "localization.hpp"
#include <QHash>
#include <QMap>
#include <QSet>
#include <QStringList>
#include <algorithm>
#include <optional>
#include <utility>
#include <vector>

// Parser, static checks and streaming interpreter for E98MACRO BASIC.
namespace emu98::desktop::macros {
constexpr int max_events = 4096, max_delay = 600000, max_bytes = 1024 * 1024;
constexpr int max_lines = 65536;
enum class Op : u8 { tap, press, release, wait, hold, restart };
struct Step {
    Op op;
    int line;
    QStringList keys;
    int milliseconds = 0;
};
// One entry per source block.
struct PreviewLine {
    int depth = 0;
    bool active = true;
    QString heading;
    std::optional<Step> step;
    u64 first_ms = 0;
    int executions = 0;
};
inline const QStringList& key_names() {
    static const auto names = [] {
        QStringList result;
        for (const auto profile : {gii_sh4a.id, std::string_view("fx-fd10-pro")}) {
            for (const auto& binding : key_bindings(profile))
                result << QString::fromStdString(std::string(binding.name));
        }
        result.removeDuplicates();
        result.sort();
        return result;
    }();
    return names;
}

struct Diagnostic final : Fault {
    int line;
    Diagnostic(int n, const QString& message)
        : Fault((n ? ui("Line %1 — %2").arg(n).arg(message) : message).toStdString()), line(n) {}
};
inline void check(bool ok, int line = 0, const QString& problem = {}) {
    if (!ok) {
        const auto text = problem.isEmpty() ? ui("Invalid keyboard macro") : problem;
        throw Diagnostic(line, text);
    }
}

inline QString source(const QByteArray& bytes) {
    check(bytes.size() <= max_bytes && bytes.isValidUtf8() && !bytes.contains('\0'));
    return QString::fromUtf8(bytes);
}

struct Context {
    bool awake = false, sd = false, exam = false;
    QString series, arch, cpu, version, rom_id;
    int ram = 0, flash = 0;
};
using Scope = QHash<QString, QString>;
inline const QStringList& parameter_types() {
    static const auto names =
        QStringLiteral("KEY DURATION INTEGER STRING BOOLEAN").split(QLatin1Char(' '));
    return names;
}
inline const QStringList& queries() {
    static const auto names =
        QStringLiteral(
            "IsOn CpuArch CpuModel RomSeries RomId OsVersion HasSD ExamMode RamBytes FlashBytes")
            .split(QLatin1Char(' '));
    return names;
}

// Read-only, side-effect-free expressions. Both branches are type-checked
// even when the first operand would determine the value of AND or OR.
class Condition {
    enum class Kind : u8 { unknown, boolean, integer, string };
    struct Value {
        Kind kind = Kind::unknown;
        int number = 0;
        QString text;
        static Value boolean(bool b) {
            return {Kind::boolean, b, {}};
        }
        static Value integer(int n) {
            return {Kind::integer, n, {}};
        }
        static Value string(const QString& text) {
            return {Kind::string, 0, text};
        }
    };
    const Context& context_;
    const Scope& scope_;
    QStringList tokens_;
    int line_, pos_ = 0;
    void expect(bool ok) const {
        check(ok, line_, ui("Expected a Boolean expression."));
    }
    bool eat(const QString& word) {
        if (pos_ >= tokens_.size() || tokens_[pos_] != word)
            return false;
        ++pos_;
        return true;
    }
    Value query(const QString& name) const {
        if (name == "ISON")
            return Value::boolean(context_.awake);
        if (name == "HASSD")
            return Value::boolean(context_.sd);
        if (name == "EXAMMODE")
            return Value::boolean(context_.exam);
        if (name == "CPUARCH")
            return Value::string(context_.arch);
        if (name == "CPUMODEL")
            return Value::string(context_.cpu);
        if (name == "ROMSERIES")
            return Value::string(context_.series);
        if (name == "ROMID")
            return Value::string(context_.rom_id);
        if (name == "OSVERSION")
            return Value::string(context_.version);
        if (name == "RAMBYTES")
            return Value::integer(context_.ram);
        if (name == "FLASHBYTES")
            return Value::integer(context_.flash);
        throw Diagnostic(line_, ui("Unknown function %1.").arg(name));
    }
    Value atom(int depth) {
        expect(depth < 32 && pos_ < tokens_.size());
        if (eat("(")) {
            auto v = disjunction(depth + 1);
            expect(eat(")"));
            return v;
        }
        const auto token = tokens_[pos_++];
        if (eat("(")) {
            expect(eat(")"));
            return query(token);
        }
        const auto value = scope_.value(token, token);
        if (value.isEmpty())
            return {};
        if (value == "TRUE" || value == "FALSE")
            return Value::boolean(value == "TRUE");
        if (value.startsWith('"') && value.endsWith('"'))
            return Value::string(value.mid(1, value.size() - 2));
        bool ok = false;
        const int n = value.toInt(&ok);
        if (ok)
            return Value::integer(n);
        expect(scope_.contains(token));
        return Value::string(value);
    }
    Value comparison(int depth) {
        bool negate = false;
        while (eat("NOT"))
            negate = !negate;
        auto a = atom(depth);
        const auto op = tokens_.value(pos_);
        if (op == "=" || op == "<>" || op == ">=" || op == "<=" || op == ">" || op == "<") {
            ++pos_;
            const auto b = atom(depth);
            expect(a.kind == b.kind || a.kind == Kind::unknown || b.kind == Kind::unknown);
            const auto cmp = a.kind == Kind::string ? a.text.compare(b.text, Qt::CaseInsensitive)
                             : a.number > b.number  ? 1
                             : a.number < b.number  ? -1
                                                    : 0;
            a = Value::boolean(op == "="    ? cmp == 0
                               : op == "<>" ? cmp != 0
                               : op == "<"  ? cmp < 0
                               : op == "<=" ? cmp <= 0
                               : op == ">"  ? cmp > 0
                                            : cmp >= 0);
        }
        if (negate)
            return Value::boolean(!truth(a));
        return a;
    }
    bool truth(const Value& value) const {
        expect(value.kind == Kind::boolean || value.kind == Kind::unknown);
        return value.number != 0;
    }
    Value conjunction(int depth) {
        auto v = comparison(depth);
        while (eat("AND")) {
            const bool first = truth(v);
            const bool second = truth(comparison(depth));
            v = Value::boolean(first && second);
        }
        return v;
    }
    Value disjunction(int depth) {
        auto v = conjunction(depth);
        while (eat("OR")) {
            const bool first = truth(v);
            const bool second = truth(conjunction(depth));
            v = Value::boolean(first || second);
        }
        return v;
    }

  public:
    Condition(const Context& context, const Scope& scope, int line)
        : context_(context), scope_(scope), line_(line) {}
    bool evaluate(const QString& source) {
        for (qsizetype i = 0; i < source.size();) {
            const auto start = i;
            const auto c = source[i++];
            if (c.isSpace())
                continue;
            if (c == '"') {
                const auto end = source.indexOf('"', i);
                expect(end >= 0);
                i = end + 1;
            } else if (c.isLetterOrNumber() || c == '_') {
                while (i < source.size() && (source[i].isLetterOrNumber() || source[i] == '_'))
                    ++i;
            } else if ((c == '<' || c == '>') && i < source.size() &&
                       (source[i] == '=' || (c == '<' && source[i] == '>')))
                ++i;
            tokens_.append(source.mid(start, i - start));
        }
        const auto result = disjunction(0);
        expect(pos_ == tokens_.size());
        return truth(result);
    }
};

// The same block map powers execution, the preview tree and editor folding.
// Keep it usable in partially typed source, including an unclosed block.
struct Statement {
    QString op, name;
    QStringList args, types;
    int parent = -1, last = -1, alternative = -1;
    bool balanced = true;
    Op action = Op::tap;
};
inline bool identifier(const QString& word) {
    if (word.isEmpty() || word.size() > 64 || word.front().isDigit())
        return false;
    return std::ranges::all_of(
        word, [](QChar c) { return c.isLetterOrNumber() || c == QLatin1Char('_'); });
}
inline bool is_comment(const QString& code) {
    return code.compare(QStringLiteral("REM"), Qt::CaseInsensitive) == 0 ||
           code.startsWith(QStringLiteral("REM "), Qt::CaseInsensitive);
}
inline QString code_part(const QString& raw) {
    bool quoted = false;
    int end = 0;
    while (end < raw.size()) {
        if (raw[end] == '"')
            quoted = !quoted;
        if (!quoted && raw[end] == QLatin1Char(39))
            break;
        ++end;
    }
    auto code = raw.left(end).simplified();
    return is_comment(code) ? QString{} : code;
}
inline void parse_call(Statement& s, QString tail) {
    // Accept both CALL Digit(EXE, 100) and CALL Digit EXE 100. The
    // space-separated form also handles the physical comma and bracket keys.
    const auto open = tail.indexOf(QLatin1Char('('));
    if (open >= 0 && !tail.left(open).trimmed().contains(QLatin1Char(' ')) &&
        (tail.endsWith(QLatin1Char(')')) || (open > 0 && !tail[open - 1].isSpace()))) {
        s.name = tail.left(open).trimmed();
        // Keep signature help available before the closing parenthesis.
        s.balanced = tail.endsWith(QLatin1Char(')'));
        tail = tail.mid(open + 1, tail.size() - open - (s.balanced ? 2 : 1)).trimmed();
        if (!tail.isEmpty()) {
            s.args.clear();
            bool quoted = false;
            int start = 0;
            for (int i = 0; i < tail.size(); ++i) {
                if (tail[i] == '"')
                    quoted = !quoted;
                else if (!quoted && tail[i] == ',') {
                    s.args.append(tail.mid(start, i - start).trimmed());
                    start = i + 1;
                }
            }
            s.args.append(tail.mid(start).trimmed());
            s.balanced = s.balanced && !quoted;
        } else
            s.args.clear();
    } else if (!s.args.isEmpty())
        s.name = s.args.takeFirst();
}
inline std::vector<Statement> outline(const QStringList& lines) {
    std::vector<Statement> statements(std::size_t(lines.size()));
    std::vector<int> stack;
    for (int i = 0; i < lines.size(); ++i) {
        auto& s = statements[std::size_t(i)];
        const auto code = code_part(lines[i]).toUpper();
        if (!code.isEmpty()) {
            s.args = code.split(QLatin1Char(' '));
            s.op = s.args.takeFirst();
            if (s.op == QStringLiteral("END") && s.args == QStringList{QStringLiteral("REPEAT")}) {
                s.op = QStringLiteral("NEXT");
                s.args.clear();
            }
            // Treat a unit as a suffix, allowing an optional space.
            if ((s.op == QStringLiteral("WAIT") || s.op == QStringLiteral("HOLD")) &&
                s.args.size() > 1 &&
                (s.args.back() == QStringLiteral("MS") || s.args.back() == QStringLiteral("S")) &&
                !s.args[s.args.size() - 2].isEmpty() &&
                s.args[s.args.size() - 2].front().isDigit()) {
                const auto unit = s.args.takeLast();
                s.args.last() += unit;
            }
        }
        if (s.op == QStringLiteral("FUNCTION") || s.op == QStringLiteral("CALL"))
            parse_call(s, code.mid(s.op.size() + 1));
        if (s.op == "FUNCTION") {
            for (auto& arg : s.args) {
                const auto parts = arg.split(" AS ");
                s.types.append(parts.size() == 2 ? parts[1] : QString{});
                if (parts.size() == 2) {
                    arg = parts[0];
                    s.balanced = s.balanced && !parts[1].isEmpty();
                }
            }
        }
        const int header = stack.empty() ? -1 : stack.back();
        s.parent = header;
        if (s.op == QStringLiteral("END") || s.op == QStringLiteral("NEXT") ||
            s.op == QStringLiteral("ELSE")) {
            s.balanced = false;
            if (header < 0)
                continue;
            auto& opener = statements[std::size_t(header)];
            if (s.op == QStringLiteral("ELSE")) {
                if (opener.op == QStringLiteral("IF") && opener.alternative < 0) {
                    opener.alternative = i;
                    s.balanced = true;
                }
            } else if (s.op == QStringLiteral("NEXT") ? opener.op == QStringLiteral("REPEAT")
                                                      : opener.op != QStringLiteral("REPEAT") &&
                                                            s.args.value(0) == opener.op) {
                opener.last = i;
                if (opener.alternative >= 0)
                    statements[std::size_t(opener.alternative)].last = i - 1;
                s.balanced = true;
                stack.pop_back();
            }
        } else {
            if (header >= 0 && statements[std::size_t(header)].alternative >= 0)
                s.parent = statements[std::size_t(header)].alternative;
            if (s.op == QStringLiteral("IF") || s.op == QStringLiteral("FUNCTION") ||
                s.op == QStringLiteral("REPEAT")) {
                if (stack.size() < 8)
                    stack.push_back(i);
                else
                    s.balanced = false;
            }
        }
    }
    return statements;
}

inline bool number_in_range(const QString& word, int low, int high) {
    bool ok = false;
    const int n = word.toInt(&ok);
    return ok && low <= n && n <= high;
}

inline int duration(QString text) {
    const bool ms = text.endsWith(QStringLiteral("MS"));
    const bool seconds = !ms && text.endsWith(QLatin1Char('S'));
    if (ms)
        text.chop(2);
    if (!seconds)
        return number_in_range(text, 0, max_delay) ? text.toInt() : -1;
    text.chop(1);
    const auto whole = text.section(QLatin1Char('.'), 0, 0);
    const auto fraction = text.section(QLatin1Char('.'), 1, 1);
    if (text.startsWith(QLatin1Char('-')) || text.endsWith(QLatin1Char('.')) ||
        !number_in_range(whole, 0, max_delay / 1000) || fraction.size() > 3 ||
        text.count(QLatin1Char('.')) > 1 ||
        !std::ranges::all_of(fraction, [](QChar c) { return c.isDigit(); }))
        return -1;
    const int n = whole.toInt() * 1000 + fraction.leftJustified(3, QLatin1Char('0')).toInt();
    return n <= max_delay ? n : -1;
}

inline bool accepts(const QString& type, const QString& value) {
    if (type == "STRING")
        return value.size() >= 2 && value.startsWith('"') && value.endsWith('"');
    if (type == "BOOLEAN")
        return value == "TRUE" || value == "FALSE";
    if (type == "INTEGER") {
        bool ok = false;
        (void)value.toInt(&ok);
        return ok;
    }
    if (type == "DURATION")
        return duration(value) >= 0;
    if (type == "KEY")
        return key_names().contains(value);
    return type.isEmpty() && std::ranges::any_of(parameter_types(), [&](const QString& candidate) {
               return accepts(candidate, value);
           });
}

inline bool compatible(const QString& expected, const QString& actual) {
    return expected.isEmpty() || actual.isEmpty() || actual == expected ||
           (expected == "DURATION" && actual == "INTEGER");
}
struct Program {
    QString name;
    std::vector<Statement> code;
    QHash<QString, int> definitions;
    // The editor samples a bounded prefix. Runtime never depends on that sample.
    std::vector<Step> steps;
    bool factory = false, truncated = false;
};

// A cursor owns just the live call/loop stack and keyboard state. Unlike a
// host timer per action, the caller can execute chords as one transaction.
class Cursor {
    struct Frame {
        int address;
        Scope scope;
    };
    struct Loop {
        int start, remaining;
        bool yielded = false;
    };
    std::vector<Frame> frames_{{-1, {}}};
    std::vector<Loop> loops_;
    QMap<QString, int> held_;
    int pc_ = 0, matched_ = -1;
    bool started_ = false;
    u64 elapsed_ = 0;
    void inspect(const QString& key) {
        const auto active = [&](const QString& name) {
            return key == name || held_.contains(name);
        };
        if (active("OPTN") && active("EXP") && active("AC/ON"))
            matched_ = 0;
        else if (matched_ >= 0) {
            static const QStringList suffix{"F1", "9", "3"};
            if (key != suffix[matched_])
                matched_ = -1;
            else if (++matched_ == suffix.size()) {
                factory = true;
                matched_ = -1;
            }
        }
    }

  public:
    bool factory = false, truncated = false;
    std::optional<Step> next(const Program& program, const Context& context,
                             std::vector<PreviewLine>* preview = nullptr, bool sampling = false) {
        const auto used = [&](int i, bool action = false) {
            if (!preview)
                return;
            auto& row = preview->at(std::size_t(i));
            row.active = true;
            if (action && !row.executions++)
                row.first_ms = elapsed_;
        };
        const auto& code = program.code;
        int budget = max_lines * 2;
        while (pc_ < int(code.size())) {
            const int i = pc_++, line = i + 1;
            check(--budget > 0, line, ui("The loop must perform a keyboard operation or wait."));
            const auto& s = code[std::size_t(i)];
            const auto& scope = frames_.back().scope;
            const auto resolve = [&](const QString& word) { return scope.value(word, word); };
            if (s.op == "FUNCTION") {
                pc_ = s.last + 1;
                continue;
            }
            used(i);
            if (s.op.isEmpty() || s.op == "NAME")
                continue;
            if (s.op == "IF") {
                if (!Condition(context, scope, line).evaluate(s.name)) {
                    if (s.alternative >= 0) {
                        used(s.alternative);
                        pc_ = s.alternative + 1;
                    } else
                        pc_ = s.last;
                }
                continue;
            }
            if (s.op == "ELSE") {
                pc_ = s.last + 1;
                continue;
            }
            if (s.op == "END") {
                if (s.args.front() == "FUNCTION") {
                    pc_ = frames_.back().address;
                    frames_.pop_back();
                }
                continue;
            }
            if (s.op == "REPEAT") {
                const auto count = s.args.isEmpty() ? -1 : resolve(s.args.front()).toInt();
                check(count > 0 || s.args.isEmpty(), line, ui("Expected a positive repeat count."));
                loops_.push_back({i, count});
                continue;
            }
            if (s.op == "NEXT") {
                auto& loop = loops_.back();
                if (loop.remaining == 1)
                    loops_.pop_back();
                else {
                    check(loop.yielded, line,
                          ui("The loop must perform a keyboard operation or wait."));
                    if (sampling && loop.remaining < 0) {
                        truncated = true;
                        return {};
                    }
                    if (loop.remaining > 0)
                        --loop.remaining;
                    loop.yielded = false;
                    pc_ = loop.start + 1;
                }
                continue;
            }
            used(i, true);
            if (s.op == "CALL") {
                const auto start = program.definitions.value(s.name);
                const auto& def = code[std::size_t(start)];
                Scope local;
                for (int j = 0; j < s.args.size(); ++j) {
                    const auto value = resolve(s.args[j]);
                    check(accepts(def.types[j], value), line,
                          ui("Invalid argument %1.").arg(value));
                    local.insert(def.args[j], value);
                }
                used(start);
                frames_.push_back({pc_, std::move(local)});
                pc_ = start + 1;
                continue;
            }
            Step step{s.action, line, {}};
            if (step.op == Op::restart) {
                check(!started_, line);
            } else if (step.op == Op::wait || step.op == Op::hold) {
                step.milliseconds =
                    duration(resolve(step.op == Op::wait ? s.args.front() : s.name));
                check(step.milliseconds >= 0, line,
                      ui("Wait time must be between 0 and 600000 ms."));
                elapsed_ += u64(step.milliseconds);
            }
            if (step.op != Op::wait && step.op != Op::restart) {
                const bool all = step.op == Op::release && s.args == QStringList{"ALL"};
                const auto args = all ? held_.keys() : s.args;
                for (const auto& word : args) {
                    const auto key = all ? word : resolve(word);
                    check(key_names().contains(key), line, ui("Unknown key %1").arg(key));
                    check(held_.contains(key) == (step.op == Op::release), line,
                          ui("Check press and release for %1.").arg(key));
                    if (step.op == Op::press || step.op == Op::hold)
                        held_.insert(key, line);
                    else if (step.op == Op::release)
                        held_.remove(key);
                    if (context.series == "GIII" && step.op != Op::release)
                        inspect(key);
                    step.keys.append(key);
                }
                if (step.op == Op::hold)
                    for (const auto& key : step.keys)
                        held_.remove(key);
            }
            if (!step.keys.isEmpty() || step.milliseconds > 0)
                for (auto& loop : loops_)
                    loop.yielded = true;
            started_ = true;
            return step;
        }
        if (!held_.empty())
            check(false, held_.first(),
                  ui("Check press and release for %1.").arg(held_.firstKey()));
        return {};
    }
};

// Parse every branch before expansion. Resolve forward calls and bound the
// entire call graph, including dead code, independently of the current device.
inline Program compile(const QString& script, const Context& context,
                       std::vector<PreviewLine>* preview = nullptr, bool sample = true) {
    check(script.size() <= max_bytes && script.count(QLatin1Char('\n')) < max_lines);
    const auto lines = script.split(QLatin1Char('\n'));
    auto code = outline(lines);
    const int count = int(code.size());
    Program result;
    if (preview) {
        preview->clear();
        preview->resize(code.size());
    }
    const auto row_at = [&](int i) { return preview ? &preview->at(std::size_t(i)) : nullptr; };
    const auto statement = [&](int i) -> const Statement& { return code.at(std::size_t(i)); };
    QHash<QString, int> definitions;
    int function = -1;
    Scope placeholders;
    bool has_actions = false;
    for (int i = 0; i < count; ++i) {
        auto& s = code[std::size_t(i)];
        const int line = i + 1;
        const auto& op = s.op;
        const auto& args = s.args;
        check(lines[i].size() <= 2048, line);
        if (!s.balanced)
            check(false, line,
                  op == QStringLiteral("CALL") || op == QStringLiteral("FUNCTION")
                      ? ui("Invalid function signature.")
                      : QString{});
        auto* row = row_at(i);
        if (row) {
            row->active = false;
            if (s.parent >= 0)
                row->depth = row_at(s.parent)->depth + 1;
        }
        if (op.isEmpty())
            continue;
        if (op == QStringLiteral("NAME")) {
            const auto text = code_part(lines[i]);
            check(i == 0 && !args.isEmpty() && text.size() <= 128, line);
            result.name = text.mid(5);
            if (row)
                row->heading = ui("Name") + QStringLiteral("  ") + result.name;
            continue;
        }
        const auto parameter = [&](const QString& word, const QString& expected = QString{}) {
            if (function < 0)
                return false;
            const auto& owner = statement(function);
            const auto index = owner.args.indexOf(word);
            if (index < 0)
                return false;
            check(compatible(expected, owner.types[index]), line,
                  ui("Invalid argument %1.").arg(word));
            return true;
        };
        const auto arg = args.value(0);
        if (op == QStringLiteral("FUNCTION") || op == QStringLiteral("CALL")) {
            check(identifier(s.name) && args.size() <= 16, line, ui("Invalid function signature."));
            if (op == QStringLiteral("FUNCTION")) {
                check(s.parent < 0 && s.last > i, line, ui("Expected END FUNCTION."));
                check(!definitions.contains(s.name), line,
                      ui("Duplicate function %1.").arg(s.name));
                check(!queries().contains(s.name, Qt::CaseInsensitive), line,
                      ui("Duplicate function %1.").arg(s.name));
                QSet<QString> params;
                placeholders.clear();
                for (int j = 0; j < args.size(); ++j) {
                    const auto& type = s.types[j];
                    check(type.isEmpty() || parameter_types().contains(type), line,
                          ui("Invalid parameter %1.").arg(type));
                    placeholders.insert(args[j], type == "BOOLEAN"   ? "TRUE"
                                                 : type == "INTEGER" ? "1"
                                                 : type == "STRING"  ? "\"\""
                                                                     : "");
                }
                for (const auto& word : args) {
                    check(identifier(word) && !params.contains(word), line,
                          ui("Invalid parameter %1.").arg(word));
                    params.insert(word);
                }
                definitions.insert(s.name, i);
                function = i;
            } else {
                for (const auto& word : args)
                    check(parameter(word) || accepts({}, word), line,
                          ui("Invalid argument %1.").arg(word));
            }
            if (row)
                row->heading = code_part(lines[i]);
        } else if (op == QStringLiteral("IF")) {
            check(s.last > i && args.size() >= 2 && args.last() == "THEN", line,
                  ui("Expected IF condition THEN and END IF."));
            s.name = args.mid(0, args.size() - 1).join(' ');
            Condition(context, placeholders, line).evaluate(s.name);
            if (row)
                row->heading = code_part(lines[i]);
        } else if (op == QStringLiteral("ELSE") || op == QStringLiteral("NEXT")) {
            check(args.isEmpty(), line);
            if (row)
                row->heading = op == QStringLiteral("ELSE") ? ui("Otherwise") : ui("End repeat");
        } else if (op == QStringLiteral("END")) {
            check(args.size() == 1, line);
            if (arg == QStringLiteral("FUNCTION")) {
                function = -1;
                placeholders.clear();
            }
            if (row)
                row->heading =
                    arg == QStringLiteral("IF") ? ui("End condition") : ui("End function");
        } else if (op == QStringLiteral("REPEAT")) {
            check(s.last > i, line, ui("Expected NEXT."));
            check(args.isEmpty() ||
                      (args.size() == 1 && (parameter(arg, "INTEGER") || arg.toInt() > 0)),
                  line, ui("Expected a positive repeat count."));
            if (row)
                row->heading =
                    args.isEmpty() ? ui("Repeat until stopped") : ui("Repeat %1 times").arg(arg);
        } else {
            Step step{Op::tap, line, {}};
            if (op == QStringLiteral("RESTART")) {
                check(args.isEmpty(), line);
                step.op = Op::restart;
            } else if (op == QStringLiteral("WAIT")) {
                check(args.size() == 1 && (parameter(arg, "DURATION") || duration(arg) >= 0), line,
                      ui("Wait time must be between 0 and 600000 ms."));
                step.op = Op::wait;
                step.milliseconds = std::max(0, duration(arg));
                if (row && parameter(arg))
                    row->heading = ui("Wait %1 ms").arg(arg);
            } else {
                check(op == QStringLiteral("PRESS") || op == QStringLiteral("RELEASE") ||
                          op == QStringLiteral("TAP") || op == QStringLiteral("HOLD"),
                      line, ui("Unknown instruction %1.").arg(op));
                check(!args.isEmpty(), line);
                step.op = op == QStringLiteral("PRESS")     ? Op::press
                          : op == QStringLiteral("RELEASE") ? Op::release
                                                            : Op::tap;
                if (op == QStringLiteral("HOLD")) {
                    check(args.size() >= 3 && args[args.size() - 2] == QStringLiteral("FOR"), line,
                          ui("Expected HOLD keys FOR duration."));
                    step.op = Op::hold;
                    s.name = s.args.takeLast();
                    s.args.removeLast();
                    check(parameter(s.name, "DURATION") || duration(s.name) >= 0, line,
                          ui("Wait time must be between 0 and 600000 ms."));
                    step.milliseconds = std::max(0, duration(s.name));
                    if (row && parameter(s.name))
                        row->heading =
                            ui("Hold %1 for %2 ms").arg(args.join(QStringLiteral(" + ")), s.name);
                }
                const bool all =
                    step.op == Op::release && args == QStringList{QStringLiteral("ALL")};
                for (const auto& key : args)
                    check(all || parameter(key, "KEY") || key_names().contains(key), line,
                          ui("Unknown key %1").arg(key));
                step.keys = args;
            }
            has_actions = has_actions || step.op != Op::restart;
            s.action = step.op;
            if (row)
                row->step = step;
        }
    }
    check(has_actions);
    std::vector<int> heights(code.size());
    const auto link = [&](auto&& self, int begin, int end, int depth) -> int {
        int height = 0;
        for (int i = begin; i < end; ++i) {
            const auto& s = statement(i);
            if (s.op == QStringLiteral("FUNCTION")) {
                i = s.last;
                continue;
            }
            if (s.op != QStringLiteral("CALL"))
                continue;
            const int target = definitions.value(s.name, -1);
            check(target >= 0, i + 1, ui("Unknown function %1.").arg(s.name));
            const auto& def = statement(target);
            check(s.args.size() == def.args.size(), i + 1,
                  ui("%1 expects %2 arguments.").arg(s.name).arg(def.args.size()));
            auto owner = s.parent;
            while (owner >= 0 && statement(owner).op != "FUNCTION")
                owner = statement(owner).parent;
            for (int j = 0; j < s.args.size(); ++j) {
                const auto& word = s.args[j];
                const auto index = owner < 0 ? -1 : statement(owner).args.indexOf(word);
                const bool valid = index < 0
                                       ? accepts(def.types[j], word)
                                       : compatible(def.types[j], statement(owner).types[index]);
                check(valid, i + 1, ui("Invalid argument %1.").arg(word));
            }
            int& h = heights[std::size_t(target)];
            check(h >= 0 && depth < 16, i + 1,
                  ui("Recursive or excessively nested call to %1.").arg(s.name));
            if (!h) {
                h = -1;
                h = 1 + self(self, target + 1, def.last, depth + 1);
            }
            check(h + depth <= 16, i + 1,
                  ui("Recursive or excessively nested call to %1.").arg(s.name));
            height = std::max(height, h);
        }
        return height;
    };
    link(link, 0, count, 0);
    for (int target : std::as_const(definitions))
        if (!heights[std::size_t(target)])
            link(link, target + 1, statement(target).last, 0);

    result.code = std::move(code);
    result.definitions = std::move(definitions);
    if (sample) {
        Cursor cursor;
        int contacts = 0;
        while (result.steps.size() < max_events && contacts < max_events * 2) {
            auto step = cursor.next(result, context, preview, true);
            if (!step)
                break;
            contacts += int(step->keys.size());
            result.steps.push_back(std::move(*step));
        }
        result.factory = cursor.factory;
        result.truncated =
            cursor.truncated || result.steps.size() == max_events || contacts >= max_events * 2;
    }
    return result;
}
} // namespace emu98::desktop::macros
