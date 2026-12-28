# 8. Function definitions and calls

[CASIO Python](python.en.md) » 8. Function definitions and calls　|　[previous](python-07-flow.en.md)　|　[next](python-09-errors.en.md)

```text
funcdef     ::= "def" name "(" [parameters] ")" ["->" expression] ":" suite
parameter   ::= name [":" expression] ["=" expression]
call        ::= primary "(" [arguments] ")"
lambda_expr ::= "lambda" [parameters_without_annotations] ":" expression
```

## 8.1. def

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

## 8.2. Calls and argument binding

```python
def scale(x, factor=2):
    return x * factor

pair = (4, 3)
print(scale(4), scale(factor=3, x=4), scale(*pair))
```

Output is `8 12 12`. At the call site `*pair` unpacks an iterable and `**mapping` supplies keyword arguments. Missing, repeated or excess arguments raise TypeError. Some firmware built-ins accept only positional arguments.

**Default objects**　`def f(items=[]):` shares a list between calls. For a fresh list use `items=None` and create the list inside the function under `if items is None:`.

## 8.3. return

`return [expression]`

End the current call and deliver a value to the caller. Bare return and falling off the end both return None. Comma-separated results form a tuple. A function containing yield follows [generator rules](python-04-scope.en.md).

```python
def split(n):
    return n // 60, n % 60

minutes, seconds = split(125)
print(minutes, seconds)  # 2 5
```

## 8.4. lambda

`lambda parameters: expression`

Return an anonymous function. The body is one expression evaluated on each call. `lambda x: x*x` creates a one-parameter function returning the square of x.

## 8.5. Default values and variable argument lists

Default expressions are evaluated when the definition is executed. A mutable default is shared between calls. `*args` collects excess positional arguments into a tuple. `**kwargs` collects the remaining named arguments into a dictionary. Parameters following a lone `*` require a keyword. The newer `/` parameter separator is rejected.

```python
def add_item(item, *, items=None):
    if items is None:
        items = []
    items.append(item)
    return items

print(add_item(4))  # [4]
```

## 8.6. Generator functions

```text
yield_expr ::= "yield" [expression_list | "from" expression]
```

Calling a function that contains `yield` returns a generator iterator. The body starts when the first item is requested. Each `yield` retains local bindings and a resumption point until the next request. Iteration ends when the generator returns or reaches its end.

```python
def down(n):
    while n:
        yield n
        n -= 1

g = down(3)
print(next(g), list(g))  # 3 [2, 1]
```

## 8.7. Decorators

Decorator expressions are evaluated at definition time. With `@f` on `g`, the function object is passed to `f` and its result bound to `g`. Multiple decorators apply from the one nearest the definition outwards. See [Annotations](python-16-types.en.md).

[CASIO Python](python.en.md) » 8. Function definitions and calls　|　[previous](python-07-flow.en.md)　|　[next](python-09-errors.en.md)
