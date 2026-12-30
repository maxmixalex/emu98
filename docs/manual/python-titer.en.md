# 11. Iterators and generators

Strings, lists, dictionaries and ranges look quite different, yet `for` handles them in much the same way. A loop requires a way to get at the contents one item at a time. It need not know in advance how many items there are or where they are stored.

<a id="section-1"></a>

## 11.1. What an iterator remembers

The built-in function `iter` obtains an iterator from a list. Each time we pass it to `next` we get the item at its current position and move one place ahead.

```text
>>> stations = ["Pier", "Market", "Park"]
>>> it = iter(stations)
>>> next(it)
'Pier'
>>> list(it)
['Market', 'Park']
>>> list(it)
[]
>>> stations
['Pier', 'Market', 'Park']
```

The call `list(it)` collects the items remaining in the iterator. Having already taken `"Pier"` we get just two. The second collection finds even those gone. The original list has not changed. Another call to `iter(stations)` obtains an iterator starting at the beginning. Several travellers can be at different points on one route.

Another call to `next(it)` after exhaustion raises `StopIteration`. A `for` loop recognises this as the normal end of iteration. If you use `next` yourself to read a first item, consider the case in which there is no first item.

To examine the first item separately, take it with `next` and then pass the same iterator to `for`. Calling `next(iter(data))` on a list followed by `for item in data:` gives the loop a different iterator and visits the first item again.

For example, in finding the largest change between consecutive readings, the first item supplies only the previous value. A pair becomes available when the second reading arrives. Reusing the iterator avoids both counting from the beginning and making a slice for the remaining items. See [successive differences](python-memory.en.md#section-4).

<a id="section-2"></a>

## 11.2. Producing values with yield

Our lap timer in Chapter 1 always needed the current reading and its predecessor. Temperature changes and distances between successive stations involve the same subtraction. We can write this way of traversing a sequence as a generator function.

```python
def changes(readings):
    first = True
    for value in readings:
        if not first:
            yield value - previous
        previous = value
        first = False

laps = changes([0, 63, 127, 188])
print(next(laps))
print(list(laps))
```

Calling `changes` does not yet run its body. The generator it returns is itself an iterator. The first `next` starts the function and runs it until `yield` hands out 63. The function is suspended with `previous` still equal to 0 and `value` equal to 63. Only the next request resumes execution after `yield` and records 63 as the previous reading. The call to `list` eventually receives 64 and 61.

With only one reading the loop runs once without reaching `yield`. That is the desired result, since a single station defines no leg of a journey.

<a id="section-3"></a>

## 11.3. Generator expressions

A short transformation of each item can also be written in the style of a list comprehension. Substituting parentheses for square brackets gives a generator expression.

```python
errors = [-3, 1, 0, 2]
squares = (e * e for e in errors)
print(sum(squares))
print(sum(squares))
print(max(abs(e) for e in errors))
```

The first sum is 14. The second adds an empty sequence and gives 0. The last line makes a fresh generator and finds a maximum absolute error of 3. A generator expression serving as the sole argument of a call can share the parentheses of the call. To obtain both the sum and the maximum of the squares, keep a list of them or create two generators.

<a id="section-4"></a>

## 11.4. Combining iterators

In a table, times and temperatures may be kept in separate sequences. Calling `zip` takes one item from each at a time, stopping with the shorter sequence. The function `map` applies a function to successive items.

```python
times = [8, 10, 12, 14]
raw = ["12", "16", "19"]
for hour, temp in zip(times, map(int, raw)):
    print(hour, temp)
```

The last reading is missing, so there is no output for 14 hours. If a missing entry is an error, compare the lengths while both columns are still lists. For sources of unknown length see [processing samples](python-sample.en.md).
