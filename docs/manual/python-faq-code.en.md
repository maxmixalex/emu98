# Programming FAQ

<a id="section-1"></a>

## What are the rules for local and global variables in Python?

In Python, variables that are only referenced inside a function are implicitly global. If a variable is assigned a value anywhere within the function's body, it's assumed to be a local unless explicitly declared as global.

Though a bit surprising at first, a moment's consideration explains this. On one hand, requiring `global` for assigned variables provides a bar against unintended side-effects. On the other hand, if `global` was required for all global references, you'd be using `global` all the time. You'd have to declare as global every reference to a built-in function or to a component of an imported module. This clutter would defeat the usefulness of the `global` declaration for identifying side-effects.

<a id="section-2"></a>

## Why do lambdas defined in a loop with different values all return the same result?

Suppose you use a loop to define a few different lambdas (or even plain functions).

```pycon
>>> squares = []
>>> for x in range(5):
...     squares.append(lambda: x**2)
```

This gives you a list that contains 5 lambdas that calculate `x**2`. You might expect that, when called, they would return, respectively, `0`, `1`, `4`, `9`, and `16`. However, when you actually try you will see that they all return `16`.

```pycon
>>> squares[2]()
16
>>> squares[4]()
16
```

This happens because `x` is not local to the lambdas, but is defined in the outer scope, and it is accessed when the lambda is called, not when it is defined. At the end of the loop, the value of `x` is `4`, so all the functions now return `4**2`, that is `16`. You can also verify this by changing the value of `x` and see how the results of the lambdas change.

```pycon
>>> x = 8
>>> squares[2]()
64
```

In order to avoid this, you need to save the values in variables local to the lambdas, so that they don't rely on the value of the global `x`.

```pycon
>>> squares = []
>>> for x in range(5):
...     squares.append(lambda n=x: n**2)
```

Here, `n=x` creates a new variable `n` local to the lambda and computed when the lambda is defined so that it has the same value that `x` had at that point in the loop. This means that the value of `n` will be `0` in the first lambda, `1` in the second, `2` in the third, and so on. Therefore each lambda will now return the correct result.

```pycon
>>> squares[2]()
4
>>> squares[4]()
16
```

Note that this behaviour is not peculiar to lambdas, but applies to regular functions too.

<a id="section-3"></a>

## Why are default values shared between objects?

This type of bug commonly bites neophyte programmers. Consider this function.

```python
def foo(mydict={}):
    key, value = len(mydict), 1
    mydict[key] = value
    return mydict

print(foo())
print(foo())
```

The first time you call this function, `mydict` contains a single item. The second time, `mydict` contains two items because when `foo()` begins executing, `mydict` starts out with an item already in it.

It is often expected that a function call creates new objects for default values. This is not what happens. Default values are created exactly once, when the function is defined. If that object is changed, like the dictionary in this example, subsequent calls to the function will refer to this changed object.

By definition, immutable objects such as numbers, strings, tuples, and [`None`](python-12-constants.en.md#api-None), are safe from change. Changes to mutable objects such as dictionaries, lists, and class instances can lead to confusion.

Because of this feature, it is good programming practice to not use mutable objects as default values. Instead, use [`None`](python-12-constants.en.md#api-None) as the default value and inside the function, check if the parameter is [`None`](python-12-constants.en.md#api-None) and create a new list/dictionary/whatever if it is. The following definition shares one dictionary among calls that omit the argument.

```text
def foo(mydict={}):
    ...
```

This version creates a fresh dictionary on each such call.

```python
def foo(mydict=None):
    if mydict is None:
        mydict = {}
    key, value = len(mydict), 1
    mydict[key] = value
    return mydict

print(foo())
print(foo())
```

<a id="section-4"></a>

## How can I pass optional or keyword parameters from one function to another?

Collect the arguments using the `*` and `**` specifiers in the function's parameter list; this gives you the positional arguments as a tuple and the keyword arguments as a dictionary. You can then pass these arguments when calling another function by using `*` and `**`.

```text
def f(x, *args, **kwargs):
    ...
    kwargs['width'] = '14.3c'
    ...
    g(x, *args, **kwargs)
```

<a id="section-5"></a>

## What is the difference between arguments and parameters?

*Parameters* are defined by the names that appear in a function definition, whereas *arguments* are the values actually passed to a function when calling it. Parameters define what kinds of arguments a function can accept. Consider this definition.

```text
def func(foo, bar=None, **kwargs):
    pass
```

*foo*, *bar* and *kwargs* are parameters of `func`. Now consider a call to `func`.

```text
func(42, bar=314, extra=somevar)
```

The values `42`, `314`, and `somevar` are arguments.

<a id="section-6"></a>

## How do you make a higher order function in Python?

You have two choices: you can use nested scopes or you can use callable objects. For example, suppose you wanted to define `linear(a,b)` which returns a function `f(x)` that computes the value `a*x+b`. Here is one implementation using nested scopes.

```text
def linear(a, b):
    def result(x):
        return a * x + b
    return result
```

Another implementation uses a callable object.

```text
class linear:

    def __init__(self, a, b):
        self.a, self.b = a, b

    def __call__(self, x):
        return self.a * x + self.b
```

With either definition, call `linear` to construct a function with the desired coefficients.

```text
taxes = linear(0.3, 2)
```

The result is a callable object for which `taxes(10e6) == 0.3 * 10e6 + 2`.

<a id="section-7"></a>

## What's up with the comma operator's precedence?

Comma is not an operator in Python. Consider this session.

```pycon
>>> "a" in "b", "a"
(False, 'a')
```

The comma separates two expressions. Python evaluates the line as if you had supplied these parentheses.

```text
("a" in "b"), "a"
```

To test membership in a tuple, group the expressions on the right instead.

```text
"a" in ("b", "a")
```

The same is true of the various assignment operators (`=`, `+=`, and so on). They are not truly operators but syntactic delimiters in assignment statements.

<a id="section-8"></a>

## Is there an equivalent of C's "?:" ternary operator?

Yes, there is. The syntax is as follows.

```text
[on_true] if [expression] else [on_false]

x, y = 50, 25
small = x if x < y else y
```

Before this syntax was introduced in Python 2.5, a common idiom was to use logical operators.

```text
[expression] and [on_true] or [on_false]
```

However, this idiom is unsafe, as it can give wrong results when *on_true* has a false boolean value. Therefore, it is always better to use the `... if ... else ...` form.

<a id="section-9"></a>

## How do I specify hexadecimal and octal integers?

To specify an octal digit, precede the octal value with a zero, and then a lower or uppercase "o". The following assignment sets `a` to the octal value 10 (8 in decimal).

```pycon
>>> a = 0o10
>>> a
8
```

Hexadecimal is just as easy. Simply precede the hexadecimal number with a zero, and then a lower or uppercase "x". Hexadecimal digits can be specified in lower or uppercase. Try both in the interpreter.

```pycon
>>> a = 0xa5
>>> a
165
>>> b = 0XB2
>>> b
178
```

<a id="section-10"></a>

## Why does -22 // 10 return -3?

It's primarily driven by the desire that `i % j` have the same sign as `j`. Division and remainder must also satisfy the following identity.

```text
i == (i // j) * j + (i % j)
```

To meet both requirements, integer division has to return the floor. C also requires that identity to hold, and then compilers that truncate `i // j` need to make `i % j` have the same sign as `i`.

There are few real use cases for `i % j` when `j` is negative. When `j` is positive, there are many, and in virtually all of them it's more useful for `i % j` to be `>= 0`. If the clock says 10 now, what did it say 200 hours ago? `-190 % 12 == 2` is useful; `-190 % 12 == -10` is a bug waiting to bite.

<a id="section-11"></a>

## How do I convert a string to a number?

For integers, use the built-in [`int`](python-11-builtins.en.md#api-int) type constructor, for example, `int('144') == 144`. Similarly, [`float`](python-11-builtins.en.md#api-float) converts to a floating-point number, for example, `float('144') == 144.0`.

By default, these interpret the number as decimal, so that `int('0144') == 144` holds true, and `int('0x144')` raises [`ValueError`](python-12-types-exceptions.en.md#api-ValueError). `int(string, base)` takes the base to convert from as a second optional argument, so `int( '0x144', 16) == 324`. If the base is specified as 0, the number is interpreted using Python's rules: a leading '0o' indicates octal, and '0x' indicates a hex number.

<a id="section-12"></a>

## How do I convert between tuples and lists?

The type constructor `tuple(seq)` converts any sequence (actually, any iterable) into a tuple with the same items in the same order.

For example, `tuple([1, 2, 3])` yields `(1, 2, 3)` and `tuple('abc')` yields `('a', 'b', 'c')`. If the argument is a tuple, it does not make a copy but returns the same object, so it is cheap to call [`tuple`](python-11-builtins.en.md#api-tuple) when you aren't sure that an object is already a tuple.

The type constructor `list(seq)` converts any sequence or iterable into a list with the same items in the same order. For example, `list((1, 2, 3))` yields `[1, 2, 3]` and `list('abc')` yields `['a', 'b', 'c']`. If the argument is a list, it makes a copy just like `seq[:]` would.

<a id="section-13"></a>

## What's a negative index?

Python sequences are indexed with positive numbers and negative numbers. For positive numbers 0 is the first index 1 is the second index and so forth. For negative indices -1 is the last index and -2 is the penultimate (next to last) index and so forth. Think of `seq[-n]` as the same as `seq[len(seq)-n]`.

Using negative indices can be very convenient. For example `S[:-1]` is all of the string except for its last character, which is useful for removing the trailing newline from a string.

<a id="section-14"></a>

## How do I create a multidimensional list?

You probably tried to make a multidimensional array like this.

```pycon
>>> A = [[None] * 2] * 3
```

This looks correct if you print it:

```pycon
>>> A
[[None, None], [None, None], [None, None]]
```

But when you assign a value, it shows up in multiple places:

```pycon
>>> A[0][0] = 5
>>> A
[[5, None], [5, None], [5, None]]
```

The reason is that replicating a list with `*` doesn't create copies, it only creates references to the existing objects. The `*3` creates a list containing 3 references to the same list of length two. Changes to one row will show in all rows, which is almost certainly not what you want.

The suggested approach is to create a list of the desired length first and then fill in each element with a newly created list.

```text
A = [None] * 3
for i in range(3):
    A[i] = [None] * 2
```

This generates a list containing 3 different lists of length two. You can also use a list comprehension.

```text
w, h = 2, 3
A = [[None] * w for i in range(h)]
```

<a id="section-15"></a>

## What is a class?

A class is the particular object type created by executing a class statement. Class objects are used as templates to create instance objects, which embody both the data (attributes) and code (methods) specific to a datatype.

A class can be based on one or more other classes, called its base class(es). It then inherits the attributes and methods of its base classes. This allows an object model to be successively refined by inheritance. You might have a generic `Mailbox` class that provides basic accessor methods for a mailbox, and subclasses such as `MboxMailbox`, `MaildirMailbox`, `OutlookMailbox` that handle various specific mailbox formats.

<a id="section-16"></a>

## What is a method?

A method is a function on some object `x` that you normally call as `x.name(arguments...)`. Methods are defined as functions inside the class definition.

```text
class C:
    def meth(self, arg):
        return arg * 2 + self.attribute
```

<a id="section-17"></a>

## What is self?

Self is merely a conventional name for the first argument of a method. A method defined as `meth(self, a, b, c)` should be called as `x.meth(a, b, c)` for some instance `x` of the class in which the definition occurs; the called method will think it is called as `meth(x, a, b, c)`.

See [Why must self be used explicitly?](python-faq-design.en.md#section-3).
