# Input and exceptions

## Console operations

| Call | Result |
| --- | --- |
| `print(a, b)` | Print with a space between items and a final newline |
| `input("n? ")` | Wait for a line and return a string |
| `int(s)` or `float(s)` | Parse an integer or floating-point number |
| `str(x)` | Convert a value to text |

## try statement

Put fallible operations in try. The first matching except handles an error. The optional else runs on success. finally runs when leaving the protected block. Use `raise ValueError("range")` to signal an error explicitly.

```python
try:
    n = int(input("n? "))
    print(10 / n)
except ValueError:
    print("Integer required")
except ZeroDivisionError:
    print("Zero")
```

## Common exceptions

| Exception | Check first |
| --- | --- |
| SyntaxError, IndentationError | Colons, indentation, brackets and firmware syntax |
| NameError, ImportError | Case, binding order and [module locations](python-08-modules.en.md) |
| TypeError, ValueError | Argument count, types, input format and range |
| IndexError, KeyError | Index bounds and key presence |
| MemoryError | Container sizes, recursion depth and module count |

[Contents](python.en.md)　[‹ Modules and dependencies](python-08-modules.en.md)　[Math and random numbers ›](python-10-math.en.md)
