#pragma once
#include "emu98/keymap.hpp"
#include "emu98/profile.hpp"
#include "localization.hpp"
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QMap>
#include <QSet>
#include <QStringList>
#include <algorithm>
#include <optional>
#include <utility>
#include <vector>

// A finite keyboard language. Conditions use a snapshot taken at the start
// of playback. Preview and execution expand exactly the same instructions.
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
// One entry per source block. Playback keeps its compact, expanded step list.
struct PreviewLine {
    int depth = 0;
    bool active = true;
    QString heading;
    std::optional<Step> step;
    u64 first_ms = 0;
    int executions = 0;
};
struct Program {
    QString name;
    std::vector<Step> steps;
    bool factory = false;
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

// Keep old recordings editable. Translate all branches, including the ones
// not selected on this calculator. The original file is untouched until Save.
inline QString source(const QByteArray& bytes) {
    check(bytes.size() <= max_bytes && bytes.isValidUtf8() && !bytes.contains('\0'));
    auto text = QString::fromUtf8(bytes);
    if (!text.trimmed().startsWith(QLatin1Char('{')))
        return text;
    const auto root = QJsonDocument::fromJson(bytes).object();
    const auto v = root.value(QStringLiteral("version")).toInt();
    check((v == 1 || v == 2) && root.value(QStringLiteral("format")) == QStringLiteral("e98macro"));
    QStringList output;
    if (v == 2) {
        if (root.value(QStringLiteral("restart")).toBool())
            output << QStringLiteral("RESTART");
        if (root.value(QStringLiteral("factory_giii")).toBool())
            output << QStringLiteral("IF GIII THEN") << QStringLiteral("  CONFIRM FACTORY")
                   << QStringLiteral("END IF");
    }
    auto add = [&](const QString& name) {
        const auto sequence = root.value(name).toArray();
        check(!sequence.isEmpty() && sequence.size() <= max_events);
        for (const auto value : sequence) {
            const auto event = value.toObject();
            const auto key = event.value(QStringLiteral("key")).toString();
            const auto state = event.value(QStringLiteral("down"));
            const auto delay = event.value(QStringLiteral("delay_ms")).toInt(-1);
            const auto awake_delay = v == 2 && event.contains(QStringLiteral("awake_delay_ms"))
                                         ? event.value(QStringLiteral("awake_delay_ms")).toInt(-1)
                                         : delay;
            const bool tap = v == 2 && event.value(QStringLiteral("tap")).toBool();
            const bool awake = v == 2 && event.value(QStringLiteral("if_awake")).toBool();
            check(delay >= 0 && delay <= max_delay && awake_delay >= 0 &&
                  awake_delay <= max_delay && (!awake || tap) &&
                  (tap ? state.isUndefined() : state.isBool()) && key_names().contains(key));
            if (awake || delay != awake_delay) {
                output << QStringLiteral("IF AWAKE THEN");
                if (awake_delay)
                    output << QStringLiteral("  WAIT %1").arg(awake_delay);
                if (!awake) {
                    if (delay)
                        output << QStringLiteral("ELSE") << QStringLiteral("  WAIT %1").arg(delay);
                    output << QStringLiteral("END IF");
                }
            } else if (delay)
                output << QStringLiteral("WAIT %1").arg(delay);
            output << (tap              ? QStringLiteral("TAP ")
                       : state.toBool() ? QStringLiteral("PRESS ")
                                        : QStringLiteral("RELEASE ")) +
                          key;
            if (awake)
                output << QStringLiteral("END IF");
        }
    };
    int conditions = 0;
    for (const auto& variant : {QStringLiteral("sh3"), QStringLiteral("giii")})
        if (v == 2 && root.contains(variant)) {
            output << QStringLiteral("IF %1 THEN").arg(variant.toUpper());
            add(variant);
            output << QStringLiteral("ELSE");
            ++conditions;
        }
    add(QStringLiteral("events"));
    for (int i = 0; i < conditions; ++i)
        output << QStringLiteral("END IF");
    return output.join(QLatin1Char('\n')) + QLatin1Char('\n');
}

struct Context {
    bool awake;
    bool sh3;
    bool giii;
};

// The same block map powers execution, the preview tree and editor folding.
// Keep it usable in partially typed source, including an unclosed block.
struct Statement {
    QString op, name;
    QStringList args;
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
    auto code = raw.section(QLatin1Char('\''), 0, 0).simplified();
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
            s.args = tail.split(QLatin1Char(','));
            for (auto& arg : s.args)
                arg = arg.trimmed();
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

// Warn on the actual GIII self-test sequence, including hand-written or
// recorded macros and calls. The script need not know which OS erases RAM.
inline bool factory_sequence(const std::vector<Step>& steps) {
    const QStringList suffix{QStringLiteral("F1"), QStringLiteral("9"), QStringLiteral("3")};
    QSet<QString> down;
    int matched = -1;
    for (const auto& step : steps) {
        if (step.op == Op::release) {
            for (const auto& key : step.keys)
                down.remove(key);
            continue;
        }
        for (const auto& key : step.keys) {
            if (step.op == Op::press || step.op == Op::hold)
                down.insert(key);
            const auto active = [&](const QString& name) {
                return key == name || down.contains(name);
            };
            if (active(QStringLiteral("OPTN")) && active(QStringLiteral("EXP")) &&
                active(QStringLiteral("AC/ON")))
                matched = 0;
            else if (matched >= 0) {
                if (key != suffix[matched])
                    matched = -1;
                else if (++matched == suffix.size())
                    return true;
            }
        }
        if (step.op == Op::hold)
            for (const auto& key : step.keys)
                down.remove(key);
    }
    return false;
}

// Parse every branch before expansion. Resolve forward calls and bound the
// entire call graph, including dead code, independently of the current device.
inline Program compile(const QString& script, Context context,
                       std::vector<PreviewLine>* preview = nullptr) {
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
        const auto parameter = [&](const QString& word) {
            return function >= 0 && statement(function).args.contains(word);
        };
        const auto arg = args.value(0);
        if (op == QStringLiteral("FUNCTION") || op == QStringLiteral("CALL")) {
            check(identifier(s.name) && args.size() <= 16, line, ui("Invalid function signature."));
            if (op == QStringLiteral("FUNCTION")) {
                check(s.parent < 0 && s.last > i, line, ui("Expected END FUNCTION."));
                check(!definitions.contains(s.name), line,
                      ui("Duplicate function %1.").arg(s.name));
                QSet<QString> params;
                for (const auto& word : args) {
                    check(identifier(word) && !params.contains(word), line,
                          ui("Invalid parameter %1.").arg(word));
                    params.insert(word);
                }
                definitions.insert(s.name, i);
                function = i;
            } else {
                for (const auto& word : args)
                    check(parameter(word) || key_names().contains(word) || duration(word) >= 0,
                          line, ui("Invalid argument %1.").arg(word));
            }
            if (row)
                row->heading = code_part(lines[i]);
        } else if (op == QStringLiteral("IF")) {
            check(s.last > i && args.size() == 2 && args[1] == QStringLiteral("THEN") &&
                      (arg == QStringLiteral("AWAKE") || arg == QStringLiteral("SH3") ||
                       arg == QStringLiteral("GIII")),
                  line, ui("Expected IF condition THEN and END IF."));
            if (row)
                row->heading = arg == QStringLiteral("AWAKE") ? ui("If the calculator is on")
                                                              : ui("If the model is %1").arg(arg);
        } else if (op == QStringLiteral("ELSE") || op == QStringLiteral("NEXT")) {
            check(args.isEmpty(), line);
            if (row)
                row->heading = op == QStringLiteral("ELSE") ? ui("Otherwise") : ui("End repeat");
        } else if (op == QStringLiteral("END")) {
            check(args.size() == 1, line);
            if (arg == QStringLiteral("FUNCTION"))
                function = -1;
            if (row)
                row->heading =
                    arg == QStringLiteral("IF") ? ui("End condition") : ui("End function");
        } else if (op == QStringLiteral("REPEAT")) {
            check(s.last > i, line, ui("Expected NEXT."));
            check(args.size() == 1 && (parameter(arg) || number_in_range(arg, 1, max_events)), line,
                  ui("Repeat count must be between 1 and 4096."));
            if (row)
                row->heading = ui("Repeat %1 times").arg(arg);
        } else {
            Step step{Op::tap, line, {}};
            if (op == QStringLiteral("RESTART")) {
                check(args.isEmpty(), line);
                step.op = Op::restart;
            } else if (op == QStringLiteral("CONFIRM")) {
                // Import-only compatibility for old text and version 2 JSON.
                check(args == QStringList{QStringLiteral("FACTORY")}, line);
                if (row)
                    row->heading = ui("Legacy confirmation");
                continue;
            } else if (op == QStringLiteral("WAIT")) {
                check(args.size() == 1 && (parameter(arg) || duration(arg) >= 0), line,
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
                    check(parameter(s.name) || duration(s.name) >= 0, line,
                          ui("Wait time must be between 0 and 600000 ms."));
                    step.milliseconds = std::max(0, duration(s.name));
                    if (row && parameter(s.name))
                        row->heading =
                            ui("Hold %1 for %2 ms").arg(args.join(QStringLiteral(" + ")), s.name);
                }
                const bool all =
                    step.op == Op::release && args == QStringList{QStringLiteral("ALL")};
                for (const auto& key : args)
                    check(all || parameter(key) || key_names().contains(key), line,
                          ui("Unknown key %1").arg(key));
                step.keys = args;
            }
            s.action = step.op;
            if (row)
                row->step = step;
        }
    }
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

    int events = 0, visits = 0;
    bool restarted = false;
    QMap<QString, int> held;
    u64 elapsed = 0;
    const auto used = [&](int i) {
        if (auto* row = row_at(i))
            row->active = true;
    };
    using Scope = QHash<QString, QString>;
    const auto expand = [&](auto&& self, int begin, int end, const Scope& scope) -> void {
        const auto resolve = [&](const QString& word) { return scope.value(word, word); };
        for (int i = begin; i < end; ++i) {
            const auto& s = statement(i);
            const int line = i + 1;
            check(++visits <= 131072, line, ui("Macro recording limit reached."));
            if (s.op == QStringLiteral("FUNCTION")) {
                i = s.last;
                continue;
            }
            used(i);
            if (s.op.isEmpty() || s.op == QStringLiteral("NAME"))
                continue;
            if (s.op == QStringLiteral("IF")) {
                const auto& condition = s.args.front();
                const bool yes = condition == QStringLiteral("AWAKE")  ? context.awake
                                 : condition == QStringLiteral("GIII") ? context.giii
                                                                       : context.sh3;
                const int alt = s.alternative;
                if (yes)
                    self(self, i + 1, alt < 0 ? s.last : alt, scope);
                else if (alt >= 0) {
                    used(alt);
                    self(self, alt + 1, s.last, scope);
                }
                used(s.last);
                i = s.last;
                continue;
            }
            if (s.op == QStringLiteral("REPEAT")) {
                const int times = resolve(s.args.front()).toInt();
                check(times > 0 && times <= max_events, line,
                      ui("Repeat count must be between 1 and 4096."));
                for (int n = 0; n < times; ++n) {
                    check(++visits <= 131072, line, ui("Macro recording limit reached."));
                    self(self, i + 1, s.last, scope);
                }
                used(s.last);
                i = s.last;
                continue;
            }
            if (auto* row = row_at(i)) {
                if (!row->executions++)
                    row->first_ms = elapsed;
            }
            if (s.op == QStringLiteral("CONFIRM")) {
                result.factory = true;
                continue;
            }
            if (s.op == QStringLiteral("CALL")) {
                const int start = definitions.value(s.name);
                const auto& def = statement(start);
                Scope local;
                for (int j = 0; j < s.args.size(); ++j)
                    local.insert(def.args[j], resolve(s.args[j]));
                used(start);
                used(def.last);
                self(self, start + 1, def.last, local);
                continue;
            }
            Step step{s.action, line, {}};
            if (step.op == Op::restart) {
                check(result.steps.empty() && !restarted, line);
                restarted = true;
            } else if (step.op == Op::wait) {
                const auto delay = resolve(s.args.front());
                check(duration(delay) >= 0, line, ui("Wait time must be between 0 and 600000 ms."));
                step.milliseconds = duration(delay);
                elapsed += u64(step.milliseconds);
            } else {
                if (step.op == Op::hold) {
                    step.milliseconds = duration(resolve(s.name));
                    check(step.milliseconds >= 0, line,
                          ui("Wait time must be between 0 and 600000 ms."));
                    elapsed += u64(step.milliseconds);
                }
                const bool all =
                    step.op == Op::release && s.args == QStringList{QStringLiteral("ALL")};
                const auto args = all ? held.keys() : s.args;
                for (const auto& word : args) {
                    const auto key = all ? word : resolve(word);
                    check(key_names().contains(key), line, ui("Unknown key %1").arg(key));
                    check(++events <= max_events, line, ui("Macro recording limit reached."));
                    check(held.contains(key) == (step.op == Op::release), line,
                          ui("Check press and release for %1.").arg(key));
                    if (step.op == Op::press || step.op == Op::hold)
                        held.insert(key, line);
                    else if (step.op == Op::release)
                        held.remove(key);
                    step.keys.append(key);
                }
                if (step.op == Op::hold) {
                    events += int(step.keys.size());
                    check(events <= max_events, line, ui("Macro recording limit reached."));
                    for (const auto& key : step.keys)
                        held.remove(key);
                }
            }
            check(result.steps.size() < max_events * 2, line, ui("Macro recording limit reached."));
            result.steps.push_back(std::move(step));
        }
    };
    expand(expand, 0, count, Scope{});
    if (!held.empty())
        check(false, held.first(), ui("Check press and release for %1.").arg(held.firstKey()));
    check(events > 0);
    result.factory = result.factory || (context.giii && factory_sequence(result.steps));
    return result;
}
} // namespace emu98::desktop::macros
