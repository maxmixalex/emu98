# 6. Data structures

Lists, tuples and strings are sequences, with indexing by position and slicing. Dictionaries retrieve values by key. Sets hold distinct items and support membership tests and set operations. The appropriate structure depends on the operations performed most often and whether the contents need to change.

<a id="section-1"></a>

## 6.1. List methods and stacks

A list can serve as a last-in, first-out stack. The `append` method pushes an item onto the stack. Calling `pop` without an index removes and returns the top item.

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

The call `pop(i)` removes and returns the item at index `i`. The call `remove(x)` deletes the first item equal to `x`. The `del` statement can also delete an item by index. Methods such as `insert`, `remove` and `sort` that only modify the list return `None`.

```pycon
>>> a = [3, 1, 2, 1]
>>> a.remove(1)
>>> a
[3, 2, 1]
>>> a.sort()
>>> a
[1, 2, 3]
>>> del a[0]
>>> a
[2, 3]
```

A list can also serve as a first-in, first-out queue. Appending and popping at the end are fast. Inserting or deleting at the front shifts the remaining items. For a long queue, one strategy is to advance a head index and occasionally discard the processed prefix in one slice.

<a id="section-2"></a>

## 6.2. Tuples, sequence unpacking and list comprehensions

A tuple consists of values separated by commas. The statement `t = 12345, 54321, "hello!"` packs three values into a tuple. The reverse operation, sequence unpacking, works with many iterables. Without a starred target, the number of variables on the left must match the number of items on the right.

```pycon
>>> t = 12345, 54321, "hello!"
>>> t[0]
12345
>>> x, y, z = t
>>> z
'hello!'
```

Write an empty tuple as `()`. A one-item tuple requires a trailing comma. The items of a tuple cannot be reassigned, although they can themselves be mutable objects such as lists.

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

List comprehensions commonly apply an operation to each item or select items that meet a condition. The brackets contain an expression followed by a `for` clause and zero or more additional `for` or `if` clauses. A tuple in the expression needs parentheses.

```pycon
>>> vec = [-4, -2, 0, 2, 4]
>>> [x * 2 for x in vec]
[-8, -4, 0, 4, 8]
>>> [x for x in vec if x >= 0]
[0, 2, 4]
>>> [abs(x) for x in vec]
[4, 2, 0, 2, 4]
>>> [(x, x**2) for x in range(6)]
[(0, 0), (1, 1), (2, 4), (3, 9), (4, 16), (5, 25)]
```

The clauses occur in the same order as in the corresponding loops. For example, this comprehension is equivalent to the program that follows.

```pycon
>>> [(x, y) for x in [1,2,3] for y in [3,1,4] if x != y]
[(1, 3), (1, 4), (2, 3), (2, 1), (2, 4), (3, 1), (3, 4)]
```

```python
combs = []
for x in [1, 2, 3]:
    for y in [3, 1, 4]:
        if x != y:
            combs.append((x, y))
print(combs)
```

<a id="section-3"></a>

## 6.3. Dictionaries

The main operations on a dictionary are storing a value under a key and retrieving it by that key. Keys are unique within a dictionary. Assigning to an existing key replaces its value. Use `del` to delete a key-value pair.

```pycon
>>> tel = {'jack': 4098, 'sape': 4139}
>>> tel['guido'] = 4127
>>> tel['jack']
4098
>>> del tel['sape']
>>> sorted(tel)
['guido', 'jack']
>>> 'jack' in tel
True
>>> print(tel.get('irv'))
None
```

Looking up an absent key with `d[key]` raises `KeyError`. In that case `d.get(key, default)` returns the default, which is `None` if omitted. Membership testing with `in` distinguishes an absent key from one whose value happens to be `None`.

To count occurrences, use zero as the default for a missing key. Iterating over a dictionary yields keys. Its `items()` method yields pairs of keys and values. To present a specific order, sort the keys.

```python
counts = {}
for letter in "abracadabra":
    counts[letter] = counts.get(letter, 0) + 1
for key in sorted(counts):
    print(key, counts[key])
```

<a id="section-4"></a>

## 6.4. Sets

A set is an unordered collection of distinct items. Typical uses include membership testing and removing duplicates. Sets also support union, intersection, difference and symmetric difference. Use `set()` to create an empty set, since `{}` creates an empty dictionary.

```pycon
>>> a = set("abracadabra")
>>> b = set("alacazam")
>>> sorted(a)
['a', 'b', 'c', 'd', 'r']
>>> sorted(a - b)
['b', 'd', 'r']
>>> sorted(a & b)
['a', 'c']
>>> sorted(a | b)
['a', 'b', 'c', 'd', 'l', 'm', 'r', 'z']
>>> sorted(a ^ b)
['b', 'd', 'l', 'm', 'r', 'z']
```

Sets have no positional indices. Here `sorted` displays each result in alphabetical order. The expression `a ^ b` contains the items that occur in exactly one of the two sets.

<a id="section-5"></a>

## 6.5. Nested lists

The initial expression of a list comprehension can be any expression, including another list comprehension. Here three lists of length four represent a matrix. The nested comprehension transposes its rows and columns.

```python
matrix = [
    [1, 2, 3, 4],
    [5, 6, 7, 8],
    [9, 10, 11, 12]
]
transposed = [[row[i] for row in matrix] for i in range(4)]
print(transposed)
print(list(zip(*matrix)))
```

```text
[[1, 5, 9], [2, 6, 10], [3, 7, 11], [4, 8, 12]]
[(1, 5, 9), (2, 6, 10), (3, 7, 11), (4, 8, 12)]
```

For each column index `i`, the inner comprehension selects item `i` from each row. In `zip(*matrix)` the rows are [unpacked as arguments](python-functions.en.md#section-5). Each step returns a tuple for one column. With unequal row lengths, `zip` stops at the end of the shortest row.

The expression `[[0] * 4] * 3` repeats a reference to a single row. The comprehension `[[0] * 4 for i in range(3)]` creates a separate list for each row. To copy each row of an existing matrix use `[row[:] for row in matrix]`.
