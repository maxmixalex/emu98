#pragma once

#include "macro_language.hpp"
#include <QSyntaxHighlighter>
#include <QTextBlock>
namespace emu98::desktop::macros {
class Highlighter final : public QSyntaxHighlighter {
  public:
    explicit Highlighter(QPlainTextEdit* editor) : QSyntaxHighlighter(editor->document()) {}

  private:
    void highlightBlock(const QString& text) override {
        for (auto t : lex(text)) {
            QTextCharFormat format;
            format.setForeground(ink(t.color, QStringLiteral("e98macro")));
            if (t.color == Ink::keyword)
                format.setFontWeight(QFont::Bold);
            setFormat(t.start, t.size, format);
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
        language.completions = [this](const QTextCursor& c) {
            structure();
            return source_.candidates(c.blockNumber(), c.positionInBlock(), keys_);
        };
        language.documentation = [this](const QString& name) {
            structure();
            return source_.description(
                name, code_part(textCursor().block().text()).toUpper().startsWith("CALL "));
        };
        language.token = token_char;
        language.opens_block = [](const QString& prefix) {
            const auto line = code_part(prefix).toUpper();
            return line.startsWith("SUB ") || line.startsWith("SELECT CASE ") ||
                   line.startsWith("CASE ") || (line.startsWith("IF ") && line.endsWith(" THEN"));
        };
        language.folds = [this](const QStringList&) {
            QVector<int> result;
            for (const auto& item : structure())
                result.push_back(item.last);
            return result;
        };
        configure(std::move(language));
    }
    const std::vector<Statement>& structure() {
        if (revision_ != document()->revision()) {
            revision_ = document()->revision();
            source_ = Outline(toPlainText());
        }
        return source_.code;
    }
    QString signature() {
        const auto& code = structure();
        const auto n = textCursor().blockNumber();
        if (n < 0 || n >= int(code.size()) || code[std::size_t(n)].op != "CALL")
            return {};
        const int target = source_.definition(code[std::size_t(n)].args);
        if (target < 0)
            return {};
        return code_part(source_.rows[target]) + QStringLiteral("    F12");
    }

  private:
    QStringList keys_;
    Outline source_;
    int revision_ = -1;
};
} // namespace emu98::desktop::macros
