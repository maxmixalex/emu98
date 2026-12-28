# 9. Exceptions and console I/O

```text
raise_stmt ::= "raise" [expression]
try_stmt   ::= "try" ":" suite (handler+ ["else" ":" suite] ["finally" ":" suite]
             | "finally" ":" suite)
handler    ::= "except" [expression ["as" name]] ":" suite
```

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
| NameError, ImportError | Case, binding order and [module locations](python-10-modules.en.md) |
| TypeError, ValueError | Argument count, types, input format and range |
| IndexError, KeyError | Index bounds and key presence |
| MemoryError | Container sizes, recursion depth and module count |

## Propagation

Handlers are tried in order. A matching class also catches its subclasses. An unhandled exception unwinds the current call. A bare `raise` in a handler re-raises the active exception. The `else` suite runs on normal completion of the protected suite. `finally` runs when control leaves the statement.

[Table of contents](python.en.md)　[‹ Function definitions and calls](python-08-functions.en.md)　[The import system ›](python-10-modules.en.md)
