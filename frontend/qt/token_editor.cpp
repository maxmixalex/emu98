#include <QAbstractItemView>
#include "code_editor.hpp"
#include "pixel_scaling.hpp"
#include "emu98/program_source.hpp"
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QTextBlock>
#include <QTextLayout>
namespace emu98::desktop {
namespace {
int boundary(const QTextDocument* doc, int pos, bool right, bool adjacent = false) {
    auto block = doc->findBlock(pos);
    if (!block.isValid())
        return pos;
    const auto offset = pos - block.position();
    for (auto t : basic_tokens_in(block.text().toStdString())) {
        if (t.start > offset)
            break;
        if (t.start == t.end)
            continue;
        if ((t.start < offset && offset < t.end) ||
            (adjacent && (right ? t.start : t.end) == offset))
            return block.position() + (right ? t.end : t.start);
    }
    return pos;
}
} // namespace
void CodeEditor::snap_selection() {
    if (!token_editor())
        return;
    auto c = textCursor();
    const int a = boundary(document(), c.selectionStart(), false);
    const int b = boundary(document(), c.selectionEnd(), true);
    if (a == c.selectionStart() && b == c.selectionEnd())
        return;
    if (c.hasSelection()) {
        const bool forward = c.position() > c.anchor();
        c.setPosition(forward ? a : b);
        c.setPosition(forward ? b : a, QTextCursor::KeepAnchor);
    } else
        c.setPosition(c.position() - a < b - c.position() ? a : b);
    setTextCursor(c);
}
void CodeEditor::mouseReleaseEvent(QMouseEvent* event) {
    QPlainTextEdit::mouseReleaseEvent(event);
    if (event->button() == Qt::LeftButton)
        snap_selection();
}
void CodeEditor::insertFromMimeData(const QMimeData* source) {
    snap_selection();
    QPlainTextEdit::insertFromMimeData(source);
}
bool CodeEditor::edit_token(QKeyEvent* event) {
    const int key = event->key();
    const bool move = key == Qt::Key_Left || key == Qt::Key_Right;
    const bool remove = key == Qt::Key_Delete || key == Qt::Key_Backspace;
    if (textCursor().hasSelection())
        snap_selection();
    if (!move && !remove)
        return false;
    if (remove && isReadOnly())
        return false;
    if (event->modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier))
        return false;
    const bool keep = event->modifiers().testFlag(Qt::ShiftModifier);
    auto c = textCursor();
    if (c.hasSelection() && (!move || !keep))
        return false;
    const bool right = key == Qt::Key_Right || key == Qt::Key_Delete;
    int pos = c.position();
    int next = boundary(document(), pos, right, true);
    if (pos == next)
        return false;
    dismiss_hint();
    completion_.popup()->hide();
    if (remove) {
        const auto left = boundary(document(), pos, false);
        const auto end = boundary(document(), pos, true);
        c.setPosition(std::min(left, next));
        c.setPosition(std::max(end, next), QTextCursor::KeepAnchor);
        c.removeSelectedText();
    } else
        c.setPosition(next, keep ? QTextCursor::KeepAnchor : QTextCursor::MoveAnchor);
    setTextCursor(c);
    return true;
}

void CodeEditor::paint_tokens(QPainter& painter, const QTextBlock& block, const QPointF& origin) {
    auto* layout = block.layout();
    if (!layout->lineCount())
        return;
    const auto cursor = textCursor();
    const auto runs = layout->formats();
    for (const auto& run : runs) {
        if (!run.format.hasProperty(QTextFormat::UserProperty))
            continue;
        const auto code = u16(run.format.intProperty(QTextFormat::UserProperty));
        auto columns = glyphs().columns(code);
        if (columns.empty())
            continue;
        const auto color = run.format.property(QTextFormat::UserProperty + 1).value<QColor>();
        const int units = std::max(1, run.format.intProperty(QTextFormat::UserProperty + 2));
        for (int i = run.start; i < run.start + run.length; i += units) {
            const auto row = layout->lineForTextPosition(i);
            if (!row.isValid())
                continue;
            const int line_y = qRound(origin.y() + row.y());
            if (line_y > viewport()->height())
                return;
            if (line_y + row.height() < 0)
                continue;
            const int left = qRound(origin.x() + row.cursorToX(i));
            const int right = qRound(origin.x() + row.cursorToX(i + units));
            if (right < 0)
                continue;
            if (left > viewport()->width())
                continue;
            const auto pos = block.position() + i;
            const bool selected = pos >= cursor.selectionStart() && pos < cursor.selectionEnd();
            if (selected)
                painter.fillRect(QRect(left, line_y, right - left, qRound(row.height())),
                                 palette().highlight());
            const QColor fg = selected ? palette().highlightedText().color() : color;
            const int count = int(columns.size());
            const int w = std::clamp(right - left, count,
                                     std::max(count, qRound(row.height() * count / 8.0)));
            const int h =
                std::clamp(qRound(w * 8.0 / count), 8, std::max(8, int(row.height()) - 2));
            const int top = line_y + qRound((row.height() - h) / 2);
            // Scale a whole native cell, not independently rounded rows.
            // Supersample styled outlines to keep a one-pixel stroke visible.
            const bool italic = run.format.fontItalic();
            const bool bold = run.format.fontWeight() >= QFont::DemiBold;
            const int factor = italic || bold ? 4 : 1;
            QImage cell(count * factor, 8 * factor, QImage::Format_ARGB32_Premultiplied);
            cell.fill(Qt::transparent);
            const int slant = italic ? factor : 0;
            const auto edge = [&](int x, int y) {
                return x * (count * factor - slant) / count + (7 - y) * slant / 7;
            };
            for (int x = 0; x < count; ++x)
                for (int y = 0; y < 8; ++y)
                    if (columns[x] & (1u << y))
                        for (int k = 0; k < factor; ++k) {
                            auto* scan = reinterpret_cast<QRgb*>(cell.scanLine(y * factor + k));
                            std::fill(scan + edge(x, y),
                                      scan +
                                          std::min(cell.width(), edge(x + 1, y) + (bold ? 2 : 0)),
                                      qPremultiply(fg.rgba()));
                        }
            pixels::draw(painter, QRectF(left, top, std::min(w, right - left), h), cell);
            if (run.format.fontUnderline())
                painter.fillRect(left, top + h, right - left, 1, fg);
            if (run.format.fontStrikeOut())
                painter.fillRect(left, top + h / 2, right - left, 1, fg);
        }
    }
}
} // namespace emu98::desktop
