# 8.7. Function definitions and calls

```text
funcdef     ::= "def" name "(" [parameters] ")" ["->" expression] ":" suite
parameter   ::= name [":" expression] ["=" expression]
call        ::= primary "(" [arguments] ")"
lambda_expr ::= "lambda" [parameters_without_annotations] ":" expression
```

<a id="section-1"></a>

## 8.7.1. def

```text
def name(parameters):
    suite
```

A function definition is an executable statement. Its execution binds the function name in the current local namespace to a function object. The object holds a reference to the current global namespace for use when called. Nested functions can also retain [enclosing bindings](python-04-scope.en.md).

Default argument values are evaluated when the definition executes. The function body executes only when the function is called.

| Parameter | Binding |
| --- | --- |
| `x` | One positional or matching keyword argument is required |
| `n=2` | Use the saved default when omitted |
| `*args` | Pack remaining positional arguments into a tuple |
| `**kw` | Pack remaining keywords into a dictionary |

A function name can occur on the right side of an assignment. `f = square` saves the function object. `f = square(3)` saves the result of one call. In the first case, rebinding `square` later leaves `f` referring to the original function.

```python
def square(x):
    return x * x

f = square
square = 3
print(f(square))  # 9
```

Replacing `f(square)` with `square(3)` raises [`TypeError`](python-12-types-exceptions.en.md#api-TypeError) because `square` now holds an integer. If a built-in call fails in this way, check for assignments to names such as [`sum`](python-11-builtins.en.md#api-sum) or [`list`](python-11-builtins.en.md#api-list).

<a id="section-2"></a>

## 8.7.2. Calls and argument binding

```python
def scale(x, factor=2):
    return x * factor

pair = (4, 3)
print(scale(4), scale(factor=3, x=4), scale(*pair))
```

The output is `8 12 12`. The form `*pair` unpacks an iterable and `**mapping` supplies keyword arguments by key. Missing required arguments, multiple values for one parameter or excess arguments raise [`TypeError`](python-12-types-exceptions.en.md#api-TypeError). Some built-in functions accept only positional arguments.

Argument expressions are evaluated before the call. Positional arguments fill parameter slots in order. Keywords identify parameters by name. An optional parameter left unbound takes its default. The following calls use the definition of `scale` above.

| Call | Binding |
| --- | --- |
| `scale(4, factor=5)` | `x` is 4 and `factor` is 5. The result is 20. |
| `scale(factor=5)` | The required `x` is missing. |
| `scale(4, x=5)` | Both the positional argument and the keyword supply `x`. |
| `scale(4, n=5)` | There is no parameter named `n` and no `**kw` to collect it. |

The last three calls fail before the body starts. A handler for such a `TypeError` must therefore enclose the call in the caller.

**Mutation**　Passing a list does not copy it. Assigning to a parameter changes a local binding. Assigning to a list element changes the object supplied by the caller.

```python
def adjust(a):
    a[0] += 1
    a = [0]
    return a

values = [3, 7]
other = adjust(values)
print(values, other)  # [4, 7] [0]
```

**Keyword-only parameters**　A bare star takes no argument. It marks the ordinary parameters to its right as keyword-only. A default still permits omission. For a parameter with no default, the caller must supply the corresponding keyword.

```python
def calibrate(x, *, scale, offset=0):
    return scale * x + offset

options = {"scale": 2, "offset": 1}
print(calibrate(3, scale=2))  # 6
print(calibrate(3, **options))  # 7
```

`calibrate(3, 2)` passes 2 positionally. It cannot bind `scale` and raises `TypeError`. `calibrate(3, scale=2, **options)` supplies two values for `scale` and also fails at call time.

The positional-only marker `/` is unavailable in parameter lists. An argument list accepts at most one `*expr` and one `**expr`. Both `f(*a, *b)` and `f(**a, **b)` raise [`SyntaxError`](python-12-types-exceptions.en.md#api-SyntaxError). Combine sequences before unpacking them with a single `*`.

The argument expressions are evaluated before execution of the function body. If parameter binding subsequently fails, earlier evaluations and their side effects remain in effect. This call supplies the first positional argument for `x` and then supplies another value for `x` by keyword.

```python
seen = []
def mark(n):
    seen.append(n)
    return n

def point(x, y):
    seen.append("body")
    return x, y

try:
    point(mark(1), x=mark(2), y=mark(3))
except TypeError:
    print(seen)  # [1, 2, 3]
```

All three calls to `mark` finish and the suite of `point` never starts. Missing a required parameter and assigning multiple values to one parameter are both call-time `TypeError` cases. Giving two parameters the same name in a `def` is a `SyntaxError` in the definition itself.

<a id="section-3"></a>

## 8.7.3. return

`return [expression]`

End the current call and deliver a value to the caller. Bare return and falling off the end both return None. Comma-separated results form a tuple. A function containing yield follows [generator rules](python-08-functions.en.md#section-6).

```python
def split(n):
    return n // 60, n % 60

minutes, seconds = split(125)
print(minutes, seconds)  # 2 5
```

[`print`](python-11-builtins.en.md#api-print) writes to the screen. Use [`return`](python-06-statements.en.md#section-6) to supply a result to a subsequent calculation. If the body above only calls `print(n // 60, n % 60)`, the two numbers still appear, but the caller cannot unpack [`None`](python-12-constants.en.md#api-None) into two variables.

<a id="section-4"></a>

## 8.7.4. lambda

`lambda parameters: expression`

Return an anonymous function. The body is one expression evaluated on each call. `lambda x: x*x` creates a one-parameter function returning the square of x.

A function may itself be an argument. Here `difference` calls the same function at two endpoints and returns the change in its value. The caller supplies the `lambda` without invoking it.

```python
def difference(f, a, b):
    return f(b) - f(a)

print(difference(lambda x: x*x, 2, 5))  # 21
```

The body of a `lambda` is an expression. A conditional expression in it can select between two return values. The condition in `lambda x: x if x >= 0 else -x` is evaluated at every call. In `(lambda x: x) if keep else (lambda x: -x)` the choice of function is made when the whole expression is evaluated. Subsequent changes to `keep` leave the previously selected function object unchanged.

<a id="section-5"></a>

## 8.7.5. Default values and variable argument lists

Default expressions are evaluated once, from left to right, when the function definition executes. Each call uses the same precomputed values. Mutating a default object in one call can therefore affect later calls.

`*args` collects excess positional arguments in a tuple. `**kwargs` collects remaining keyword arguments in a dictionary. Parameters following a bare `*` are keyword-only.

```python
def add_item(item, *, items=None):
    if items is None:
        items = []
    items.append(item)
    return items

print(add_item(4))  # [4]
```

In this example `add_item(4, [])` raises [`TypeError`](python-12-types-exceptions.en.md#api-TypeError) because `items` is keyword-only. Use `add_item(4, items=[])`. An empty list still makes `items is None` false, so the function keeps the caller's list.

```python
def total(first, *rest, **options):
    value = first + sum(rest)
    if "factor" in options:
        value *= options["factor"]
    return value

print(total(4))                      # 4
print(total(4, 2, 1, factor=3))       # 21
```

The first call binds `rest` to an empty tuple and `options` to an empty dictionary. The second binds them to `(2, 1)` and `{'factor': 3}`. If `factor` is the only supported option, declare it explicitly so that misspelled keywords are rejected.

<a id="section-6"></a>

## 8.7.6. Generator functions

```text
yield_expr ::= "yield" [expression_list | "from" expression]
```

Calling a function that contains [`yield`](python-06-statements.en.md#section-6) returns a generator iterator. The body starts when the first item is requested. Each `yield` retains local bindings and a resumption point until the next request. Iteration ends when the generator returns or reaches its end.

```python
def down(n):
    while n:
        yield n
        n -= 1

g = down(3)
print(next(g), list(g))  # 3 [2, 1]
```

A subsequent `list(g)` gives `[]`. Call `down(3)` again for a fresh traversal. If only the total is needed, passing a generator directly to [`sum`](python-11-builtins.en.md#api-sum) avoids storing all the terms at once.

```python
def squares(n):
    for k in range(1, n + 1):
        yield k * k

print(sum(squares(4)))  # 30
```

**Implementation note**　The calculator's [next](python-11-builtins.en.md) accepts one argument. Catch [`StopIteration`](python-12-types-exceptions.en.md#api-StopIteration) to detect exhaustion explicitly. A [`for`](python-07-flow.en.md#section-2) loop handles exhaustion automatically.

`yield from iterable` delegates successive requests to another iterable. Exhaustion ends that delegation and execution resumes at the next statement in the outer generator. An empty inner iterable contributes no values. Yielding the iterable itself instead would contribute one item, the iterable object.

```python
def flatten(rows):
    for row in rows:
        yield from row

g = flatten([[1, 2], [], [3, 4]])
print(next(g))   # 1
print(list(g))   # [2, 3, 4]
```

Each pass through the loop delegates to a different row. The outer frame still retains the current row while the inner traversal is suspended. A failure in an inner traversal propagates to the outer generator at the `yield from` expression.

A suspended `yield` expression can also receive a value. [`next`](python-11-builtins.en.md#api-next) resumes the suspension with [`None`](python-12-constants.en.md#api-None). To send a number, raise an exception at a suspension point or close a generator before exhaustion, see [Generator iterators](python-12-methods.en.md#section-12).

<a id="section-7"></a>

## 8.7.7. Decorators

A function definition can have one or more decorators. A decorator expression is evaluated in the scope containing the definition and must yield a callable. The decorator is called with the function object as its sole argument. The return value is bound to the function name. Multiple decorators nest, with the one nearest the definition called first. See [Type annotations](python-16-types.en.md) for parameter and return annotations.

```python
def twice(f):
    def apply(x):
        return f(f(x))
    return apply

@twice
def step(x):
    return x + 3

print(step(4))  # 10
```

The decoration has the effect of defining `step` and then executing `step = twice(step)`. On each call, `apply` retrieves the original function from its closure. The first call yields 7 and the second yields 10. Omitting `return apply` would bind the decorated name `step` to [`None`](python-12-constants.en.md#api-None).

For stacked decorators `@outer` above `@inner`, the binding becomes `outer(inner(function))`. The value passed to `outer` is whatever `inner` returns. This ordering matters when one decorator records calls and the other repeats them. Recording outside the repetition sees one request. Recording inside it sees both calls to the original body.

Stacked decorators apply from the inside out. The binding in this example is equivalent to `reading = twice(increment(reading))` after the function is created. The object returned by the outermost decorator determines which arguments the resulting callable accepts.

```python
def twice(f):
    def wrapped(n):
        return 2 * f(n)
    return wrapped

def increment(f):
    def wrapped(n):
        return f(n) + 1
    return wrapped

@twice
@increment
def reading(n):
    return n

print(reading(3))  # 8
```

The call adds one to 3 and then doubles the result. Swapping the decorator lines would give 7. `twice` and `increment` run at definition time. Both `wrapped` functions run when `reading` is called.
