#pragma once
#include <cstdint>
#include <QIcon>
#include <QPalette>
#include <QStringList>
#include <array>
#include <functional>
#include "emu98/program_font.hpp"
class QFormLayout;
class QTextCharFormat;
namespace emu98::desktop {
enum class ToolIcon : std::uint8_t {
    save,
    save_as,
    copy,
    undo,
    redo,
    go_to,
    external,
    settings,
    help,
    program,
    create,
    open,
    find,
    wrap,
    upload,
    run,
    stop,
    over,
    into,
    out
};
QStringList external_editor_arguments(const QString& pattern, const QString& path, int line,
                                      int column);
bool open_external_editor(const QString& path, int line = 1, int column = 1);
QIcon editor_icon(const QPalette& palette, ToolIcon kind);
enum class Ink : std::uint8_t {
    background,
    text,
    keyword,
    number,
    string,
    comment,
    op,
    selection,
    current,
    execution,
    error,
    breakpoint,
    gutter,
    variable,
    function,
    parameter,
    property,
    type,
    builtin,
    constant,
    module,
    inlay_type,
    inlay_background,
    count
};
using EditorColors = std::array<QColor, int(Ink::count)>;
QColor ink(Ink role, const QString& language = {});
struct InkStyle {
    bool bold = false, italic = false, underline = false, strike = false;
    QString family{};
    bool operator==(const InkStyle&) const = default;
    void apply(QTextCharFormat& format) const;
    void apply(QFont& font) const;
    QString css() const;
};
InkStyle ink_style(Ink role, const QString& language = {});
using EditorSelections = std::array<QString, 3>;
EditorSelections editor_selections();
void edit_colors(QFormLayout* form, EditorSelections& draft, const QString& language,
                 const std::function<ProgramFont()>& glyphs);
void save_colors(const EditorSelections& draft);
} // namespace emu98::desktop
