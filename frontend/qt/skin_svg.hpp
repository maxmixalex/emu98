#pragma once
#include <QByteArray>
#include <QSize>

namespace emu98::desktop {
// Static, self-contained SVG subset. Validate before giving bytes to QtSvg.
void validate_skin_svg(const QByteArray& svg, const QSize& canvas);
} // namespace emu98::desktop
