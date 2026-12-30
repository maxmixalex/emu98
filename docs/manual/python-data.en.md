# 6. Data Structures

This chapter covers some things you have already seen in more detail and adds a few new ones.

<a id="section-1"></a>

## 6.1. More on Lists

List objects provide several additional methods.

`list.append(value)`  Append an item to the end. Similar to `a[len(a):] = [x]`.

`list.extend(iterable)`  Extend the list with all items from the iterable.

`list.insert(index, value)`  Insert an item before a given index. The call `a.insert(0, x)` inserts an item at the front.

`list.remove(value)`  Remove the first item equal to the given value. Raise [`ValueError`](python-12-types-exceptions.en.md#api-ValueError) if no such item exists.

`list.pop(index=-1)`  Remove and return the item at a given position, by default the last. An invalid index raises [`IndexError`](python-12-types-exceptions.en.md#api-IndexError).

[`list.clear()`](python-12-methods.en.md#api-list.clear)  Remove all items, as in `del a[:]`.

`list.index(value[, start[, stop]])`  Return the zero-based index of the first occurrence of the value, raising `ValueError` if absent.

`list.count(value)`  Return the number of occurrences of the value.

`list.sort(*, key=None, reverse=False)`  Sort the items in place.

[`list.reverse()`](python-12-methods.en.md#api-list.reverse)  Reverse the items in place.

[`list.copy()`](python-12-methods.en.md#api-list.copy)  Return a shallow copy, as in `a[:]`.

Here are examples using most of these methods.

```pycon
>>> fruits = ['orange', 'apple', 'pear', 'banana', 'kiwi', 'apple', 'banana']
>>> fruits.count('apple')
2
>>> fruits.count('tangerine')
0
>>> fruits.index('banana')
3
>>> fruits.index('banana', 4)
6
>>> fruits.reverse()
>>> fruits
['banana', 'apple', 'kiwi', 'banana', 'pear', 'apple', 'orange']
>>> fruits.append('grape')
>>> fruits
['banana', 'apple', 'kiwi', 'banana', 'pear', 'apple', 'orange', 'grape']
>>> fruits.sort()
>>> fruits
['apple', 'apple', 'banana', 'banana', 'grape', 'kiwi', 'orange', 'pear']
>>> fruits.pop()
'pear'
```

Methods such as `insert`, `remove` and `sort` that only modify the list have no return value printed. They return [`None`](python-12-constants.en.md#api-None).[^1] This is a design principle for mutable data structures in Python.

Not all data can be sorted. For example, `[None, "hello", 10]` cannot be sorted, since integers and strings cannot be compared and `None` cannot be ordered relative to either. Some types have no ordering, so `3+4j < 5+7j` is also invalid.

<a id="section-2"></a>

## 6.2. Using Lists as Stacks and Queues

A list can serve as a stack in which the last element added is the first retrieved. Use `append()` to add an item on top and `pop()` without an index to retrieve it.

```pycon
>>> stack = [3, 4, 5]
>>> stack.append(6)
>>> stack.append(7)
>>> stack
[3, 4, 5, 6, 7]
>>> stack.pop()
7
>>> stack
[3, 4, 5, 6]
>>> stack.pop()
6
>>> stack.pop()
5
>>> stack
[3, 4]
```

A list can also serve as a queue, where the first element added is the first retrieved. Appends and pops from the end are fast. Inserting or removing at the beginning is slow because the other elements have to move.

```pycon
>>> queue = ['Eric', 'John', 'Michael']
>>> queue.append('Terry')
>>> queue.append('Graham')
>>> queue.pop(0)
'Eric'
>>> queue.pop(0)
'John'
>>> queue
['Michael', 'Terry', 'Graham']
```

<a id="section-3"></a>

## 6.3. List Comprehensions

List comprehensions are a concise way to create lists. Typical uses include computing a value for each member of a sequence or iterable and selecting a subsequence whose elements satisfy a condition.

For example, here is a list of squares.

```python
squares = []
for x in range(10):
    squares.append(x**2)
print(squares)
```

```text
[0, 1, 4, 9, 16, 25, 36, 49, 64, 81]
```

The loop creates or overwrites the variable `x`, which still exists afterwards. The same list can be calculated without this side effect.

```python
squares = [x**2 for x in range(10)]
```

A list comprehension consists of an expression followed by a [`for`](python-07-flow.en.md#section-2) clause and zero or more `for` or [`if`](python-07-flow.en.md#section-1) clauses, enclosed in square brackets. The result is a new list obtained by evaluating the expression in the context of those clauses.

```pycon
>>> [(x, y) for x in [1,2,3] for y in [3,1,4] if x != y]
[(1, 3), (1, 4), (2, 3), (2, 1), (2, 4), (3, 1), (3, 4)]
```

This is equivalent to

```python
combs = []
for x in [1,2,3]:
    for y in [3,1,4]:
        if x != y:
            combs.append((x, y))
print(combs)
```

```text
[(1, 3), (1, 4), (2, 3), (2, 1), (2, 4), (3, 1), (3, 4)]
```

Note the identical order of the `for` and `if` statements in these two forms.

If the expression is a tuple, as in `(x, y)`, it must be parenthesised.

```pycon
>>> vec = [-4, -2, 0, 2, 4]
>>> [x*2 for x in vec]
[-8, -4, 0, 4, 8]
>>> [x for x in vec if x >= 0]
[0, 2, 4]
>>> [abs(x) for x in vec]
[4, 2, 0, 2, 4]
>>> freshfruit = ['  banana', '  loganberry ', 'passion fruit  ']
>>> [weapon.strip() for weapon in freshfruit]
['banana', 'loganberry', 'passion fruit']
>>> [(x, x**2) for x in range(6)]
[(0, 0), (1, 1), (2, 4), (3, 9), (4, 16), (5, 25)]
>>> vec = [[1,2,3], [4,5,6], [7,8,9]]
>>> [num for elem in vec for num in elem]
[1, 2, 3, 4, 5, 6, 7, 8, 9]
```

List comprehensions can contain complex expressions and nested functions.

```pycon
>>> from math import pi
>>> [str(round(pi, i)) for i in range(1, 6)]
['3.1', '3.14', '3.142', '3.1416', '3.14159']
```

<a id="section-4"></a>

## 6.4. Nested List Comprehensions

The initial expression in a comprehension can be any expression, including another comprehension.

Consider this three-by-four matrix represented by a list of three lists of length four.

```pycon
>>> matrix = [
...     [1, 2, 3, 4],
...     [5, 6, 7, 8],
...     [9, 10, 11, 12],
... ]
```

This list comprehension transposes rows and columns.

```pycon
>>> [[row[i] for row in matrix] for i in range(4)]
[[1, 5, 9], [2, 6, 10], [3, 7, 11], [4, 8, 12]]
```

The nested list comprehension is evaluated in the context of the [`for`](python-07-flow.en.md#section-2) that follows it. The result is the same as in this loop.

```pycon
>>> transposed = []
>>> for i in range(4):
...     transposed.append([row[i] for row in matrix])
...
>>> transposed
[[1, 5, 9], [2, 6, 10], [3, 7, 11], [4, 8, 12]]
```

In turn, that is equivalent to the following.

```pycon
>>> transposed = []
>>> for i in range(4):
...     transposed_row = []
...     for row in matrix:
...         transposed_row.append(row[i])
...     transposed.append(transposed_row)
...
>>> transposed
[[1, 5, 9], [2, 6, 10], [3, 7, 11], [4, 8, 12]]
```

In practice a built-in function is often preferable to a complex loop. Here [`zip()`](python-11-builtins.en.md#api-zip) does the job.

```pycon
>>> list(zip(*matrix))
[(1, 5, 9), (2, 6, 10), (3, 7, 11), (4, 8, 12)]
```

See [Unpacking Argument Lists](python-functions.en.md#section-5) for the asterisk in this line.

<a id="section-5"></a>

## 6.5. The del Statement

The [`del`](python-06-statements.en.md#section-3) statement removes an item by index rather than by value. It can also remove slices or clear the whole list.

```pycon
>>> a = [-1, 1, 66.25, 333, 333, 1234.5]
>>> del a[0]
>>> a
[1, 66.25, 333, 333, 1234.5]
>>> del a[2:4]
>>> a
[1, 66.25, 1234.5]
>>> del a[:]
>>> a
[]
```

It can also delete an entire variable.

```pycon
>>> del a
```

Referring to `a` after this point is an error until another value is assigned to it.

<a id="section-6"></a>

## 6.6. Tuples and Sequences

Lists and strings have many common properties, including indexing and slicing. Both are sequence types. Another standard sequence type is the tuple.

A tuple consists of a number of values separated by commas.

```pycon
>>> t = 12345, 54321, 'hello!'
>>> t[0]
12345
>>> t
(12345, 54321, 'hello!')
>>> u = t, (1, 2, 3, 4, 5)
>>> u
((12345, 54321, 'hello!'), (1, 2, 3, 4, 5))
>>> t[0] = 88888
TypeError: 'tuple' object does not support item assignment
>>> v = ([1, 2, 3], [3, 2, 1])
>>> v
([1, 2, 3], [3, 2, 1])
```

On output tuples are always enclosed in parentheses so that nested tuples are interpreted correctly. On input parentheses are optional in many contexts. Tuple items cannot be assigned, but a tuple may contain mutable objects.

The empty tuple is written as a pair of parentheses. A tuple containing exactly one item is written with a trailing comma. Parentheses alone do not suffice.

```pycon
>>> empty = ()
>>> singleton = 'hello',
>>> len(empty)
0
>>> len(singleton)
1
>>> singleton
('hello',)
```

The statement `t = 12345, 54321, "hello!"` is an example of tuple packing. The reverse operation also works.

```pycon
>>> x, y, z = t
```

Sequence unpacking works for any sequence on the right. It requires as many variables on the left as there are elements on the right. Multiple assignment combines tuple packing and sequence unpacking.

<a id="section-7"></a>

## 6.7. Sets

A set is an unordered collection with no duplicate elements. It supports membership testing, removing duplicates, union, intersection, difference and symmetric difference.

Use braces or [`set()`](python-11-builtins.en.md#api-set) to create a set. An empty set must be written as `set()` because `{}` creates an empty dictionary.

The iteration or display order of a set can differ from what you expect.

Here are some examples.

```pycon
>>> basket = {'apple', 'orange', 'apple', 'pear', 'orange', 'banana'}
>>> print(basket)
{'orange', 'banana', 'pear', 'apple'}
>>> 'orange' in basket
True
>>> 'crabgrass' in basket
False

>>> a = set('abracadabra')
>>> b = set('alacazam')
>>> a
{'a', 'r', 'b', 'c', 'd'}
>>> a - b
{'r', 'd', 'b'}
>>> a | b
{'a', 'c', 'r', 'd', 'b', 'm', 'z', 'l'}
>>> a & b
{'a', 'c'}
>>> a ^ b
{'r', 'd', 'b', 'm', 'z', 'l'}
```

Set comprehensions are supported too.

```pycon
>>> a = {x for x in 'abracadabra' if x not in 'abc'}
>>> a
{'r', 'd'}
```

<a id="section-8"></a>

## 6.8. Dictionaries

Another useful built-in data type is the dictionary. Sequences are indexed by consecutive integers, while dictionaries are indexed by keys. Strings and numbers work as keys, as do tuples containing only strings, numbers or other such tuples. A list cannot serve as a key because it can be changed in place.

Think of a dictionary as a set of key and value pairs, with unique keys. A pair of braces creates an empty dictionary. A comma-separated list of pairs inside braces supplies initial items.

The main operations store values under keys and extract them by key. Use [`del`](python-06-statements.en.md#section-3) to remove a pair. Storing a new value under an existing key replaces the old value.

Extracting a missing key with `d[key]` raises [`KeyError`](python-12-types-exceptions.en.md#api-KeyError). Use `get()` to return [`None`](python-12-constants.en.md#api-None) or a specified default instead.

Use `in` to test whether a key is present. To list the keys in sorted order use `sorted(d)`.

```pycon
>>> tel = {'jack': 4098, 'sape': 4139}
>>> tel['guido'] = 4127
>>> tel['jack']
4098
>>> tel['irv']
KeyError: 'irv'
>>> print(tel.get('irv'))
None
>>> del tel['sape']
>>> tel['irv'] = 4127
>>> sorted(tel)
['guido', 'irv', 'jack']
>>> 'guido' in tel
True
>>> 'jack' not in tel
False
```

The [`dict()`](python-11-builtins.en.md#api-dict) constructor builds a dictionary directly from a sequence of pairs.

```pycon
>>> dict([('sape', 4139), ('guido', 4127), ('jack', 4098)])
{'guido': 4127, 'sape': 4139, 'jack': 4098}
```

Dictionary comprehensions can create dictionaries from arbitrary key and value expressions.

```pycon
>>> {x: x**2 for x in (2, 4, 6)}
{4: 16, 2: 4, 6: 36}
```

When the keys are simple strings, keyword arguments are sometimes convenient.

```pycon
>>> dict(sape=4139, guido=4127, jack=4098)
{'guido': 4127, 'sape': 4139, 'jack': 4098}
```

<a id="section-9"></a>

## 6.9. Looping Techniques

When looping through a dictionary, the `items()` method retrieves the key and value together. A calculator dictionary does not guarantee insertion order, so the two lines may appear in either order.

```python
knights = {'gallahad': 'the pure', 'robin': 'the brave'}
for k, v in knights.items():
    print(k, v)
```

```text
robin the brave
gallahad the pure
```

To loop over two or more sequences in parallel, pair their entries using [`zip()`](python-11-builtins.en.md#api-zip).

```python
questions = ['name', 'quest', 'favorite color']
answers = ['lancelot', 'the holy grail', 'blue']
for q, a in zip(questions, answers):
    print('What is your {0}?  It is {1}.'.format(q, a))
```

```text
What is your name?  It is lancelot.
What is your quest?  It is the holy grail.
What is your favorite color?  It is blue.
```

Use [`sorted()`](python-11-builtins.en.md#api-sorted) to loop in sorted order without altering the original sequence.

```python
basket = ['apple', 'orange', 'apple', 'pear', 'orange', 'banana']
for i in sorted(basket):
    print(i)
```

```text
apple
apple
banana
orange
orange
pear
```

<a id="section-10"></a>

## 6.10. More on Conditions

Conditions in [`while`](python-07-flow.en.md#section-2) and [`if`](python-07-flow.en.md#section-1) can use arbitrary expressions.

The comparison operators `in` and `not in` test membership. The operators `is` and `is not` compare object identity.

Comparisons can be chained. For example, `a < b == c` tests whether `a` is less than `b` and `b` equals `c`.

Combine comparisons with `and` and `or`. Negate a comparison with `not`. Among these three operators `not` has the highest priority and `or` the lowest.

The Boolean operators `and` and `or` short-circuit. Arguments are evaluated from left to right and evaluation stops as soon as the outcome is determined. The value returned is the last argument evaluated.

The result of a Boolean expression can be assigned to a variable.

```pycon
>>> string1, string2, string3 = '', 'Trondheim', 'Hammer Dance'
>>> non_null = string1 or string2 or string3
>>> non_null
'Trondheim'
```

<a id="section-11"></a>

## 6.11. Comparing Sequences

Sequences of a given type can be compared lexicographically. Compare the first items. If they differ, their ordering determines the outcome. Otherwise compare the second items, and continue. If one sequence is an initial subsequence of the other it comes first. Nested sequences are compared recursively. The calculator compares strings byte by byte.

```text
(1, 2, 3)              < (1, 2, 4)
[1, 2, 3]              < [1, 2, 4]
'ABC' < 'C' < 'Pascal' < 'Python'
(1, 2, 3, 4)           < (1, 2, 4)
(1, 2)                 < (1, 2, -1)
(1, 2, 3)             == (1.0, 2.0, 3.0)
(1, 2, ('aa', 'ab'))   < (1, 2, ('abc', 'a'), 4)
```

**Footnotes**

[^1]: Some languages return the modified object so that methods can be chained. In Python, use separate calls to `a.sort()` and `a.reverse()` to sort a list and then reverse it.
