# 6. Displaying the results

<a id="section-1"></a>

## 6.1. Choose a scale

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

<a id="section-2"></a>

## 6.2. Check the display range

Change 945 to 900. The second mark disappears because its row, 82, is below the screen. `set_pixel` ignores out-of-bounds writes. A scale of four milliseconds per row brings it back at row 57. See [coordinate transformations](python-transform.en.md).

The center of a three-pixel mark must lie in columns 1 through 126. At column 0 the left pixel is clipped even when the center is visible. Reserve a separate band for the label. The following layout uses rows 16 through 63 for data, with row 40 as the reference. At four milliseconds per row, the offset must be between −23 and 24 inclusive.

<a id="section-3"></a>

## 6.3. Exercise

Use `draw_string` to label the number of samples. Add a fifth reading and recalculate horizontal spacing to keep every mark on screen.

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
    y = 40 - (values[i] - 1000) // 4
    if 16 <= y < 64:
        for dx in [-1, 0, 1]:
            cp.set_pixel(x + dx, y)
cp.show_screen()
```

The five centers lie in columns 1, 32, 63, 94 and 126. The reading 900 maps to row 65, so this graph contains four marks and the label `n=5`. The label counts observations, including those outside the plotting window. Set the scale to five milliseconds per row to see all five.

The first and last centers span 125 pixels split into `n - 1` gaps. Multiplying before integer division distributes the rounding error across those gaps. One observation has no gaps and goes in the middle. An empty list leaves the label alone.
