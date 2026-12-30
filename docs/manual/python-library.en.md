# Library reference

Built-in functions, types and exceptions are available by name. Import a module to use its functions and constants. This reference groups operations by purpose. To look up a module by name, use the [module index](python-modules.en.md).

<a id="section-1"></a>

## Reading a signature

In `range(start, stop[, step])` the first two arguments are required and the third is optional. The calls `range(2, 8)` and `range(2, 8, 1)` are equivalent. Omit the brackets when calling the function. The method `list.append(x)` is normally called on an instance as `values.append(x)`.

When several signatures are listed, choose one that matches the number and kinds of arguments. Some built-in parameter names only identify positions. For portability, use positional arguments unless keyword support is indicated.

A bare star separates positional parameters from keyword-only parameters. For `sorted(values, reverse=True)` the first argument selects the input and `reverse` selects the direction. A star attached to a name collects multiple arguments. For example, `print(3, 7, sep=",")` passes two objects and one keyword argument. The result written to the screen is `3,7`.

| Form | What it names | Example |
| --- | --- | --- |
| `len(obj)` | A built-in function | `len([4, 5])` gives 2 |
| `list.pop([i])` | A method of a list | `a.pop()` removes and returns the final item |
| `math.pi` | A module constant | `2 * math.pi` is one turn in radians |
| `ValueError` | An exception class | `int("3.5")` raises this exception |

When a method changes a container in place, its return value can differ from the resulting contents. The following calls illustrate the distinction. The name `a` still designates the same list after each operation.

```python
a = [3, 1]
r = a.sort()
print(r, a)       # None [1, 3]
r = a.pop()
print(r, a)       # 3 [1]
```

Square brackets in a signature enclose an optional part. For example, the signature `s.index(x[, start[, end]])` admits calls of the forms `s.index(3)`, `s.index(3, 2)` and `s.index(3, 2, 5)`. To specify the end of the search while retaining the default start, supply `0` in the middle position. The object `s` receives the method call and need not be passed again.

The word `iterable` denotes an object that can supply an iterator, whereas `iterator` denotes an object ready for `next`. For example, a list is accepted by `sum` but cannot be passed directly to `next`. If the very same generator is passed to `sum` twice, there are no items left on the second call. See the [iteration protocol](python-03-collections.en.md#section-6).

<a id="section-2"></a>

## Built-in objects

- [Built-in functions](python-11-builtins.en.md)
  - Conversion, iteration, aggregation, input and output.
- [Built-in types](python-12-methods.en.md)
  - Truth testing, sequences, mappings, sets, strings and their methods.
- [Built-in constants](python-12-constants.en.md)
  - Truth values, missing values, ellipsis and the debug constant.
- [Built-in exceptions](python-12-types-exceptions.en.md)
  - Exception classes, causes and handler selection.

<a id="section-3"></a>

## Standard library and calculator extensions

- [Mathematics and random numbers](python-numeric.en.md)
  - [math](python-13-math.en.md) and [random](python-13-random.en.md).
- [Graphics and display](python-graphics.en.md)
  - [casioplot](python-14-plot.en.md), plus [turtle](python-15-graph.en.md) and [matplotlib.pyplot](python-15-pyplot.en.md) on the Graph 35+E II.
