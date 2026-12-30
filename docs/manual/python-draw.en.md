# 13. Drawing on the screen

A table tells us the value of each reading. A graph makes it easier to see which readings are close together and where the fastest changes occur. The `casioplot` module on all three models provides only five functions. In combination they let us draw axes, curves and labels.

<a id="section-1"></a>

## 13.1. Drawing points and displaying them

```python
import casioplot as cp

cp.clear_screen()
for x in range(64):
    cp.set_pixel(x, x)
    cp.set_pixel(127 - x, x)
cp.show_screen()
```

The result is a V. Each pass places two points in one row, one moving right from the left edge and the other moving left from the right edge. The last two points occupy columns 63 and 64 of row 63. Numbering starts at zero in both directions, so the rightmost column is 127.

Drawing in a buffer and calling `show_screen` once at the end presents the finished picture. Indenting this call inside the loop displays the successive stages instead. The job of `clear_screen` is to empty the buffer and that of `show_screen` is to display it. Press [[key:EXIT]] to return from the drawing screen to the SHELL.

<a id="section-2"></a>

## 13.2. Choosing a scale for measurements

The monochrome display has 128 columns and 64 rows, with the origin at the upper left. Let row 32 stand for 1,000 milliseconds. Move up a row for every two milliseconds above this reference. Subtract the offset `(ms - 1000) // 2` from 32.

```python
import casioplot as cp

values = [1010, 945, 1020, 970]
cp.clear_screen()
for x in range(0, 128, 4):
    cp.set_pixel(x, 32)
for i in range(len(values)):
    x = 16 + 30 * i
    y = 32 - (values[i] - 1000) // 2
    for dx in [-1, 0, 1]:
        cp.set_pixel(x + dx, y)
cp.show_screen()
```

The centers of the marks are `(16, 27)`, `(46, 60)`, `(76, 22)` and `(106, 47)`. The second lies farthest from the baseline. Note that `-55 // 2` rounds down to `-28`.

The horizontal coordinate depends only on the position in the series. The vertical coordinate depends only on the measurement. Sorting before plotting would destroy the time ordering of adjacent markers. The table shows how each row number arises from quantization.

| Run | Milliseconds | Offset | Pixel row |
| --- | --- | --- | --- |
| 1 | 1010 | 5 | 27 |
| 2 | 945 | −28 | 60 |
| 3 | 1020 | 10 | 22 |
| 4 | 970 | −15 | 47 |

For example, offset −28 includes both 944 and 945. They occupy the same row, so the row number alone cannot recover the difference. Keep the original readings to draw them again at a different scale.

<a id="section-3"></a>

## 13.3. Edges of the picture

Change 945 to 900. The second mark disappears because its row, 82, is below the screen. `set_pixel` ignores out-of-bounds writes. A scale of four milliseconds per row brings it back at row 57. See [coordinate transformations](python-transform.en.md).

The center of a three-pixel mark must lie in columns 1 through 126. At column 0 the left pixel is clipped even when the center is visible. Reserve a separate band for the label. The following layout uses rows 16 through 63 for data, with row 40 as the reference. At four milliseconds per row, the offset must be between −23 and 24 inclusive.

To check marker positions, read the buffer before `cp.show_screen()`. In the first example `cp.get_pixel(16, 27)` returns black `(0, 0, 0)` and `cp.get_pixel(16, 28)` returns white `(255, 255, 255)`. A result of `None` means the position is outside the buffer. See [get_pixel](python-14-plot.en.md#api-casioplot.get_pixel).

<a id="section-4"></a>

## 13.4. Labels and spacing

The function `draw_string` puts a title or a unit on the graph. This plot reserves a band for the title and distributes the marks evenly across the width. Leaving a column at each end makes room for the full three pixels of each outside mark.

```python
import casioplot as cp

values = [1010, 900, 1020, 970, 1000]
n = len(values)
cp.clear_screen()
cp.draw_string(0, 0, "n={}".format(n))
for i in range(n):
    if n == 1:
        x = 64
    else:
        x = 1 + 125 * i // (n - 1)
    y = 40 - (values[i] - 1000) // 5
    if 16 <= y < 64:
        for dx in [-1, 0, 1]:
            cp.set_pixel(x + dx, y)
cp.show_screen()
```

The five centres lie in columns 1, 32, 63, 94 and 126. The 125 columns between the first and last centres give four ideal intervals of 31.25. Multiplying before integer division distributes the rounding error among these intervals. Computing `125 // 4` first and multiplying by `i` afterwards would put the final centre in column 125. A single reading has no intervals, so we put it in the middle.

<a id="section-5"></a>

## 13.5. Choosing a drawing tool

Use `casioplot` for precise control over individual pixels or for pictures shared between all three calculators. On the Graph 35+E II there are two other approaches. To describe a route by moving ahead and turning left or right, use [turtle](python-15-graph.en.md). To draw a line through two columns of coordinates, use [matplotlib.pyplot](python-15-pyplot.en.md). Each module manages its own state and has its own conventions for coordinates and display.
