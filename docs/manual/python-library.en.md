# The Python Standard Library

The standard library provides mathematical functions, pseudorandom numbers and graphics. Use an `import` statement to make a module available by name. For example, `math.sin` takes an angle in radians, and `math.pi` is an approximation of π.

```pycon
>>> import math
>>> math.sin(math.pi / 2)
1.0
```

[Built-in objects](python-builtins.en.md) are available without an import. For optional arguments and return values see [Reading function signatures](python-builtins.en.md#section-1).

<a id="section-1"></a>

## Modules

- [Mathematics and random numbers](python-numeric.en.md) [math](python-13-math.en.md) and [random](python-13-random.en.md).

- [Graphics and display](python-graphics.en.md) [casioplot](python-14-plot.en.md), [turtle](python-15-graph.en.md) and [matplotlib.pyplot](python-15-pyplot.en.md).

The availability of `turtle` and `matplotlib.pyplot` depends on the model. See [Available modules](python-versions.en.md#section-1).
