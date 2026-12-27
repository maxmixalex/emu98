# casioplot graphics

## Coordinates and color

These forms target the 128 × 64 monochrome GIII drawing area. Use `import casioplot as cp`. The origin is at the upper left. x increases to the right and y downwards.

| Parameter | Accepted values |
| --- | --- |
| x, y | Integers. x runs from 0 to 127, y from 0 to 63. |
| color | RGB tuple or list of three integers from 0 through 255. Default black. |
| text | String of displayable ASCII characters |
| size | `"medium"` (default) or `"large"` |

White requires red of at least 248, green of at least 252 and blue of at least 248. Other values give black. Prefer `(0, 0, 0)` or `(255, 255, 255)`.

## Drawing functions

Brackets here mark optional arguments. Draw into the buffer, then call show_screen to display the result.

| Call | Effect and result |
| --- | --- |
| `cp.clear_screen()` | Clear the buffer to white |
| `cp.set_pixel(x, y[, color])` | Set one pixel. Ignore out-of-range coordinates. |
| `cp.get_pixel(x, y)` | Return a black or white RGB tuple, or None outside the area |
| `cp.draw_string(x, y, text[, color[, size]])` | Draw at the given origin. Clip text at the edges. |
| `cp.show_screen()` | Display the graphics buffer |

```python
import casioplot as cp
cp.clear_screen()
for x in range(40):
    cp.set_pixel(x, x)
cp.draw_string(45, 10, "Line")
cp.show_screen()
```

This draws a diagonal from (0, 0) through (39, 39) with the word Line on its right.

[Contents](python.en.md)　[‹ Math and random numbers](python-10-math.en.md)　[Editing and type information ›](python-12-editor.en.md)
