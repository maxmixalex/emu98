# Library reference

The interpreter has a number of functions and types built into it that are always available. Modules supply other objects. For example, `abs(x)` calls a built-in function. Calling `math.fabs(x)` requires `import math`. The former also accepts complex numbers and returns their magnitude. The latter takes a real number and returns a float.

<a id="section-1"></a>

## Reading a signature

Square brackets in `s.index(x[, start[, end]])` enclose optional parts. Valid calls include `s.index(3)`, `s.index(3, 2)` and `s.index(3, 2, 5)`. To specify the end of the search while retaining the default start, write `s.index(3, 0, 5)`. The object `s` receives the method call.

When several signatures are listed, choose one that matches the number and kinds of arguments. Some built-in parameter names only identify positions. For portability, use positional arguments unless keyword support is indicated.

A lone asterisk introduces keyword-only parameters such as `reverse` in `sorted(values, reverse=True)`. An asterisk before a parameter name collects positional arguments. For instance, given the signature `print(*objects, sep=" ", end="\n")`, the call `print(3, 7, sep=",")` supplies two integers for `objects` and a separator for `sep`. The output is `3,7` followed by a newline.

| Form | What it names | Example |
| --- | --- | --- |
| `len(obj)` | A built-in function | `len([4, 5])` gives 2 |
| `list.pop([i])` | A method of a list | `a.pop()` removes and returns the final item |
| `math.pi` | A module constant | `2 * math.pi` is one turn in radians |
| `ValueError` | An exception class | `int("3.5")` raises this exception |

Methods that modify a container in place generally return `None`. Some also remove and return an item, as `list.pop` does.

```python
a = [3, 1]
r = a.sort()
print(r, a)       # None [1, 3]
r = a.pop()
print(r, a)       # 3 [1]
```

The word `iterable` denotes an object that can supply an iterator, whereas `iterator` denotes an object ready for `next`. For example, a list is accepted by `sum` but cannot be passed directly to `next`. If the very same generator is passed to `sum` twice, there are no items left on the second call. See the [iteration protocol](python-03-collections.en.md#section-6).

<a id="section-2"></a>

## Built-in objects

- [Built-in functions](python-11-builtins.en.md) Conversion, iteration, aggregation, input and output.

- [Built-in types](python-12-methods.en.md) Truth testing, sequences, mappings, sets, strings and their methods.

- [Built-in constants](python-12-constants.en.md) Truth values, missing values, ellipsis and the debug constant.

- [Built-in exceptions](python-12-types-exceptions.en.md) Exception classes, causes and handler selection.

<a id="section-3"></a>

## Modules

- [Mathematics and random numbers](python-numeric.en.md) [math](python-13-math.en.md) and [random](python-13-random.en.md).

- [Graphics and display](python-graphics.en.md) [casioplot](python-14-plot.en.md), [turtle](python-15-graph.en.md) and [matplotlib.pyplot](python-15-pyplot.en.md).
