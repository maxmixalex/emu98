# 8. Function definitions and calls

```text
funcdef     ::= "def" name "(" [parameters] ")" ["->" expression] ":" suite
parameter   ::= name [":" expression] ["=" expression]
call        ::= primary "(" [arguments] ")"
lambda_expr ::= "lambda" [parameters_without_annotations] ":" expression
```

## def

```text
def name(parameters):
    suite
```

Executing def creates a function and binds it to name. Defaults are evaluated now. The body runs on a call. Nested functions can retain [enclosing bindings](python-04-scope.en.md).

| Parameter | Binding |
| --- | --- |
| `x` | One positional or matching keyword argument is required |
| `n=2` | Use the saved default when omitted |
| `*args` | Pack remaining positional arguments into a tuple |
| `**kw` | Pack remaining keywords into a dictionary |

## Calls and argument binding

```python
def scale(x, factor=2):
    return x * factor

pair = (4, 3)
print(scale(4), scale(factor=3, x=4), scale(*pair))
```

Output is `8 12 12`. At the call site `*pair` unpacks an iterable and `**mapping` supplies keyword arguments. Missing, repeated or excess arguments raise TypeError. Some firmware built-ins accept only positional arguments.

**Default objects**　`def f(items=[]):` shares a list between calls. For a fresh list use `items=None` and create the list inside the function under `if items is None:`.

## return

`return [expression]`

End the current call and deliver a value to the caller. Bare return and falling off the end both return None. Comma-separated results form a tuple. A function containing yield follows [generator rules](python-04-scope.en.md).

```python
def split(n):
    return n // 60, n % 60

minutes, seconds = split(125)
print(minutes, seconds)  # 2 5
```

## lambda

`lambda parameters: expression`

Return an anonymous function. The body is one expression evaluated on each call. `lambda x: x*x` creates a one-parameter function returning the square of x.

## Default values and variable argument lists

Default expressions are evaluated when the definition is executed. A mutable default is shared between calls. `*args` collects excess positional arguments into a tuple. `**kwargs` collects the remaining named arguments into a dictionary. Parameters following a lone `*` require a keyword. The newer `/` parameter separator is rejected.

```python
def add_item(item, *, items=None):
    if items is None:
        items = []
    items.append(item)
    return items

print(add_item(4))  # [4]
```

[Table of contents](python.en.md)　[‹ Compound statements](python-07-flow.en.md)　[Exceptions and console I/O ›](python-09-errors.en.md)
