# Mapping a function to pixels

<a id="section-1"></a>

## Endpoints and origin

Let `xmin` and `xmax` be the left and right bounds, and `ymax` and `ymin` the upper and lower bounds. Columns 0 through 127 give 128 samples with 127 intervals. Sample `xmin` at column 0 and `xmax` at column 127. Rows increase downwards, so row 0 corresponds to `ymax`.

```text
x   = xmin + column * (xmax - xmin) / 127
row = (ymax - y) * 63 / (ymax - ymin)
```

The width appears in the denominator as 127 because the two end pixels are both included. In the reverse direction, to locate a known value on the screen, use `column = (x - xmin) * 127 / (xmax - xmin)`. Both coordinate ranges must have positive width. Inverting the vertical transform gives the value represented by the center of a row.

```text
y = ymax - row * (ymax - ymin) / 63
```

For `[-1, 1]`, one vertical pixel corresponds to `2 / 63`. The two central rows, 31 and 32, represent `1 / 63` and `-1 / 63`. There is no row exactly at zero. Translating a displayed point back to a number incurs up to half a row of rounding error when rounding to the nearest pixel.

<a id="section-2"></a>

## Draw one period

```python
import math
import casioplot as cp

xmin, xmax = -math.pi, math.pi
ymin, ymax = -1, 1
cp.clear_screen()
for col in range(128):
    x = xmin + col * (xmax - xmin) / 127
    y = math.sin(x)
    if ymin <= y <= ymax:
        row = (ymax - y) * 63 / (ymax - ymin)
        cp.set_pixel(col, int(row + 0.5))
cp.show_screen()
```

The range check ensures the row is nonnegative. Adding 0.5 before truncation rounds to the nearest pixel, choosing the larger row in a tie. At either edge the curve should fall on one of the two middle rows.

The minimum is near column 32 and the maximum near column 95. The two middle samples lie on opposite sides of zero because there are an even number of columns. A curve that rises near the left edge of this particular interval has the vertical direction reversed or the two x limits exchanged.

<a id="section-3"></a>

## Clipping and sampling

With a vertical range of `[-0.5, 0.5]`, the peaks should leave gaps. Clamping all values to the boundary would create artificial horizontal lines. For a discontinuous function, skip a point with a zero denominator. When joining successive samples, also end the previous segment there.

A sample per column may miss narrow features. Reduce the horizontal range, redraw and compare. Changing display magnification enlarges the existing pixels without adding samples.

To draw a reciprocal curve, test successive arguments as well as the current one. With the symmetric window below no sampled value of `x` is exactly zero. The pole still lies between columns 63 and 64. A line between those columns would connect two separate branches.

```python
import casioplot as cp

cp.clear_screen()
for col in range(128):
    x = -4 + 8 * col / 127
    if x == 0:
        continue
    y = 1 / x
    if -3 <= y <= 3:
        row = int((3 - y) * 63 / 6 + 0.5)
        cp.set_pixel(col, row)
cp.show_screen()
```

The program draws individual samples, leaving the clipped region empty. If extending it to draw connecting segments, discard the previous point whenever a value is clipped or two successive x coordinates have opposite signs.
