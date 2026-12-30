# Plotting data (matplotlib.pyplot)

**Availability** Graph 35+E II, OS 3.50 and 3.71. Import with `from matplotlib import pyplot as plt`. The module collects data series and annotations for a figure. Set the viewing limits and grid, then call `show` to display it. Coordinates are expressed in data units.

```python
from matplotlib import pyplot as plt

x = [0, 1, 2, 3]
y = [n * n for n in x]
plt.plot(x, y)
plt.axis([-1, 4, -1, 10])
plt.grid(True)
plt.show()
```

The four points are `(0, 0)`, `(1, 1)`, `(2, 4)` and `(3, 9)`. The space between the extreme values and the limits keeps the endpoints visible. Run each complete example as a separate script. The imported plotting code, series and intermediate lists share the interpreter heap. Retaining several figures' worth of data can cause `MemoryError` during import or drawing.

| Category | Entries |
| --- | --- |
| Data series | [plot](python-15-pyplot.en.md#api-matplotlib.pyplot.plot) · [scatter](python-15-pyplot.en.md#api-matplotlib.pyplot.scatter) · [bar](python-15-pyplot.en.md#api-matplotlib.pyplot.bar) · [hist](python-15-pyplot.en.md#api-matplotlib.pyplot.hist) · [boxplot](python-15-pyplot.en.md#api-matplotlib.pyplot.boxplot) |
| Axes, annotations and display | [axis](python-15-pyplot.en.md#api-matplotlib.pyplot.axis) · [grid](python-15-pyplot.en.md#api-matplotlib.pyplot.grid) · [text](python-15-pyplot.en.md#api-matplotlib.pyplot.text) · [arrow](python-15-pyplot.en.md#api-matplotlib.pyplot.arrow) · [show](python-15-pyplot.en.md#api-matplotlib.pyplot.show) |

<a id="section-1"></a>

## Data series

<a id="api-matplotlib.pyplot.plot"></a>

`matplotlib.pyplot.plot(y[, fmt])`

Add a series using the indices of `y` as horizontal coordinates. `plot([3, 4])` uses the points `(0, 3)` and `(1, 4)`. An optional format string may follow, as in `plot([3, 4], "o")`. Return `None`.

`matplotlib.pyplot.plot(x, y[, fmt])`

Connect points in input order and return `None`. With only `y`, the x coordinates start at zero and increase by one. With separate coordinate lists their lengths must agree. A length mismatch raises `ValueError`. A format string such as `"o"` requests point markers. A single coordinate pair can also be given as two numbers.

Sorting x alone would change the pairing. To draw a function from unordered pairs, sort complete pairs by their first component and only then build the coordinate lists. For a path traced in time, keep the original order even when x decreases.

The format string `fmt` accepts `"-"` for lines and `"o"`, `"+"` or `"."` for different markers on OS 3.50. A color letter may precede the marker, as in `"ro"`. Distinguish series on the monochrome display by marker shape. The format `"x"` raises `ValueError` on this version.

<a id="api-matplotlib.pyplot.scatter"></a>

`matplotlib.pyplot.scatter(x, y)`

Mark individual points and return `None`. Neighbors are not connected. Use equally long coordinate lists. Different lengths raise `ValueError`. Scatter plots preserve repeated x coordinates, allowing distinct observations at the same input value.

<a id="api-matplotlib.pyplot.bar"></a>

`matplotlib.pyplot.bar(x, height[, width])`

Draw bars at the given x coordinates. Each entry of `height` supplies one height. The two lists must have equal length or the call raises `ValueError`. The optional width is measured on the x axis and defaults to 0.8. Return `None`. This operation expects heights already computed by the caller.

```python
from matplotlib import pyplot as plt

values = [2, 1, 2, 3, 2, 1]
faces = [1, 2, 3]
heights = [values.count(k) for k in faces]
plt.bar(faces, heights, 0.6)
plt.show()
```

The bars have heights 2, 3 and 1. To include a category with zero observations, add its value to `faces` before computing `heights`.

<a id="api-matplotlib.pyplot.hist"></a>

`matplotlib.pyplot.hist(values[, bins])`

Group a nonempty sample into bins and add a histogram. Return a pair `(counts, edges)`. Each count gives the number of observations between two successive edges. The edge list has one more entry than the count list. On OS 3.50 the default number of bins is 10. Supply a positive integer for equal-width bins or a list of increasing edges for explicit boundaries.

```python
from matplotlib import pyplot as plt

counts, edges = plt.hist([1, 2, 2, 3], 2)
print(counts)
print(edges)
plt.show()
```

The counts are `[1, 3]` and the edges are `[1, 2, 3]`. The first bin covers `1 <= x < 2`. The second includes 2 and also the final right edge 3. Calling `hist` with the same observations and edges `[1, 2, 4]` gives the same counts with a wider second bin. On OS 3.50 zero bins raise `ValueError` and an empty sample raises `IndexError`.

<a id="api-matplotlib.pyplot.boxplot"></a>

`matplotlib.pyplot.boxplot(values)`

Add a box plot summarizing the position and spread of a sample. Supply the observations themselves. The box represents the middle part of their distribution and the line within it identifies the median. Return `None`. An empty list raises `IndexError` on OS 3.50. For paired observations that must retain their x coordinates, use `scatter`.

<a id="section-2"></a>

## Axes, annotations and display

<a id="api-matplotlib.pyplot.axis"></a>

`matplotlib.pyplot.axis()`

Return the current axis limits as a list `[xmin, xmax, ymin, ymax]`. To compare several data series in the same calculation, save these values and later set the same window explicitly.

The initial limits are `[0, 1, 0, 1]`. Calling `axis()` after `axis([0, 10, 0, 10])` returns `[0, 10, 0, 10]`.

`matplotlib.pyplot.axis(limits)`

Set the window with four numbers, lower endpoint first for each axis. Return the four limits actually used. The module expands a zero-width interval. On OS 3.50, for example, `axis([0, 0, 1, 2])` returns `[-0.05, 0.05, 1, 2]`.

`matplotlib.pyplot.axis(mode)`

Use `"on"` and `"off"` to control axis visibility. Both return `None`. Use `"auto"` to calculate limits from the series and return the resulting list. Set the same explicit limits on separate plots when comparing experiments. Automatic scaling can make different amplitudes occupy similar heights.

With horizontal limits `[0, 100]` and vertical limits `[0, 1]` the point `(50, 0.5)` lies at the center of the plotting area. Changing the horizontal limits to `[40, 60]` keeps it centered but spreads points one horizontal unit apart over five times the former distance. Labels use these same data coordinates.

<a id="api-matplotlib.pyplot.grid"></a>

`matplotlib.pyplot.grid(visible)`

Set grid visibility and return `None`. Pass `True` to draw a grid or `False` to remove it. The grid affects presentation and leaves the coordinates unchanged.

<a id="api-matplotlib.pyplot.text"></a>

`matplotlib.pyplot.text(x, y, text)`

Add a string at the data coordinates `(x, y)` and return `None`. Make space for labels near the edges by extending the axis limits. Use `str` or a format field to prepare a numeric label.

<a id="api-matplotlib.pyplot.arrow"></a>

`matplotlib.pyplot.arrow(x, y, dx, dy)`

Draw an arrow starting at `(x, y)` and ending at `(x + dx, y + dy)`. Return `None`. Given an endpoint `(u, v)`, pass the differences `u - x` and `v - y` as the last two arguments.

For an arrow pointing to an observation, place the label above and to the left of the point and draw from near the label to the observation. A downward displacement gives a negative `dy`. Equal `dx` and `dy` can span different numbers of pixels when the two axes have different scales.

<a id="api-matplotlib.pyplot.show"></a>

`matplotlib.pyplot.show()`

Display the accumulated figure. Call this after registering the series and annotations. Here a reference line and observations use the same axes. The arrow points from `(1, 4)` to `(2, 3)`.

```python
from matplotlib import pyplot as plt

plt.plot([0, 4], [0, 4])
plt.scatter([1, 2, 3], [1, 3, 3])
plt.axis([0, 5, 0, 5])
plt.text(0, 4, "A")
plt.arrow(1, 4, 1, -1)
plt.show()
```
