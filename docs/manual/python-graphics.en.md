# Graphics and display

<a id="section-1"></a>

## Coordinates and state

| Interface | Drawing model | Example use |
| --- | --- | --- |
| `casioplot` | Pixel column, row and color | Raster images and exact pixel locations |
| `turtle` | Current position, heading and pen | Polygons and geometric constructions |
| `matplotlib.pyplot` | Data coordinates, axes and series | Lines, scatter plots and distributions |

Screen rows increase downwards. Mathematical coordinates usually increase upwards. Supply [converted coordinates](python-transform.en.md) to `casioplot` and the original data to `pyplot`.

The point `(3, 4)` has a different meaning in each interface. In `casioplot` it selects the fourth column and fifth row of the drawing buffer. A turtle at the origin can reach it by moving three units to the right and four units up. A point on a set of axes needs the current viewing limits before its screen location can be determined.

| Quantity | `casioplot` | `turtle` | `matplotlib.pyplot` |
| --- | --- | --- | --- |
| Origin | Upper left pixel | Initial turtle position | Defined by axis bounds |
| Positive y | Down | Up | Up for increasing axis limits |
| Connecting points | Plot each required pixel | Move with the pen down | Add a line series with `plot` |

<a id="section-2"></a>

## Graphics buffer

With `casioplot`, inspect the drawing using `get_pixel` before calling `show_screen`. Clear the buffer before redrawing to avoid leaving pixels from a previous image. Two further modules are available on the Graph 35+E II.

Use the following test to separate a mapping error from a display error. The plus sign is centered at `(64, 32)`. Two strokes of length nine overlap at a single pixel, so the black region contains 17 pixels.

```python
import casioplot as cp

cp.clear_screen()
for d in range(-4, 5):
    cp.set_pixel(64 + d, 32)
    cp.set_pixel(64, 32 + d)
print(cp.get_pixel(64, 32))
print(cp.get_pixel(65, 33))
cp.show_screen()
```

The first query returns black and the second returns white. If both are black, check for an earlier drawing that was left in the buffer. If a query returns `None`, check the coordinate bounds. The same test can be made before the first display of a newly calculated image.

<a id="section-3"></a>

## Modules

- [Pixel graphics (casioplot)](python-14-plot.en.md)
  - [Coordinates and colors](python-14-plot.en.md#section-1)
  - [Drawing functions](python-14-plot.en.md#section-2)
  - [Drawing and checking a clipped rectangle](python-14-plot.en.md#section-3)
  - [Common questions](python-14-plot.en.md#section-4)

- [Turtle graphics (turtle)](python-15-graph.en.md)
  - [Motion and heading](python-15-graph.en.md#section-1)
  - [Pen and appearance](python-15-graph.en.md#section-2)
  - [Drawing separate paths](python-15-graph.en.md#section-3)

- [Plotting data (matplotlib.pyplot)](python-15-pyplot.en.md)
  - [Data series](python-15-pyplot.en.md#section-1)
  - [Axes, annotations and display](python-15-pyplot.en.md#section-2)
