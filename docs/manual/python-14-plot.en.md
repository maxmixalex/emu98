# casioplot - Pixel graphics

`casioplot` operates on a drawing buffer in memory. Drawing functions modify the buffer immediately. Call `show_screen()` to display the result.

```python
import casioplot as cp

cp.clear_screen()
for x in range(64):
    cp.set_pixel(x, 63 - x)
print(cp.get_pixel(0, 63))  # (0, 0, 0)
cp.show_screen()
```

<a id="section-1"></a>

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

Use half-open bounds to calculate the visible part of a rectangle before visiting its pixels. For horizontal bounds `[x, x + w)` the visible columns start at `max(0, x)` and end before `min(128, x + w)`. The same calculation with 64 applies to the rows. If either interval is empty, the visible area is zero.

```python
def visible(x, y, w, h):
    left = max(0, x)
    top = max(0, y)
    right = min(128, x + w)
    bottom = min(64, y + h)
    return max(0, right - left) * max(0, bottom - top)

print(visible(120, 60, 12, 6))  # 32
print(visible(-2, -2, 4, 4))    # 4
print(visible(128, 0, 5, 5))    # 0
```

The second rectangle overlaps the first two rows and columns. The third starts just beyond the right boundary. This calculation counts positions regardless of color. If two objects overlap, counting black pixels after drawing both measures their union when both are solid black on a white background.

<a id="section-2"></a>

## Drawing functions

<a id="api-casioplot.clear_screen"></a>

`casioplot.clear_screen()`

Fill the buffer with white. Return `None`. Call this once at the start of a new drawing. Calling it inside a loop that plots one point per iteration erases all previously plotted points.

When several functions contribute to one picture, leave clearing and display to their caller. Each function can then add its own part. Drawing axes, plotting a curve and lettering the labels in succession keeps all three in the same buffer.

<a id="api-casioplot.set_pixel"></a>

`casioplot.set_pixel(x, y[, color])`

Write color at (x, y). Ignore coordinates outside the drawing area. Return `None`. A later write to the same point replaces its color. Use integer coordinates. For a nonnegative calculated position, `int(x + 0.5)` rounds to the nearest column, choosing the column on the right in a tie.

Floating-point coordinates, a color with missing components or a color name raise `TypeError`. For example, `1.0` in `cp.set_pixel(1.0, 2)` is a float even though its fractional part is zero.

<a id="api-casioplot.get_pixel"></a>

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

<a id="api-casioplot.draw_string"></a>

`casioplot.draw_string(x, y, text[, color[, size]])`

Draw printable ASCII text at the given position. The accepted values for `size` are `"small"`, `"medium"` (the default) and `"large"`. Text outside the drawing area is clipped. Return `None`.

When passing a size by position, include the color first. In `cp.draw_string(2, 4, "Area", "large")`, the fourth argument occupies the color position. For large black text, pass `(0, 0, 0)` fourth and `"large"` fifth. Convert numbers to text with `str(n)` before drawing them.

Size names are case-sensitive. An unrecognized name raises `ValueError`. The `text` argument must be a string. Passing a number raises `TypeError`. For example, use `draw_string(0, 0, "{:.2f}".format(x))` to display a value with two decimal places.

<a id="api-casioplot.show_screen"></a>

`casioplot.show_screen()`

Display the buffer. Multiple writes can be displayed together with a single call. Return `None`. The following example clears the buffer, writes a label and then displays it.

```python
import casioplot as cp

cp.clear_screen()
cp.draw_string(2, 4, "Area", (0, 0, 0), "large")
cp.show_screen()
```

<a id="section-3"></a>

## Example - Visible area of a rectangle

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

For overlapping rectangles, adding the individual visible areas counts the intersection twice. When both are black the buffer already contains their union. Traverse their bounding rectangle once and count the black pixels to find the area actually painted. If axes have already been drawn, their black pixels contribute too. Draw them after the count to exclude them.

**Drawing a bitmap glyph**

Each integer represents a row. Its five low bits encode the five columns. The point `(x, y)` is the top left of the bounding box. Writing only the set bits leaves the background intact, so a glyph need not erase an axis behind it.

```python
import casioplot as cp

def glyph(x, y, rows):
    for row in rows:
        for i in range(5):
            if row & (16 >> i):
                cp.set_pixel(x + i, y)
        y += 1

cp.clear_screen()
a = [14, 17, 17, 31, 17, 17, 17]
glyph(2, 2, a)
glyph(8, 2, a)
cp.show_screen()
```

Read each row from the most significant of the five bits. The first row, 14 (binary `01110`), draws three pixels in the middle. The fourth, 31 (`11111`), spans all five columns. A blank column separates the two letters.

<a id="section-4"></a>

## Common questions

**Why is the curve upside down?** In mathematical coordinates the vertical axis usually points up. For a height y in pixels measured from the bottom, pass `63 - y` as the row. See [mapping a function to pixels](python-transform.en.md) for arbitrary coordinate ranges.

**Why does a black pixel read back correctly before it appears on the screen?** `get_pixel` reads the drawing buffer. Check that `show_screen()` follows the last write and that the program does not clear the buffer between these calls.

**Why is a black label invisible?** Check that the starting point lies inside the drawing area and that a black shape does not occupy the same position. On a black background, set the text color to white.

See also [turtle graphics](python-15-graph.en.md) and [statistical plots](python-15-pyplot.en.md).
