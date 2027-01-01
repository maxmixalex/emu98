# Graphics and display

The three modules work in pixel, turtle and data coordinates, respectively. A square with side length 16 need not look the same in all three. A pixel drawing spans 16 pixel intervals per side. The turtle advances 16 units. In a data plot the length of one unit depends on the current axis scale.

- [casioplot - Pixel graphics](python-14-plot.en.md)
  - [Coordinates and colors](python-14-plot.en.md#section-1)
  - [Drawing functions](python-14-plot.en.md#section-2)
  - [Example - Visible area of a rectangle](python-14-plot.en.md#section-3)
  - [Common questions](python-14-plot.en.md#section-4)
- [turtle - Turtle graphics](python-15-graph.en.md)
  - [Tutorial](python-15-graph.en.md#section-1)
  - [Motion and heading](python-15-graph.en.md#section-2)
  - [Pen and appearance](python-15-graph.en.md#section-3)
  - [Example - Drawing separate paths](python-15-graph.en.md#section-4)
- [matplotlib.pyplot - Plotting data](python-15-pyplot.en.md)
  - [Data series](python-15-pyplot.en.md#section-1)
  - [Axes, annotations and display](python-15-pyplot.en.md#section-2)

<a id="section-1"></a>

## Coordinates and state

| Interface | Drawing model | Example use |
| --- | --- | --- |
| [`casioplot`](python-14-plot.en.md) | Pixel column, row and color | Raster images and exact pixel locations |
| [`turtle`](python-15-graph.en.md) | Current position, heading and pen | Polygons and geometric constructions |
| [`matplotlib.pyplot`](python-15-pyplot.en.md) | Data coordinates, axes and series | Lines, scatter plots and distributions |

Screen rows increase downwards. Mathematical coordinates usually increase upwards. Supply [converted coordinates](python-transform.en.md) to [`casioplot`](python-14-plot.en.md) and the original data to `pyplot`.

The point `(3, 4)` has a different meaning in each interface. In [`casioplot`](python-14-plot.en.md) it selects the fourth column and fifth row of the drawing buffer. A turtle at the origin can reach it by moving three units to the right and four units up. A point on a set of axes needs the current viewing limits before its screen location can be determined.

| Quantity | [`casioplot`](python-14-plot.en.md) | [`turtle`](python-15-graph.en.md) | [`matplotlib.pyplot`](python-15-pyplot.en.md) |
| --- | --- | --- | --- |
| Origin | Upper left pixel | Initial turtle position | Defined by axis bounds |
| Positive y | Down | Up | Up for increasing axis limits |
| Connecting points | Plot each required pixel | Move with the pen down | Add a line series with `plot` |

<a id="section-2"></a>

## Graphics buffer

[`casioplot`](python-14-plot.en.md) keeps the drawing in memory. Use `get_pixel` to read pixels from the drawing buffer before displaying it with `show_screen`. Call `clear_screen` to erase the previous drawing. See [module availability](python-versions.en.md) for [`turtle`](python-15-graph.en.md) and [`matplotlib.pyplot`](python-15-pyplot.en.md).

Consider a cross centered at `(64, 32)`. Each stroke covers nine pixels. The intersection belongs to both strokes, so the black region contains 17 pixels.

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

The intersection `(64, 32)` reads back as black. The position `(65, 33)` is diagonally adjacent and belongs to neither stroke, so it reads as white. Coordinates outside the buffer give `None`. The distinction matters when scanning a line for a black point. A white pixel allows the search to continue. Once past the right edge, continuing to the right cannot reach a visible point.
