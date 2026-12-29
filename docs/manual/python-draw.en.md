# 6. Displaying the results

[CASIO Python](python.en.md) » [The Python tutorial](python-tutorial.en.md) » 6. Displaying the results  |  [Previous](python-functions.en.md)  |  [Next](python-using.en.md)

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

## 6.2. Check the display range

Change 945 to 900. The second mark disappears because its row, 82, is below the screen. `set_pixel` ignores out-of-bounds writes. A scale of four milliseconds per row brings it back at row 57. See [coordinate transformations](python-transform.en.md).

## 6.3. Exercise

Use `draw_string` to label the number of samples. Add a fifth reading and recalculate horizontal spacing to keep every mark on screen.
