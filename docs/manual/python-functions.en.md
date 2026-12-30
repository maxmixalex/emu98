# 5. Defining functions

A function definition associates a group of statements with a parameter list. Turning the [loop from the first chapter](python-intro.en.md#section-4) into a function lets the caller supply the upper bound. The function can print the terms directly or return them as a list.

<a id="section-1"></a>

## 5.1. Parameters, arguments and return values

The keyword `def` introduces a function definition, followed by the function name and the parenthesized list of parameters. The indented statements on the following lines form the body. Executing the definition binds the name to the function object. The body runs when the function is called.

```python
def fib(n):
    a, b = 0, 1
    while a < n:
        print(a, end=" ")
        a, b = b, a + b
    print()

fib(100)
```

```text
0 1 1 2 3 5 8 13 21 34 55 89
```

In the call `fib(100)`, the argument `100` is bound to the parameter `n`. The names `n`, `a` and `b` are local to the function. Each call has its own local namespace. The keyword argument `end=" "` makes `print` write a space after each term. The final `print()` writes a newline.

A `return` statement ends the call and supplies a return value. A bare `return` returns `None`. Reaching the end of a function, as `fib` does, also returns `None`. To use the terms in further calculations, return a list instead.

```python
def fib2(n):
    result = []
    a, b = 0, 1
    while a < n:
        result.append(a)
        a, b = b, a + b
    return result

terms = fib2(100)
print(terms)
print(sum(terms))
```

The statement `result.append(a)` calls a method of the list object `result`. When the function returns, the caller refers to that list as `terms`. If `n` is zero or negative the loop body never runs and the return value is an empty list.

<a id="section-2"></a>

## 5.2. Default values and keyword arguments

A default value allows the caller to omit an argument. This function asks whether to proceed. If the response is neither affirmative nor negative, it repeats the question and raises `ValueError` when the retries run out.

```python
def ask_ok(prompt, retries=4, reminder="Try again"):
    while True:
        reply = input(prompt)
        if reply in ("1", "y", "yes"):
            return True
        if reply in ("0", "n", "no"):
            return False
        retries -= 1
        if retries < 0:
            raise ValueError("invalid reply")
        print(reminder)

if ask_ok("Continue? ", reminder="1=yes, 0=no"):
    print("Continuing")
```

The parameter `prompt` is required. The call `ask_ok("Continue? ")` uses both defaults. The call `ask_ok("Continue? ", 2)` sets the retry count by position. The example sets `reminder` by keyword and keeps the default of four retries. Positional arguments precede keyword arguments. A parameter can receive a value only once in a call.

Default expressions are evaluated when the function definition executes. The following program therefore prints `5`.

```python
i = 5

def f(arg=i):
    print(arg)

i = 6
f()
```

<a id="section-3"></a>

## 5.3. Mutable default values

A default value is evaluated only once. If it is a mutable object such as a list, dictionary or class instance, successive calls can modify the same object. This function accumulates the values passed to it.

```python
def f(a, L=[]):
    L.append(a)
    return L

print(f(1))
print(f(2))
print(f(3))
```

```text
[1]
[1, 2]
[1, 2, 3]
```

To create a separate list on each call that omits the argument, use `None` as the default and create a list inside the function. Passing a list explicitly still lets `append` modify the supplied object.

```python
def f(a, L=None):
    if L is None:
        L = []
    L.append(a)
    return L

print(f(1), f(2))
values = [1, 2]
f(3, values)
print(values)
```

<a id="section-4"></a>

## 5.4. Function objects and lambda expressions

Functions can be assigned to other names and passed as arguments to other functions. The `key` argument of the built-in `sorted` accepts a function that extracts a comparison key from each item before sorting.

```python
def temperature(row):
    return row[1]

rows = [("Bay", 19), ("Hill", 11), ("Town", 16)]
print(sorted(rows, key=temperature))
print(sorted(rows, key=lambda row: row[0]))
```

The argument `key=temperature` passes the function itself and sorts by temperature. The second call creates an anonymous function with `lambda` and sorts by name. A `lambda` body consists of a single expression. Like a regular function, it can refer to names in an enclosing scope.

```python
def make_incrementor(n):
    return lambda x: x + n

f = make_incrementor(42)
print(f(0), f(1))
```

The returned function retains the binding of `n`, so the two calls return `42` and `43`.

<a id="section-5"></a>

## 5.5. Collecting and unpacking arguments

In a definition, `*args` collects remaining positional arguments into a tuple and `**kwargs` collects unmatched keyword arguments into a dictionary. In a call, `*` before an iterable unpacks its items into separate positional arguments.

```pycon
>>> list(range(3, 6))
[3, 4, 5]
>>> args = [3, 6]
>>> list(range(*args))
[3, 4, 5]
```

```python
def span(first, *rest):
    values = (first,) + rest
    return max(values) - min(values)

print(span(8, 3, 12))
samples = [12, 14, 10, 11]
print(span(*samples))
```

In the first call, `rest` is the tuple `(3, 12)`. The second is equivalent to `span(12, 14, 10, 11)`. Listing the first parameter separately requires at least one argument. A dictionary can be unpacked into keyword arguments with `**`. See [Function definitions and calls](python-08-functions.en.md) for binding rules.
