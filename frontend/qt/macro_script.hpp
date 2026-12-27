#pragma once
#include "emu98/keymap.hpp"
#include "emu98/profile.hpp"
#include "localization.hpp"
#include <QJsonArray>
#include <QJsonDocument>
#include <QSet>
#include <QStringList>
#include <optional>
#include <vector>

// A finite keyboard language. Conditions use a snapshot taken at the start
// of playback. Preview and execution expand exactly the same instructions.
namespace emu98::desktop::macros {
constexpr int max_events = 4096, max_delay = 600000, max_bytes = 1024 * 1024;
constexpr int max_lines = 65536;
enum class Op : u8 { tap, press, release, wait, restart, factory };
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

inline void check(bool ok, int line = 0, const QString& problem = {}) {
    if (!ok) {
        const auto text = problem.isEmpty() ? ui("Invalid keyboard macro") : problem;
        throw Fault((line ? ui("Line %1 — %2").arg(line).arg(text) : text).toStdString());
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

// Bounded expansion avoids arbitrary execution, blocking the UI, or sending
// half a chord when a later line has a syntax error.
inline Program compile(const QString& script, Context context,
                       std::vector<PreviewLine>* preview = nullptr) {
    check(script.size() <= max_bytes && script.count(QLatin1Char('\n')) < max_lines);
    const auto lines = script.split(QLatin1Char('\n'));
    Program result;
    if (preview) {
        preview->clear();
        preview->resize(std::size_t(lines.size()));
    }
    QSet<QString> held;
    struct Block {
        int start, iterations;
        bool outer, otherwise = false;
    };
    std::vector<Block> stack;
    int events = 0, visits = 0;
    bool active = true, restarted = false;
    for (int i = 0; i < lines.size(); ++i) {
        const int line = i + 1;
        check(++visits <= 131072 && lines[i].size() <= 2048, line);
        auto code = lines[i].section(QLatin1Char('\''), 0, 0).simplified();
        auto* row = preview ? &(*preview)[std::size_t(i)] : nullptr;
        if (row) {
            row->depth = int(stack.size());
            row->active = active;
        }
        if (code.isEmpty())
            continue;
        auto fields = code.toUpper().split(QLatin1Char(' '));
        const auto op = fields.takeFirst();
        if (op == QStringLiteral("NAME")) {
            check(i == 0 && !fields.isEmpty() && code.size() <= 128, line);
            result.name = code.mid(5);
            if (row)
                row->heading = ui("Name") + QStringLiteral("  ") + result.name;
            continue;
        }
        if (op == QStringLiteral("IF")) {
            check(stack.size() < 8 && fields.size() == 2 && fields[1] == QStringLiteral("THEN"),
                  line);
            const auto condition = fields.front();
            bool enable = false;
            if (condition == QStringLiteral("AWAKE"))
                enable = context.awake;
            else if (condition == QStringLiteral("SH3"))
                enable = context.sh3;
            else if (condition == QStringLiteral("GIII"))
                enable = context.giii;
            else
                check(false, line);
            if (row)
                row->heading = condition == QStringLiteral("AWAKE")
                                   ? ui("If the calculator is on")
                                   : ui("If the model is %1").arg(condition);
            stack.push_back({i, 0, active});
            active = active && enable;
            continue;
        }
        if (op == QStringLiteral("ELSE")) {
            check(fields.isEmpty() && !stack.empty() && !stack.back().iterations &&
                      !stack.back().otherwise,
                  line);
            if (row) {
                --row->depth;
                row->active = stack.back().outer;
                row->heading = ui("Otherwise");
            }
            stack.back().otherwise = true;
            active = stack.back().outer && !active;
            continue;
        }
        if (op == QStringLiteral("END")) {
            check(fields == QStringList{QStringLiteral("IF")} && !stack.empty() &&
                      !stack.back().iterations,
                  line);
            if (row) {
                --row->depth;
                row->active = stack.back().outer;
                row->heading = ui("End condition");
            }
            active = stack.back().outer;
            stack.pop_back();
            continue;
        }
        if (op == QStringLiteral("REPEAT")) {
            const auto count = fields.value(0).toInt();
            check(fields.size() == 1 && count > 0 && count <= max_events && stack.size() < 8, line);
            if (row)
                row->heading = ui("Repeat %1 times").arg(count);
            stack.push_back({i, count, active});
            continue;
        }
        if (op == QStringLiteral("NEXT")) {
            check(fields.isEmpty() && !stack.empty() && stack.back().iterations, line);
            if (row) {
                --row->depth;
                row->heading = ui("End repeat");
            }
            if (active && --stack.back().iterations)
                i = stack.back().start;
            else
                stack.pop_back();
            continue;
        }
        Step step{Op::tap, line, {}};
        if (op == QStringLiteral("RESTART")) {
            check(fields.isEmpty() && (!active || (!events && !restarted)), line);
            step.op = Op::restart;
            restarted |= active;
        } else if (op == QStringLiteral("CONFIRM")) {
            check(fields == QStringList{QStringLiteral("FACTORY")}, line);
            step.op = Op::factory;
        } else if (op == QStringLiteral("WAIT")) {
            bool ok = false;
            step.milliseconds = fields.value(0).toInt(&ok);
            check(fields.size() == 1 && ok && step.milliseconds >= 0 &&
                      step.milliseconds <= max_delay,
                  line);
            step.op = Op::wait;
        } else {
            check((op == QStringLiteral("PRESS") || op == QStringLiteral("RELEASE") ||
                   op == QStringLiteral("TAP")) &&
                      !fields.isEmpty(),
                  line);
            step.op = op == QStringLiteral("PRESS")     ? Op::press
                      : op == QStringLiteral("RELEASE") ? Op::release
                                                        : Op::tap;
            for (const auto& key : fields) {
                check(key_names().contains(key), line, ui("Unknown key %1").arg(key));
                if (!active)
                    continue;
                check(++events <= max_events, line, ui("Macro recording limit reached."));
                check(held.contains(key) == (step.op == Op::release), line,
                      ui("Check press and release for %1.").arg(key));
                if (step.op == Op::press)
                    held.insert(key);
                else if (step.op == Op::release)
                    held.remove(key);
            }
            step.keys = std::move(fields);
        }
        if (row)
            row->step = step;
        if (active) {
            check(result.steps.size() < max_events * 2, line);
            result.steps.push_back(std::move(step));
        }
    }
    if (!stack.empty())
        check(false, stack.back().start + 1);
    if (!held.empty())
        check(false, int(lines.size()), ui("Check press and release for %1.").arg(*held.begin()));
    check(events > 0);
    return result;
}
} // namespace emu98::desktop::macros
