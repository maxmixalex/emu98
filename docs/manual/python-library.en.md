# The Python Standard Library

This library reference manual describes the standard library distributed with Python. It also describes some of the optional components that are commonly included in Python distributions.

Elsewhere, [The Python Language Reference](python-language.en.md) describes the exact syntax and semantics of the Python language, and [The Python Built-in Objects Reference](python-builtins.en.md) describes the built-in functions.

Python’s standard library is extensive, offering a wide range of facilities. The library contains built-in modules (written in C) that provide access to system functionality, as well as modules written in Python that provide standardized solutions for many problems that occur in everyday programming. Some of these modules are explicitly designed to encourage and enhance the portability of Python programs by abstracting away platform-specifics into platform-neutral APIs.

MicroPython on the calculator provides a subset of the CPython standard library. The following chapters document the functions and constants available on the calculator, together with its graphics modules. Availability of [`turtle`](python-15-graph.en.md) and [`matplotlib.pyplot`](python-15-pyplot.en.md) depends on the model. See [Available modules](python-versions.en.md#section-1).

- [Numeric and Mathematical Modules](python-numeric.en.md)
  - [math - Mathematical functions](python-13-math.en.md)
  - [random - Generate pseudo-random numbers](python-13-random.en.md)

- [Graphics and display](python-graphics.en.md)
  - [casioplot - Pixel graphics](python-14-plot.en.md)
  - [turtle - Turtle graphics](python-15-graph.en.md)
  - [matplotlib.pyplot - Plotting data](python-15-pyplot.en.md)
