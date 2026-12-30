# 5. Defining Functions

<a id="section-1"></a>

## 5.1. The Fibonacci Series

We can create a function that writes the Fibonacci series up to an arbitrary boundary.

```python
def fib(n):
    """Print a Fibonacci series less than n."""
    a, b = 0, 1
    while a < n:
        print(a, end=' ')
        a, b = b, a+b
    print()
fib(2000)
```

```text
0 1 1 2 3 5 8 13 21 34 55 89 144 233 377 610 987 1597
```

The keyword [`def`](python-08-functions.en.md#section-1) introduces a function definition. It must be followed by a function name and the parenthesised list of formal parameters. The statements that form the body start on the next line and must be indented.

The first statement of a function body can optionally be a string literal. This is the function’s documentation string or docstring. It can be used to produce documentation and is visible to anyone reading the source.

Execution of a function introduces a local symbol table. Variable assignments in the function are stored there. References first look there, then in the local symbol tables of enclosing functions, then in the global symbol table, and finally in the table of built-in names. To assign directly to an outer binding, declare it [`global`](python-06-statements.en.md#section-8) or `nonlocal` as appropriate.

The actual arguments to a call are introduced in the local symbol table of the called function. The value passed is always an object reference.[^1] When a function calls another function, a new local table is created for that call.

A function definition associates its name with a function object in the current symbol table. Other names can refer to this same object and can also be used to call the function.

```pycon
>>> f = fib
>>> f(100)
0 1 1 2 3 5 8 13 21 34 55 89
```

Even a function with no [`return`](python-06-statements.en.md#section-6) statement returns a value. That value is called [`None`](python-12-constants.en.md#api-None). The interpreter normally suppresses the display of a lone `None` result, but it can be seen using [`print()`](python-11-builtins.en.md#api-print).

```pycon
>>> fib(0)
>>> print(fib(0))
None
```

It is simple to write a function that returns a list of Fibonacci numbers instead of printing them.

```python
def fib2(n):
    """Return a list containing the Fibonacci series up to n."""
    result = []
    a, b = 0, 1
    while a < n:
        result.append(a)
        a, b = b, a+b
    return result
f100 = fib2(100)
print(f100)
```

```text
[0, 1, 1, 2, 3, 5, 8, 13, 21, 34, 55, 89]
```

The `return` statement returns a value from a function. A `return` without an expression returns `None`, as does falling off the end of the function.

The statement `result.append(a)` calls a method of the list object `result`. A method is a function belonging to an object and is named `obj.methodname`. Different types define different methods and can use the same method name without ambiguity. The list method `append()` adds a single element at the end. In this example the effect is like `result = result + [a]` but more efficient.

<a id="section-2"></a>

## 5.2. Default Argument Values

Default values let you call a function with fewer arguments than it is defined to allow.

```python
def ask_ok(prompt, retries=4, reminder='Please try again!'):
    while True:
        reply = input(prompt)
        if reply in {'y', 'ye', 'yes'}:
            return True
        if reply in {'n', 'no', 'nop', 'nope'}:
            return False
        retries = retries - 1
        if retries < 0:
            raise ValueError('invalid user response')
        print(reminder)
```

Here are three ways of calling this function.

- Only the required argument, `ask_ok('Do you really want to quit?')`
- One optional argument, `ask_ok('OK to overwrite the file?', 2)`
- All arguments, `ask_ok('OK to overwrite the file?', 2, 'Come on, only yes or no!')`

The keyword `in` tests whether a collection contains a value.

Default values are evaluated when the function is defined, in the defining scope.

```python
i = 5

def f(arg=i):
    print(arg)

i = 6
f()
```

The example prints `5`.

<a id="section-3"></a>

## 5.3. Mutable Default Values

A default is evaluated once. This matters when the value is a mutable object such as a list, dictionary or class instance. For example, the following function accumulates the arguments passed to it in successive calls.

```python
def f(a, L=[]):
    L.append(a)
    return L

print(f(1))
print(f(2))
print(f(3))
```

The output is

```text
[1]
[1, 2]
[1, 2, 3]
```

To avoid sharing the default between calls, write the function as follows.

```python
def f(a, L=None):
    if L is None:
        L = []
    L.append(a)
    return L
```

<a id="section-4"></a>

## 5.4. Keyword Arguments

Functions can also be called using keyword arguments of the form `kwarg=value`. Consider this function.

```python
def parrot(voltage, state='a stiff', action='voom', type='Norwegian Blue'):
    print("-- This parrot wouldn't", action, end=' ')
    print("if you put", voltage, "volts through it.")
    print("-- Lovely plumage, the", type)
    print("-- It's", state, "!")
```

It accepts one required argument (`voltage`) and three optional arguments (`state`, `action` and [`type`](python-11-builtins.en.md#api-type)). All of these calls are valid.

```text
parrot(1000)
parrot(voltage=1000)
parrot(voltage=1000000, action='VOOOOOM')
parrot(action='VOOOOOM', voltage=1000000)
parrot('a million', 'bereft of life', 'jump')
parrot('a thousand', state='pushing up the daisies')
```

All of the following calls are invalid.

```text
parrot()
parrot(voltage=5.0, 'dead')
parrot(110, voltage=220)
parrot(actor='John Cleese')
```

In a call, keyword arguments follow positional arguments. Each keyword must match a parameter accepted by the function. Order is unimportant. Required arguments can also be given by keyword, as in `parrot(voltage=1000)`. A parameter cannot receive a value twice.

```text
def function(a):
    pass

function(0, a=0)
```

The first argument already supplies `a`. Passing `a=0` as well raises [`TypeError`](python-12-types-exceptions.en.md#api-TypeError).

<a id="section-5"></a>

## 5.5. Arbitrary Argument Lists and Unpacking

A parameter of the form `*args` collects the remaining positional arguments in a tuple. Further parameters after `*args` must be specified by keyword.

```python
def concat(*args, sep="/"):
    return sep.join(args)
print(concat("earth", "mars", "venus"))
print(concat("earth", "mars", "venus", sep="."))
```

```text
earth/mars/venus
earth.mars.venus
```

The reverse situation occurs when the arguments are already in a list or tuple but the function expects separate positional arguments. For example, [`range()`](python-11-builtins.en.md#api-range) expects separate start and stop values. Use `*` to unpack a list or tuple in a call.

```pycon
>>> list(range(3, 6))
[3, 4, 5]
>>> args = [3, 6]
>>> list(range(*args))
[3, 4, 5]
```

In the same fashion, a dictionary can supply keyword arguments through `**`.

```python
def parrot(voltage, state='a stiff', action='voom'):
    print("-- This parrot wouldn't", action, end=' ')
    print("if you put", voltage, "volts through it.", end=' ')
    print("E's", state, "!")
d = {"voltage": "four million", "state": "bleedin' demised", "action": "VOOM"}
parrot(**d)
```

```text
-- This parrot wouldn't VOOM if you put four million volts through it. E's bleedin' demised !
```

<a id="section-6"></a>

## 5.6. Lambda Expressions

Small anonymous functions are created with the [`lambda`](python-08-functions.en.md#section-4) keyword. The function `lambda a, b: a+b` returns the sum of its arguments. Lambda expressions can be used wherever a function object is required. They are syntactically restricted to a single expression. Like nested functions, they can refer to variables from the enclosing scope.

```python
def make_incrementor(n):
    return lambda x: x + n
f = make_incrementor(42)
print(f(0))
print(f(1))
```

```text
42
43
```

The example returns a function. Another use is to pass a small function as an argument, for example to supply the sort key for [`list.sort()`](python-12-methods.en.md#api-list.sort).

```pycon
>>> pairs = [(1, 'one'), (2, 'two'), (3, 'three'), (4, 'four')]
>>> pairs.sort(key=lambda pair: pair[1])
>>> pairs
[(4, 'four'), (1, 'one'), (3, 'three'), (2, 'two')]
```

<a id="section-7"></a>

## 5.7. Documentation Strings

The following conventions apply to documentation strings.

The first line should be a short summary of the object’s purpose. Keep it concise and avoid repeating the name or type of the object. Capitalise the opening word and end the line with a full stop.

If there are more lines, leave the second line blank to separate the summary from the rest of the description. Further paragraphs can describe calling conventions, side effects and other details.

```python
def fib2(n):
    """Return Fibonacci numbers less than n.

    Return a new list on each call. The list is empty for n <= 0.
    """
    result = []
    a, b = 0, 1
    while a < n:
        result.append(a)
        a, b = b, a + b
    return result
```

**Footnotes**

[^1]: *Call by object reference* is another description. If a mutable object is passed, the caller sees any changes the function makes to it, such as inserting an item into a list.
