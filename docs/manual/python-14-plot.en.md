# casioplot — Pixel graphics

[CASIO Python](python.en.md) » casioplot — Pixel graphics　|　[previous](python-13-random.en.md)　|　[next](python-15-graph.en.md)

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

The drawing area on the monochrome models is 128 × 64 pixels. Integer coordinates run from `(0, 0)` at the top left to `(127, 63)` at the bottom right. The x-axis points right and the y-axis points down.

A color is a tuple or list of three integers in the range 0 through 255, in red, green, blue order. The result is white when all three components reach at least 248, 252 and 248 respectively, and black otherwise. The default is black.

## Drawing functions

`casioplot.clear_screen()`

Fill the buffer with white. Return `None`.

`casioplot.set_pixel(x, y[, color])`

Write color at (x, y). Ignore coordinates outside the drawing area. Return `None`.

`casioplot.get_pixel(x, y)`

Return the current RGB tuple, `(0, 0, 0)` for black or `(255, 255, 255)` for white. Out-of-bounds coordinates return `None`. The buffer need not have been displayed.

`casioplot.draw_string(x, y, text[, color[, size]])`

Draw printable ASCII text at the given position. The size is `"medium"` (default) or `"large"`. Text outside the drawing area is clipped.

`casioplot.show_screen()`

Display the buffer. Multiple writes can be displayed together with a single call.

```python
import casioplot as cp

cp.clear_screen()
cp.draw_string(2, 4, "Area", (0, 0, 0), "large")
cp.show_screen()
```

**See also** On Graph 35+E II, [turtle](python-15-graph.en.md) and [matplotlib.pyplot](python-15-pyplot.en.md) supply additional graphics operations.

[CASIO Python](python.en.md) » casioplot — Pixel graphics　|　[previous](python-13-random.en.md)　|　[next](python-15-graph.en.md)
