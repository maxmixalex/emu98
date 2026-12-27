#pragma once
#include "emu98/program_font.hpp"
#include <QString>

class QWidget;
namespace emu98::desktop {
QString pick_character(QWidget* parent, const ProgramFont& font);
} // namespace emu98::desktop
