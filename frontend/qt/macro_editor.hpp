#pragma once

#include "macro_language.hpp"
#include <QSyntaxHighlighter>
#include <QTextBlock>
namespace emu98::desktop::macros {
class Highlighter final : public QSyntaxHighlighter {
  public:
    explicit Highlighter(CodeEditor* editor)
        : QSyntaxHighlighter(editor->document()), editor_(editor) {}

  private:
    CodeEditor* editor_;
    void highlightBlock(const QString& text) override {
        for (auto t : lex(text)) {
            QTextCharFormat format;
            format.setForeground(editor_->color(t.color));
            editor_->text_style(t.color).apply(format);
            setFormat(t.start, t.size, format);
        }
    }
};

// The desktop editor uses the same outline as the language server. Keep one
// projection per revision, including while the source is incomplete.
inline CodeLanguage editor_language(CodeEditor* editor, std::span<const KeyBinding> bindings) {
    struct Cache {
        int revision = -1;
        Outline outline;
    };
    const auto outline = [editor, cache = std::make_shared<Cache>()]() -> const Outline& {
        if (const int revision = editor->document()->revision(); cache->revision != revision) {
            cache->revision = revision;
            cache->outline = Outline(editor->toPlainText());
        }
        return cache->outline;
    };
    QStringList keys;
    for (const auto& binding : bindings)
        keys << QString::fromUtf8(binding.name);
    if (keys.isEmpty())
        keys = key_names();
    keys.sort();
    CodeLanguage language;
    language.id = QStringLiteral("e98-basic");
    language.comment = QStringLiteral("'");
    language.completions = [outline, keys](const QTextCursor& c) {
        return outline().candidates(c.blockNumber(), c.positionInBlock(), keys);
    };
    language.documentation = [outline, editor](const QString& name) {
        const auto left = code_part(editor->textCursor().block().text()).toUpper();
        return outline().description(name, left.startsWith("CALL "));
    };
    language.token = token_char;
    language.opens_block = [](const QString& prefix) {
        const auto line = code_part(prefix).toUpper();
        return line.startsWith("SUB ") || line.startsWith("SELECT CASE ") ||
               line.startsWith("CASE ") || (line.startsWith("IF ") && line.endsWith(" THEN"));
    };
    language.folds = [outline](const QStringList&) {
        QVector<int> result;
        for (const auto& item : outline().code)
            result.push_back(item.last);
        return result;
    };
    return language;
}
} // namespace emu98::desktop::macros
