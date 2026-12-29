# Pixel graphics (casioplot)

[CASIO Python](python.en.md) » [Library reference](python-library.en.md) » [Graphics and display](python-graphics.en.md) » Pixel graphics (casioplot)  |  [Previous](python-graphics.en.md)  |  [Next](python-15-graph.en.md)

`casioplot` operates on a drawing buffer in memory. Drawing functions modify the buffer immediately. Call `show_screen()` to display the result.

```python
import casioplot as cp

cp.clear_screen()
for x in range(64):
    cp.set_pixel(x, 63 - x)
print(cp.get_pixel(0, 63))  # (0, 0, 0)
cp.show_screen()
```

## Coordinates and colors

The drawing area on the monochrome models is 128 × 64 pixels. Integer coordinates run from `(0, 0)` at the top left to `(127, 63)` at the bottom right. The x-axis points right and the y-axis points down. Moving three pixels right and five up from `(20, 12)` gives `(23, 7)`. Use `range(128)` to visit a complete row and `range(64)` to visit a complete column.

A rectangle with upper left corner `(x, y)`, width w and height h in pixels has lower right corner `(x + w - 1, y + h - 1)`. For positive dimensions, it fits on the screen when `0 <= x`, `x + w <= 128`, `0 <= y` and `y + h <= 64`.

A color is a tuple or list of three integers in the range 0 through 255, in red, green, blue order. The result is white when all three components reach at least 248, 252 and 248 respectively, and black otherwise. The default is black.

| Input color | Appearance | Result of `get_pixel` |
| --- | --- | --- |
| `(0, 0, 0)` | Black | `(0, 0, 0)` |
| `(255, 0, 0)` | Black | `(0, 0, 0)` |
| `(248, 251, 248)` | Black | `(0, 0, 0)` |
| `(248, 252, 248)` | White | `(255, 255, 255)` |

To erase a single point, write `(255, 255, 255)`. Since `get_pixel` returns the converted monochrome color, the original RGB components cannot be recovered from its result.

## Drawing functions

`casioplot.clear_screen()`

Fill the buffer with white. Return `None`. Call this once at the start of a new drawing. Calling it inside a loop that plots one point per iteration erases all previously plotted points.

`casioplot.set_pixel(x, y[, color])`

Write color at (x, y). Ignore coordinates outside the drawing area. Return `None`. A later write to the same point replaces its color. Use integer coordinates. For a nonnegative calculated position, `int(x + 0.5)` rounds to the nearest column, choosing the column on the right in a tie.

`casioplot.get_pixel(x, y)`

Return the current RGB tuple, `(0, 0, 0)` for black or `(255, 255, 255)` for white. Out-of-bounds coordinates return `None`. The buffer need not have been displayed. To test for black, compare the result with the black tuple. Both RGB tuples are nonempty and therefore true in a condition.

```python
import casioplot as cp

cp.clear_screen()
print(cp.get_pixel(127, 63))  # (255, 255, 255)
cp.set_pixel(127, 63)
print(cp.get_pixel(127, 63))  # (0, 0, 0)
cp.set_pixel(128, 63)
print(cp.get_pixel(128, 63))  # None
```

`casioplot.draw_string(x, y, text[, color[, size]])`

Draw printable ASCII text at the given position. The size is `"medium"` (default) or `"large"`. Text outside the drawing area is clipped. Return `None`.

When passing a size by position, include the color first. In `cp.draw_string(2, 4, "Area", "large")`, the fourth argument occupies the color position. For large black text, pass `(0, 0, 0)` fourth and `"large"` fifth. Convert numbers to text with `str(n)` before drawing them.

`casioplot.show_screen()`

Display the buffer. Multiple writes can be displayed together with a single call. Return `None`. The following example clears the buffer, writes a label and then displays it.

```python
import casioplot as cp

cp.clear_screen()
cp.draw_string(2, 4, "Area", (0, 0, 0), "large")
cp.show_screen()
```

## Drawing and checking a clipped rectangle

This program draws a filled rectangle 12 pixels wide and 6 pixels high in the lower right corner. It then visits every position in the original rectangle and counts the black pixels that were actually written.

```python
import casioplot as cp

def box(x, y, w, h):
    for row in range(y, y + h):
        for col in range(x, x + w):
            cp.set_pixel(col, row)

cp.clear_screen()
box(120, 60, 12, 6)
n = 0
for y in range(60, 66):
    for x in range(120, 132):
        if cp.get_pixel(x, y) == (0, 0, 0):
            n += 1
cp.draw_string(2, 2, "Pixels: " + str(n))
cp.show_screen()
```

The display reads `Pixels: 32`. Columns 120 through 127 and rows 60 through 63 give eight columns and four rows, for a total of 32 visible pixels. To display all 72 pixels, move the upper left corner to `(116, 58)` and adjust the counting loops to cover the new rectangle.

## Common questions

**Why is the curve upside down?** In mathematical coordinates the vertical axis usually points up. For a height y in pixels measured from the bottom, pass `63 - y` as the row. See [mapping a function to pixels](python-transform.en.md) for arbitrary coordinate ranges.

**Why does a black pixel read back correctly before it appears on the screen?** `get_pixel` reads the drawing buffer. Check that `show_screen()` follows the last write and that the program does not clear the buffer between these calls.

**Why is a black label invisible?** Check that the starting point lies inside the drawing area and that a black shape does not occupy the same position. On a black background, set the text color to white.

**See also** On Graph 35+E II, [turtle](python-15-graph.en.md) and [matplotlib.pyplot](python-15-pyplot.en.md) supply additional graphics operations.
