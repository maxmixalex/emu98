# 11. Iterators and Generators

<a id="section-1"></a>

## 11.1. Iterators

Most container objects can be looped over using a [`for`](python-07-flow.en.md#section-2) statement.

```python
for element in [1, 2, 3]:
    print(element)
for element in (1, 2, 3):
    print(element)
for key in {'one':1, 'two':2}:
    print(key)
for char in "123":
    print(char)
```

This style of access is clear, concise and convenient. Behind the scenes `for` calls [`iter()`](python-11-builtins.en.md#api-iter) on the container. The function returns an iterator object with a method `__next__()` that provides access to successive elements. Once the elements are exhausted the method raises [`StopIteration`](python-12-types-exceptions.en.md#api-StopIteration) to terminate the loop. You can call it through the built-in function [`next()`](python-11-builtins.en.md#api-next).

```pycon
>>> s = 'abc'
>>> it = iter(s)
>>> next(it)
'a'
>>> next(it)
'b'
>>> next(it)
'c'
>>> next(it)
StopIteration
```

To add iteration to your classes, define an `__iter__()` method that returns an object with a `__next__()` method. If your class already defines `__next__()`, then `__iter__()` can simply return `self`.

```python
class Reverse:
    """Iterate over a sequence backwards."""
    def __init__(self, data):
        self.data = data
        self.index = len(data)

    def __iter__(self):
        return self

    def __next__(self):
        if self.index == 0:
            raise StopIteration
        self.index = self.index - 1
        return self.data[self.index]

rev = Reverse('spam')
for char in rev:
    print(char)
```

```text
m
a
p
s
```

<a id="section-2"></a>

## 11.2. Generators

Generators are a simple and powerful tool for creating iterators. They are written like regular functions but use [`yield`](python-06-statements.en.md#section-6) to return data. Each call to [`next()`](python-11-builtins.en.md#api-next) resumes execution where it left off, with all the data values remembered. Here is a simple example.

```python
def reverse(data):
    for index in range(len(data)-1, -1, -1):
        yield data[index]

for char in reverse('golf'):
    print(char)
```

```text
f
l
o
g
```

Anything that can be done with a generator can also be done with a class-based iterator. Generators are more compact because the `__iter__()` and `__next__()` methods are created automatically.

Local variables and execution state are also saved automatically between calls. This makes the function easier to write and much clearer than an approach relying on instance variables such as `self.index` and `self.data`.

When a generator terminates it automatically raises [`StopIteration`](python-12-types-exceptions.en.md#api-StopIteration). These features together make creating an iterator as easy as writing a regular function.

<a id="section-3"></a>

## 11.3. Generator Expressions

Simple generators can be written as expressions using the syntax of list comprehensions with parentheses in place of brackets. They work particularly well when consumed immediately by an enclosing function. They are more compact but less flexible than full generators, and tend to require less memory than equivalent list comprehensions.

```pycon
>>> sum(i*i for i in range(10))
285

>>> xvec = [10, 20, 30]
>>> yvec = [7, 5, 3]
>>> sum(x*y for x,y in zip(xvec, yvec))
260

>>> data = 'golf'
>>> list(data[i] for i in range(len(data)-1, -1, -1))
['f', 'l', 'o', 'g']
```

A generator expression supplied as the sole argument to a function does not require an additional pair of parentheses. These two forms are equivalent.

```pycon
>>> sum((i*i for i in range(10)))
285
>>> sum(i*i for i in range(10))
285
```

<a id="section-4"></a>

## 11.4. Combining Iterators

The [`map`](python-11-builtins.en.md#api-map) function applies a function to successive items. The [`zip`](python-11-builtins.en.md#api-zip) function combines one item from each of several iterables into a tuple. Both return iterators, so one can supply the input for the other.

```python
times = [8, 10, 12, 14]
raw = ["12", "16", "19"]
for hour, temp in zip(times, map(int, raw)):
    print(hour, temp)
```

The `zip` iterator stops as soon as one input runs out. With only three temperatures there is no output for 14:00. If every timestamp must have a reading, compare the lengths of the two lists before iterating. For inputs of unknown length, see [Processing a series](python-sample.en.md).
