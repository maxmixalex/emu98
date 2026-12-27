# Functions and calls

## def and return

`def name(params):` binds a function. Positional arguments fill parameters in order. Keyword arguments match by name. Assign each parameter once. Missing required arguments or unexpected keywords raise TypeError.

```python
def power(x, n=2):
    return x ** n

print(power(5), power(2, n=3))  # 25 8
```

return ends a call with one value. Comma-separated results form a tuple. A bare return or reaching the end of the body returns None.

## Parameter forms

| Form | Meaning |
| --- | --- |
| `x` | Required ordinary parameter |
| `n=2` | Default when omitted. Place after required ordinary parameters. |
| `*args` | Collect extra positional arguments into a tuple |
| `**kw` | Collect extra keyword arguments into a dictionary |

Defaults are evaluated once at definition time. Use None and allocate inside the body for a fresh list on every call. Some firmware built-ins accept positional arguments only.

## lambda

`lambda x: x*x` creates a function with a single expression. Functions can be arguments or results. See [closures](python-07-scope.en.md).

[Contents](python.en.md)　[‹ Branches and loops](python-05-flow.en.md)　[Scope and objects ›](python-07-scope.en.md)
