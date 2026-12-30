# 11. Iterators and generators

Most containers can be traversed with `for`. A string supplies characters, lists and tuples supply items, and a dictionary supplies keys. The `for` statement uses the same protocol to obtain values from all of these objects.

<a id="section-1"></a>

## 11.1. The iterator protocol

The `for` statement first calls `iter()` on the iterable to obtain an iterator. The built-in `next()` retrieves the next item from that iterator. When no more items remain, the iterator raises `StopIteration`, which `for` catches to end the loop.

```pycon
>>> s = "abc"
>>> it = iter(s)
>>> next(it)
'a'
>>> next(it)
'b'
>>> list(it)
['c']
>>> list(it)
[]
>>> list(s)
['a', 'b', 'c']
```

The call `list(it)` consumes the iterator from its current position. The original string is unchanged, so `iter(s)` can make a fresh iterator. An iterator's own `__iter__` method returns itself and `__next__` returns the next item. The following class visits a sequence in reverse order.

```python
class Reverse:
    def __init__(self, data):
        self.data = data
        self.index = len(data)

    def __iter__(self):
        return self

    def __next__(self):
        if self.index == 0:
            raise StopIteration
        self.index -= 1
        return self.data[self.index]

rev = Reverse("spam")
print(next(rev))
print(list(rev))
```

The first `next` returns `"m"`. The following `list` collects the remaining three characters as `['a', 'p', 's']`. With an empty sequence the index starts at zero, so the first call raises `StopIteration`.

<a id="section-2"></a>

## 11.2. Generator functions

Generators provide another way to create iterators. A generator function resembles an ordinary function but uses `yield` to produce successive values. Calling the function creates a generator object. The body starts running on the first call to `next()`.

```python
def reverse(data):
    for index in range(len(data) - 1, -1, -1):
        yield data[index]

for char in reverse("golf"):
    print(char)
```

```text
f
l
o
g
```

Each `yield` supplies a value and suspends execution. The next call to `next()` resumes at that point with local variables and execution state intact. When the function ends, the generator automatically raises `StopIteration`. This dispenses with the explicit index attribute and the `__iter__` and `__next__` methods of `Reverse`.

A generator can retain a reading between iterations. Here the difference between successive readings gives the duration of each interval.

```python
def changes(readings):
    previous = None
    for value in readings:
        if previous is not None:
            yield value - previous
        previous = value

intervals = changes([0, 63, 127, 188])
print(next(intervals))
print(list(intervals))
```

The first request returns `63` while `previous` is still 0. The next request resumes with `previous = value`. The call to `list` obtains `64` and `61`. With fewer than two readings the generator yields no values.

<a id="section-3"></a>

## 11.3. Generator expressions

Simple generators can be written as expressions with syntax similar to list comprehensions, enclosed in parentheses. When a generator expression is the sole argument to a call, its own parentheses can be omitted. These examples compute a sum of squares, a dot product and a string's characters in reverse order.

```pycon
>>> sum(i*i for i in range(10))
285
>>> xvec = [10, 20, 30]
>>> yvec = [7, 5, 3]
>>> sum(x*y for x, y in zip(xvec, yvec))
260
>>> data = "golf"
>>> list(data[i] for i in range(len(data)-1, -1, -1))
['f', 'l', 'o', 'g']
```

The `sum` function accumulates one term at a time, so the generator need not store a list of products. A generator can be consumed only once. For repeated use, create fresh generators or keep the results in a list.

```python
errors = [-3, 1, 0, 2]
squares = (e * e for e in errors)
print(sum(squares))
print(sum(squares))
print(max(abs(e) for e in errors))
```

The first sum is `14`. Summing the exhausted iterator a second time gives `0`. The last line creates a fresh generator.

<a id="section-4"></a>

## 11.4. Combining iterators

The `map` function applies a function to successive items. The `zip` function combines one item from each of several iterables into a tuple. Both return iterators, so one can supply the input for the other.

```python
times = [8, 10, 12, 14]
raw = ["12", "16", "19"]
for hour, temp in zip(times, map(int, raw)):
    print(hour, temp)
```

The `zip` iterator stops as soon as one input runs out. With only three temperatures there is no output for 14:00. If every timestamp must have a reading, compare the lengths of the two lists before iterating. For inputs of unknown length, see [Processing a series](python-sample.en.md).
