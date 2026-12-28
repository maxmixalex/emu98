# Built-in functions

Built-ins are available without import. A local binding takes precedence over a built-in of the same name. Optional arguments can vary by firmware.

## int

`int(x) → int`　`int(text, base) → int`

Truncate floats towards zero. Parse text in the specified base, defaulting to decimal. `int(-2.9)` gives −2 and `int("1f", 16)` gives 31. Malformed input raises ValueError.

| Call | Result |
| --- | --- |
| `float("1e-3")` | A floating-point approximation to 0.001 |
| `str(12)` | The string `"12"` for use as text |
| `bool(x)` | True or False according to truth testing |
| `ord("A")`　`chr(65)` | Code 65 and its character A |
| `type(x)` | Runtime type of the object |

## range

`range(stop)`　`range(start, stop[, step])`

Return an iterable integer range. Defaults are start 0 and step 1. The stop value is excluded. A negative step produces only values above stop. Zero step raises ValueError. Iterate directly to avoid allocating a full list.

```python
print(list(range(5, 0, -2)))  # [5, 3, 1]
print(list(range(5, 0)))      # []
```

## Reductions and iteration

| Call | Result and boundaries |
| --- | --- |
| `len(s)` | Item count. An unsized iterator has no length. |
| `sum(seq)` | Numeric total, zero on empty input |
| `min(seq)`　`max(seq)` | Least or greatest item. Empty input without a default raises ValueError. |
| `all(seq)`　`any(seq)` | Every item or at least one item is true. On empty input the results are True and False. |
| `enumerate(seq)` | Yield index and item pairs starting at zero |
| `zip(a,b)` | Yield pairs until the shortest input is exhausted |
| `iter(seq)`　`next(it)` | Create an iterator or fetch one item. Exhaustion raises StopIteration. |

```python
total = 0
for weight, score in zip([1, 2], [4, 7]):
    total += weight * score
print(total)  # 18
```

[Language reference](python.en.md)
