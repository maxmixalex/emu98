# Library reference

[CASIO Python](python.en.md) » Library reference  |  [Previous](python-18-debug.en.md)  |  [Next](python-11-builtins.en.md)

Built-in functions, types and exceptions are available by name. Import a module to use its functions and constants. This reference groups operations by purpose. To look up a module by name, use the [module index](python-modules.en.md).

## Reading a signature

In `range(start, stop[, step])` the first two arguments are required and the third is optional. The calls `range(2, 8)` and `range(2, 8, 1)` are equivalent. Omit the brackets when calling the function. The method `list.append(x)` is normally called on an instance as `values.append(x)`.

When several signatures are listed, choose one that matches the number and kinds of arguments. Some built-in parameter names only identify positions. For portability, use positional arguments unless keyword support is indicated.

## Built-in objects

- [Built-in functions](python-11-builtins.en.md)
  - Conversion, iteration, aggregation, input and output.
- [Built-in types](python-12-methods.en.md)
  - Truth testing, sequences, mappings, sets, strings and their methods.
- [Built-in exceptions](python-12-types-exceptions.en.md)
  - Exception classes, causes and handler selection.

## Standard library and calculator extensions

- [Mathematics and random numbers](python-numeric.en.md)
  - [math](python-13-math.en.md) and [random](python-13-random.en.md).
- [Graphics and display](python-graphics.en.md)
  - [casioplot](python-14-plot.en.md), plus [turtle](python-15-graph.en.md) and [matplotlib.pyplot](python-15-pyplot.en.md) on the Graph 35+E II.
