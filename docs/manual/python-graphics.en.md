# Graphics and display

[CASIO Python](python.en.md) » [Library reference](python-library.en.md) » Graphics and display  |  [Previous](python-13-random.en.md)  |  [Next](python-14-plot.en.md)

## Coordinates and state

| Interface | Drawing model | Example use |
| --- | --- | --- |
| `casioplot` | Pixel column, row and color | Raster images and exact pixel locations |
| `turtle` | Current position, heading and pen | Polygons and geometric constructions |
| `matplotlib.pyplot` | Data coordinates, axes and series | Lines, scatter plots and distributions |

Screen rows increase downwards. Mathematical coordinates usually increase upwards. Supply [converted coordinates](python-transform.en.md) to `casioplot` and the original data to `pyplot`.

## Graphics buffer

With `casioplot`, inspect the drawing using `get_pixel` before calling `show_screen`. Clear the buffer before redrawing to avoid leaving pixels from a previous image. Two further modules are available on the Graph 35+E II.

## Modules

- [Pixel graphics (casioplot)](python-14-plot.en.md)
  - [Coordinates and colors](python-14-plot.en.md#section-1)
  - [Drawing functions](python-14-plot.en.md#section-2)

- [Turtle graphics (turtle)](python-15-graph.en.md)
  - [Motion and heading](python-15-graph.en.md#section-1)
  - [Pen and appearance](python-15-graph.en.md#section-2)

- [Plotting data (matplotlib.pyplot)](python-15-pyplot.en.md)
  - [Data series](python-15-pyplot.en.md#section-1)
  - [Axes, annotations and display](python-15-pyplot.en.md#section-2)
