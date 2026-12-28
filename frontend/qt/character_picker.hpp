#pragma once
#include "emu98/program_font.hpp"
#include <QString>
#include <QIcon>
class QPalette;

class QWidget;
namespace emu98::desktop {
QIcon program_glyph(const std::vector<std::uint8_t>& columns, const QPalette& palette, int scale);
QString pick_character(QWidget* parent, const ProgramFont& font);
} // namespace emu98::desktop
