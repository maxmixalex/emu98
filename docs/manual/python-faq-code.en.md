# Programming FAQ

<a id="section-1"></a>

## Why does adding 3 to an input of 12 fail?

Use `int('144')` for the integer 144 and `float('144')` for the floating-point number 144.0. Both use base ten by default. `int('0144')` gives 144, but `int('0x144')` raises `ValueError`. Supply a base explicitly as in `int('0x144', 16)`, which gives 324. Base zero recognizes prefixes such as `0o` for octal and `0x` for hexadecimal.

The result of `input` is text. The expression `"12" + "3"` produces `"123"` while `"12" + 3` raises `TypeError`. Convert with `int` or `float` before adding. Invalid input raises `ValueError`. See [input validation](python-terrors.en.md#section-2).

Use `repr(text)` to make surrounding spaces and quotes visible. If a decimal point is acceptable, `float("12.5") + 3` gives 15.5. Using `int(float(text))` discards the fractional part and changes the value before addition. Decide whether fractions are meaningful before choosing a conversion.

An identifier and a quantity may both look like numbers. Converting service number `"007"` to an integer loses the two leading zeroes. When one line contains both an identifier and a count, convert just the field needed for arithmetic.

```python
line = "007 12"
service, count = line.split()
print(service, int(count) + 3)  # 007 15
```

There are two possible sources of `ValueError` here. Unpacking fails if `split` produces fewer or more than two fields. With exactly two fields and `"12.0"` in the second, unpacking succeeds and the call to `int` fails.

<a id="section-2"></a>

## Why does changing one cell change an entire column?

One tempting way to allocate an array is

```pycon
>>> A = [[None] * 2] * 3
```

At first this looks correct.

```pycon
>>> A
[[None, None], [None, None], [None, None]]
```

Assign a value to one cell and it appears in several places.

```pycon
>>> A[0][0] = 5
>>> A
[[5, None], [5, None], [5, None]]
```

Repetition with `*` creates more references to the same objects. Here all three references point to the same two-element list. Create a fresh list for every row instead.

```python
A = [None] * 3
for i in range(3):
    A[i] = [None] * 2
```

Equivalently, use a comprehension.

```python
w, h = 2, 3
A = [[None] * w for i in range(h)]
```

The rows of `[[0] * 3] * 2` refer to a single list. Use `[[0] * 3 for i in range(2)]` to create two rows independently. A shallow copy of the outer list still refers to the original rows. See [containers and references](python-03-collections.en.md#section-3).

```python
a = [[0, 0]] * 2
b = [row[:] for row in a]
print(a[0] is a[1])  # True
print(b[0] is b[1])  # False
b[0][1] = 7
print(b)              # [[0, 7], [0, 0]]
```

The slice `a[:]` copies just the outer list. The comprehension `[row[:] for row in a]` makes a separate copy of each row. A mutable object in a cell would still be shared. When a cell represents a point, for example, it can hold a tuple `(x, y)` that is replaced as a whole whenever the coordinates change.

<a id="section-3"></a>

## Why did sorting leave my variable equal to None?

The method `a.sort()` sorts in place and returns `None`. Writing `a = a.sort()` then binds `a` to that return value. Use `b = sorted(a)` to keep the original. Similar issues arise with `append` and `reverse`.

One practical difference is that `sorted` also accepts tuples and generators and always produces a new list. `list.sort` preserves the list itself, so a function given the list earlier can see the new order. To arrange signed measurement errors by magnitude and keep the acquisition order available, use `by_size = sorted(errors, key=abs)`.

```python
values = [3, 1, 2]
result = values.sort()
print(result)  # None
print(values)  # [1, 2, 3]
```

See [Sorting techniques](python-sorting.en.md) for examples of other keys and ordering rules.

<a id="section-4"></a>

## Why does a second iteration yield no values?

The functions `sum` and `list` and the statement `for` consume an iterator from its current position. A second traversal starts at the end. Save a list during the first traversal or call the iterator-producing function again.

Even a single test can consume part of a stream. The first truthy item determines the result of `any`. In the following example, `sum` sees only the final 6.

```python
stream = iter([0, 4, 6])
print(any(stream))  # True
print(sum(stream))  # 6
print(list(stream)) # []
```

<a id="section-5"></a>

## Why do default arguments retain values between calls?

```python
def foo(key, value, mydict={}):
    mydict[key] = value
    return mydict

print(foo("a", 1))
print(foo("b", 2))
```

The first call returns a dictionary containing one entry. The second starts with that same dictionary and returns it with two entries. A change to a default object is visible to later calls.

Default arguments are evaluated when a function is defined. Appending to a default list changes what later calls see. Use `None` and create the list inside the function for independent results. See [default values](python-08-functions.en.md#section-5).

A function that optionally updates a caller's list must distinguish `None` from a supplied empty list. The common shortcut `items = items or []` replaces an empty list supplied by the caller, so the caller will miss later updates.

```python
def record(x, items=None):
    if items is None:
        items = []
    items.append(x)
    return items

a = []
record(1, a)
print(a, record(2))  # [1] [2]
```

<a id="section-6"></a>

## Why is a decimal result slightly different from the expected value?

Binary floating point cannot represent every decimal fraction exactly. For quantities with known units and scale, choose an absolute tolerance appropriate to the task and test `abs(a - b) <= tol`. Store quantities with a fixed smallest unit as integers when practical.

A tolerance should reflect the units of the problem. For a period measured to the nearest millisecond, 0.0005 seconds is half a unit of measurement. For quantities spanning many orders of magnitude, compare with a combination of relative and absolute tolerance. The absolute term remains effective near zero.

```python
def close(a, b, rel, tol):
    scale = max(abs(a), abs(b))
    return abs(a - b) <= max(tol, rel * scale)

print(close(0.0004, 0, 0.001, 0.0005))  # True
print(close(1001, 1000, 0.001, 0.0005)) # True
```

<a id="section-7"></a>

## Why do lambdas defined in a loop all return the same result?

Suppose we create five functions in a loop.

```pycon
>>> squares = []
>>> for x in range(5):
...     squares.append(lambda: x**2)
```

Each computes `x**2`. We might expect 0, 1, 4, 9 and 16, but all five return 16.

```pycon
>>> squares[2]()
16
>>> squares[4]()
16
```

The variable `x` belongs to the enclosing scope. Its value is read when the function runs. At the end of the loop it is 4. Changing it affects every function.

```pycon
>>> x = 8
>>> squares[2]()
64
```

Capture the current value as a default instead.

```pycon
>>> squares = []
>>> for x in range(5):
...     squares.append(lambda n=x: n**2)
```

Here `n` is local to each function. Its default is evaluated when the lambda is defined, so successive functions have defaults of 0, 1, 2, 3 and 4.

```pycon
>>> squares[2]()
4
>>> squares[4]()
16
```

The same rules apply to ordinary function definitions.

<a id="section-8"></a>

## What are negative indices?

Nonnegative indices count from the start of a sequence, beginning at 0. Negative indices count from the end, beginning at -1. For positive `n` within the sequence, `seq[-n]` is equivalent to `seq[len(seq)-n]`. The slice `s[:-1]` omits the last character, for example a trailing newline.

<a id="section-9"></a>

## Why does -22 // 10 return -3?

The sign of a nonzero remainder agrees with the divisor. Multiplying the quotient by the divisor and adding the remainder must recover the dividend.

```pycon
>>> i, j = -22, 10
>>> i // j, i % j
(-3, 8)
>>> i == (i // j) * j + (i % j)
True
```

Floor division satisfies both requirements. Suppose the time is ten o’clock. What time was it 200 hours earlier on a twelve-hour clock? `-190 % 12` gives 2.
