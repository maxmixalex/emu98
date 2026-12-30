#pragma once

#include <cmath>
#include <locale>
#include <map>
#include <sstream>
#include <string>
#include <string_view>
#include <variant>

namespace emu98::source_condition {
using Variables = std::map<std::string_view, std::string_view>;
struct Invalid {};

// A deliberately side-effect-free expression grammar. Parsing also runs on
// skipped operands so a typo cannot hide behind a short-circuit operation.
class Parser {
  public:
    Parser(std::string_view text, const Variables* vars) : text_(text), vars_(vars) {}
    bool evaluate() {
        const bool value = truth(expression(vars_ != nullptr, 0));
        skip();
        if (!text_.empty())
            throw Invalid{};
        return value;
    }

  private:
    using Value = std::variant<double, std::string, std::nullptr_t>;
    std::string_view text_;
    const Variables* vars_;
    void skip() {
        while (!text_.empty() && (text_.front() == ' ' || text_.front() == '\t'))
            text_.remove_prefix(1);
    }
    static bool identifier(char ch) {
        return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') ||
               ch == '_';
    }
    bool take(std::string_view part) {
        skip();
        if (!text_.starts_with(part) || (identifier(part.back()) && text_.size() > part.size() &&
                                         identifier(text_[part.size()])))
            return false;
        text_.remove_prefix(part.size());
        return true;
    }
    static bool truth(const Value& value) {
        if (const auto* s = std::get_if<std::string>(&value))
            return !s->empty();
        if (const auto* n = std::get_if<double>(&value))
            return *n != 0;
        return false;
    }
    static double numeric(const Value& value) {
        if (const auto* n = std::get_if<double>(&value))
            return *n;
        throw Invalid{};
    }
    Value literal() {
        if (take("True"))
            return 1.;
        if (take("False"))
            return 0.;
        if (take("None"))
            return nullptr;
        if (text_.empty())
            throw Invalid{};
        const char quote = text_.front();
        if (quote == '\'' || quote == '"') {
            text_.remove_prefix(1);
            std::string s;
            while (!text_.empty()) {
                char c = text_.front();
                text_.remove_prefix(1);
                if (c == quote)
                    return s;
                if (c == '\\' && !text_.empty()) {
                    c = text_.front();
                    text_.remove_prefix(1);
                    c = c == 'n' ? '\n' : c == 't' ? '\t' : c == 'r' ? '\r' : c;
                }
                s += c;
            }
            throw Invalid{};
        }
        // The Apple SDK lacks floating-point from_chars. Keep the debugger's
        // decimal point independent of the desktop's locale on every host.
        std::istringstream input{std::string(text_)};
        input.imbue(std::locale::classic());
        double value = 0;
        if (!(input >> std::noskipws >> value) || !std::isfinite(value))
            throw Invalid{};
        text_.remove_prefix(input.eof() ? text_.size() : std::size_t(input.tellg()));
        return value;
    }
    Value primary(bool run, unsigned depth) {
        if (depth > 64)
            throw Invalid{};
        if (take("(")) {
            auto value = expression(run, depth + 1);
            if (!take(")"))
                throw Invalid{};
            return value;
        }
        const bool negative = take("-");
        if (negative || take("+")) {
            auto value = primary(run, depth + 1);
            return run ? (negative ? -1 : 1) * numeric(value) : 0.;
        }
        if (text_.empty())
            throw Invalid{};
        if (!identifier(text_.front()) || (text_.front() >= '0' && text_.front() <= '9'))
            return literal();
        std::size_t length = 0;
        while (length < text_.size() && identifier(text_[length]))
            ++length;
        const auto name = text_.substr(0, length);
        text_.remove_prefix(length);
        if (name == "and" || name == "or" || name == "And" || name == "Or")
            throw Invalid{};
        if (!run)
            return 0.;
        if (name == "True" || name == "False" || name == "None")
            return Parser(name, nullptr).literal();
        const auto item = vars_->find(name);
        if (item == vars_->end())
            throw Invalid{};
        Parser value(item->second, nullptr);
        auto result = value.literal();
        if (!value.text_.empty())
            throw Invalid{};
        return result;
    }
    Value arithmetic(bool run, unsigned depth, bool product = false) {
        auto a = product ? primary(run, depth) : arithmetic(run, depth, true);
        for (;;) {
            skip();
            if (text_.empty() ||
                (product ? std::string_view("*/%") : std::string_view("+-")).find(text_.front()) ==
                    std::string_view::npos)
                return a;
            const char op = text_.front();
            text_.remove_prefix(1);
            auto b = product ? primary(run, depth) : arithmetic(run, depth, true);
            if (!run)
                continue;
            const auto x = numeric(a), y = numeric(b);
            if (y == 0 && (op == '/' || op == '%'))
                throw Invalid{};
            const double n = op == '+'   ? x + y
                             : op == '-' ? x - y
                             : op == '*' ? x * y
                             : op == '/' ? x / y
                                         : x - std::floor(x / y) * y;
            if (!std::isfinite(n))
                throw Invalid{};
            a = n;
        }
    }
    Value comparison(bool run, unsigned depth) {
        if (depth > 64)
            throw Invalid{};
        if (take("not") || take("Not"))
            return double(!truth(comparison(run, depth + 1)));
        auto a = arithmetic(run, depth);
        bool compared = false, ok = true;
        for (;;) {
            std::string_view op;
            for (auto symbol : {"==", "!=", "<>", "<=", ">=", "=", "<", ">", "≤", "≥", "≠"})
                if (take(symbol)) {
                    op = symbol;
                    break;
                }
            if (op.empty())
                return compared ? Value(double(ok)) : a;
            compared = true;
            auto b = arithmetic(run && ok, depth);
            if (run && ok) {
                if (op == "=" || op == "==")
                    ok = a == b;
                else if (op == "!=" || op == "<>" || op == "≠")
                    ok = a != b;
                else if (a.index() != b.index() || std::holds_alternative<std::nullptr_t>(a))
                    throw Invalid{};
                else {
                    const bool less = std::holds_alternative<double>(a)
                                          ? numeric(a) < numeric(b)
                                          : std::get<std::string>(a) < std::get<std::string>(b);
                    ok = op == "<"                 ? less
                         : op == ">"               ? !less && a != b
                         : op == "<=" || op == "≤" ? less || a == b
                                                   : !less;
                }
            }
            a = std::move(b);
        }
    }
    Value expression(bool run, unsigned depth, bool conjunction = false) {
        auto a = conjunction ? comparison(run, depth) : expression(run, depth, true);
        while (conjunction ? (take("and") || take("And") || take("&&"))
                           : (take("or") || take("Or") || take("||"))) {
            const bool evaluate = run && truth(a) == conjunction;
            auto b = conjunction ? comparison(evaluate, depth) : expression(evaluate, depth, true);
            if (evaluate)
                a = std::move(b);
        }
        return a;
    }
};
} // namespace emu98::source_condition
