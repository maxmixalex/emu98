# matplotlib.pyplot — Plots and charts

[CASIO Python](python.en.md) » matplotlib.pyplot — Plots and charts　|　[previous](python-15-graph.en.md)　|　[next](python-16-types.en.md)

**Availability.** Graph 35+E II, OS 3.50 and 3.71. Import with `from matplotlib import pyplot as plt`. The entries below describe the calculator interface.

**Memory use.** Importing the plotting module allocates memory. Running many examples in one program can leave too little memory to import the module or draw a plot, raising `MemoryError`. The example below runs as a separate file.

```python
from matplotlib import pyplot as plt
x = [0, 1, 2, 3]
plt.plot(x, [n * n for n in x])
plt.grid(True)
plt.show()
```

## Data series

`matplotlib.pyplot.plot(x, y)`

Connect points in input order. Supply equal numbers of x and y coordinates.

`matplotlib.pyplot.scatter(x, y)`

Plot individual points without connecting neighbors.

`matplotlib.pyplot.bar(x, height[, width])`

Draw bars at x with given heights and optional width.

`matplotlib.pyplot.hist(values[, bins])`

Group observations into intervals and draw a histogram. bins specifies the number of intervals.

`matplotlib.pyplot.boxplot(values)`

Summarize the sample distribution with a box plot.

## Axes, annotations and display

`matplotlib.pyplot.axis(limits)`

Supply visible bounds in the order `[xmin, xmax, ymin, ymax]`.

`matplotlib.pyplot.grid(visible)`

Control grid visibility.

`matplotlib.pyplot.text(x, y, text)`

Add a label at the given data coordinates.

`matplotlib.pyplot.arrow(x, y, dx, dy)`

Draw an arrow from (x, y). The last two arguments give horizontal and vertical displacement.

`matplotlib.pyplot.show()`

Display the current figure.

[CASIO Python](python.en.md) » matplotlib.pyplot — Plots and charts　|　[previous](python-15-graph.en.md)　|　[next](python-16-types.en.md)
