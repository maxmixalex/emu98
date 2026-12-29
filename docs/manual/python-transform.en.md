# Mapping a function to pixels

[CASIO Python](python.en.md) » [Topic guides](python-howto.en.md) » Mapping a function to pixels  |  [Previous](python-sample.en.md)  |  [Next](python-memory.en.md)

## Endpoints and origin

Let `xmin` and `xmax` be the left and right bounds, and `ymax` and `ymin` the upper and lower bounds. Columns 0 through 127 give 128 samples with 127 intervals. Sample `xmin` at column 0 and `xmax` at column 127. Rows increase downwards, so row 0 corresponds to `ymax`.

```text
x   = xmin + column * (xmax - xmin) / 127
row = (ymax - y) * 63 / (ymax - ymin)
```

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

## Clipping and sampling

With a vertical range of `[-0.5, 0.5]`, the peaks should leave gaps. Clamping all values to the boundary would create artificial horizontal lines. For a discontinuous function, skip a point with a zero denominator. When joining successive samples, also end the previous segment there.

A sample per column may miss narrow features. Reduce the horizontal range, redraw and compare. Changing display magnification enlarges the existing pixels without adding samples.
