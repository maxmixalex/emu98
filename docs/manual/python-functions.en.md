# 5. Defining functions

We now have a short program for averaging readings. To handle the morning and afternoon separately we could copy those lines twice, but a change in the averaging rule would have to be made in both places. Give the operation a name and decide what it takes and what it returns. We can then call it as often as we call a built-in function.

<a id="section-1"></a>

## 5.1. Parameters, arguments and return values

```python
def mean(data):
    if data:
        return sum(data) / len(data)
    return None

morning = [1010, 945, 1020]
afternoon = [970, 1000]
print(mean(morning))
print(mean(afternoon))
```

The function name follows `def`. The name `data` in parentheses is a parameter standing for an object to be supplied at each call. Executing the definition creates the function. Only at `mean(morning)` does it receive the list denoted by the argument `morning`. The name `data` is local to the call. Another call has its own `data`, which can denote a different object entirely.

A `return` ends the current call. The expression after it supplies the value of the call. We use `None` for the mean of an empty list, which is undefined. Falling off the end of a function also returns `None`. To distinguish a missing result from a mean of zero, write `if result is not None:`.

<a id="section-2"></a>

## 5.2. Default values and keyword arguments

Suppose we are usually interested in readings between 950 and 1050 milliseconds. The definition can supply these limits, leaving the caller free to override either of them.

```python
def mean(data, low=950, high=1050):
    total = count = 0
    for x in data:
        if low <= x <= high:
            total += x
            count += 1
    if count:
        return total / count

values = [1010, 945, 1020, 970]
print(mean(values))
print(mean(values, high=1000))
print(mean(values, 1, 10))
```

The first call uses both defaults, giving a mean of 1000 milliseconds. The second supplies `high` by name and keeps the default for `low`. Only 970 qualifies. In the third call the bounds are given by position. No value falls in that interval, so the function reaches the end of its body. Positional arguments come before keyword arguments and a parameter can receive only one value.

<a id="section-3"></a>

## 5.3. Changing an argument

Reassigning a parameter leaves the caller’s variable alone. When the caller and the function share a list, however, both see changes to the list itself. This function appends a reading to an existing collection or starts a new one.

```python
def record(value, series=None):
    if series is None:
        series = []
    series.append(value)
    return series

east = record(12)
record(14, east)
west = record(9)
print(east, west)
```

This prints `[12, 14] [9]`. A default of `series=[]` would create a list just once, when the definition runs. Every call omitting `series` would use that same list, complete with previous readings. By creating it in the body we get a distinct object each time a new list is needed.

<a id="section-4"></a>

## 5.4. Passing functions as arguments

Sorting presents a small problem. Our records contain both a place and a temperature. Which field should determine the order? The built-in function `sorted` accepts an argument called `key`. Its value is a function that extracts the part of a record to compare.

```python
def temperature(row):
    return row[1]

rows = [("Bay", 19), ("Hill", 11), ("Town", 16)]
print(sorted(rows, key=temperature))
print(sorted(rows, key=lambda row: row[0]))
```

The expression `key=temperature` passes the function itself. Writing `temperature(rows[0])` would give just the first temperature. The second sort uses `lambda` to make a small function consisting of one expression, this time sorting by place. A lambda follows the usual rules of name lookup. A calculation that is involved or used elsewhere is often clearer in its own `def` statement.

<a id="section-5"></a>

## 5.5. Passing a collection of arguments

When the number of arguments varies, a parameter with `*` can collect the remaining positional arguments. At a call, `*` in front of a sequence does the reverse and unpacks it.

```python
def span(first, *rest):
    values = (first,) + rest
    return max(values) - min(values)

print(span(8, 3, 12))
samples = [12, 14, 10, 11]
print(span(*samples))
```

In the first call `rest` is the tuple `(3, 12)`. The second call means `span(12, 14, 10, 11)`. Listing the first parameter separately requires at least one value, giving `min` and `max` something to work on. See [function definitions and calls](python-08-functions.en.md) for the full binding rules.
