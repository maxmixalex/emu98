# Programming FAQ

<a id="section-1"></a>

## Why does adding 3 to an input of 12 fail?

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
