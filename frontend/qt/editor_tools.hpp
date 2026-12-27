#pragma once
#include <cstdint>
#include <QIcon>
#include <QPalette>
#include <array>
class QFormLayout;
namespace emu98::desktop {
enum class ToolIcon : std::uint8_t {
    save,
    save_as,
    undo,
    redo,
    go_to,
    external,
    settings,
    program,
    macro,
    create,
    open,
    find,
    upload,
    run,
    stop,
    over,
    into,
    out
};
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
    count
};
using EditorColors = std::array<QColor, int(Ink::count)>;
QColor ink(Ink role);
EditorColors editor_colors();
void edit_colors(QFormLayout* form, EditorColors& draft);
void save_colors(const EditorColors& draft);
} // namespace emu98::desktop
