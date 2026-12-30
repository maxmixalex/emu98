# 13. Drawing on the screen

The `casioplot` module works in screen pixels. The monochrome display has 128 columns and 64 rows, with `(0, 0)` at the top left and `(127, 63)` at the bottom right. Horizontal coordinates increase to the right and vertical coordinates downwards. To plot data using the usual upward mathematical axis, reverse the vertical direction during conversion.

<a id="section-1"></a>

## 13.1. The drawing buffer

The function `clear_screen` clears the drawing buffer, `set_pixel` changes one pixel and `show_screen` displays the contents of the buffer. Placing the display call outside the loop presents the complete drawing in one operation. Press [[key:EXIT]] to return to the SHELL.

```python
import casioplot as cp

cp.clear_screen()
for x in range(64):
    cp.set_pixel(x, x)
    cp.set_pixel(127 - x, x)
cp.show_screen()
```

The two points on each row are reflections in the vertical centre line. Because column numbering starts at zero, column `x` is reflected in column `127 - x`. The diagonals reach columns 63 and 64 on the last row.

<a id="section-2"></a>

## 13.2. Choosing a scale

To compare four time readings with a reference of 1,000 milliseconds, use row 32 as the baseline and two milliseconds per row. Calculate each offset relative to the reference, then subtract the offset from the baseline row.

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

| Reading (ms) | Column | Offset | Pixel row |
| --- | --- | --- | --- |
| 1010 | 16 | 5 | 27 |
| 945 | 46 | −28 | 60 |
| 1020 | 76 | 10 | 22 |
| 970 | 106 | −15 | 47 |

Floor division gives `-55 // 2` the value `-28`. Both 944 and 945 map to the same row. Recomputing the row from the original reading after a scale change avoids quantizing the same value twice.

<a id="section-3"></a>

## 13.3. Clipping and bounds

Changing the second reading to 900 yields row 82, below the screen. The function `set_pixel` ignores writes outside the screen. At four milliseconds per row the marker appears on row 57. A horizontal marker three pixels wide fits completely only if its centre lies in columns 1 through 126. See [Coordinate transforms](python-transform.en.md).

Use [get_pixel](python-14-plot.en.md#api-casioplot.get_pixel) to inspect the buffer even before calling `show_screen`. In the preceding plot `cp.get_pixel(16, 27)` returns black, `(0, 0, 0)`, and `cp.get_pixel(16, 28)` returns white, `(255, 255, 255)`. A coordinate outside the screen gives `None`.

<a id="section-4"></a>

## 13.4. Labels and spacing

The `draw_string` function draws text at a specified position. This layout reserves rows 0 through 15 for the title and rows 16 through 63 for the plot. One column on each side accommodates the edges of the outermost markers.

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

The five centres fall in columns 1, 32, 63, 94 and 126. The span of 125 columns gives an ideal width of 31.25 for each of four intervals. Multiplying before dividing spreads the rounding error across the intervals. Evaluating `125 // 4` first would put the last centre in column 125. Handling `n == 1` separately avoids division by zero.

<a id="section-5"></a>

## 13.5. Other drawing interfaces

Use `casioplot` for direct control over pixels. On systems that provide additional graphics modules, [turtle](python-15-graph.en.md) describes a path in terms of distances and turns. The [matplotlib.pyplot](python-15-pyplot.en.md) module takes sequences of data coordinates for lines and scatter plots. Each module manages its own graphics state and coordinate transforms.
