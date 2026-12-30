# 6. Data structures

A list can keep measurements in the order they arrive. Once we attach names, times or places, remembering which index means what becomes difficult. The choice of container often depends on the question most frequently asked. What arrived last? What was the highest temperature at station three today? Which stations reported on both days?

<a id="section-1"></a>

## 6.1. Using lists as stacks

Some calculations need the most recent result first. In reverse Polish notation `(4 + 5) * 3` becomes `4 5 + 3 *`. Reading from left to right, store numbers as they arrive. For each operator take the last two numbers, combine them and put the result back. A collection with this last-in, first-out behaviour is called a stack.

```python
stack = []
for token in "4 5 + 3 *".split():
    if token in ("+", "*"):
        b = stack.pop()
        a = stack.pop()
        if token == "+":
            stack.append(a + b)
        else:
            stack.append(a * b)
    else:
        stack.append(int(token))
print(stack.pop())
```

The method `append` adds to the end and `pop` removes and returns the last item. Addition leaves just 9 on the stack. Reading 3 makes it `[9, 3]`. Multiplication leaves a single value, 27. Operand order matters if you extend this to subtraction or division. The first value off the stack, `b`, goes on the right.

<a id="section-2"></a>

## 6.2. Tuples, unpacking and comprehensions

Store the run number and elapsed time as a pair in a tuple. Keep a list of these rows in acquisition order. The `append` method changes the list in place. Each iteration unpacks one row into two names.

```python
rows = [(1, 1010), (2, 945), (3, 1020)]
rows.append((4, 970))
times = [ms for run, ms in rows if ms >= 950]
print(rows[-1])
print(times)
```

The results are `(4, 970)` and `[1010, 1020, 970]`. A comprehension creates a new list. Use `sorted(times)` to keep acquisition order intact. Calling `times.sort()` changes the list itself.

A list index identifies a position, while a run number belongs to the measurement. Sorting by duration changes the position of a row. Keeping the run number in the tuple lets you identify the slowest run even after sorting.

```python
rows = [(1, 1010), (2, 945), (3, 1020), (4, 970)]
ordered = sorted(rows, key=lambda row: row[1])
run, ms = ordered[-1]
print(run, ms)
print(rows[0], ordered[0])
```

The key function selects the second field for comparisons. The last element is still the complete pair `(3, 1020)`. To find only that record, `max(rows, key=lambda row: row[1])` needs a single pass and no sorted list. For empty input test `if rows:` before selecting an element.

**Keeping rejected records**　The first example tests only the lower bound with `ms >= 950`. To apply [both limits](python-decisions.en.md#section-5), split the complete records into two lists. Keeping the identifiers lets you locate each reading that needs checking.

```text
>>> rows = [(1, 1010), (2, 945), (3, 1020), (4, 970)]
>>> good = [r for r in rows if 950 <= r[1] <= 1050]
>>> bad = [r for r in rows if not 950 <= r[1] <= 1050]
>>> bad
[(2, 945)]
>>> len(good) + len(bad) == len(rows)
True
```

`r` denotes the whole row and `r[1]` the duration. Both comprehensions keep `r`, preserving two fields on every result. Append `(5, 1090)` to `rows` and evaluate both comprehensions again to see record 5 in `bad`. Appending to `rows` alone leaves the previously computed lists unchanged.

<a id="section-3"></a>

## 6.3. Grouping data with dictionaries

Group readings in intervals of 100 milliseconds. A dictionary maps the lower endpoint of each interval to its count. The second argument to `get` supplies the initial count for a missing key.

```python
counts = {}
for ms in [1010, 945, 1020, 970, 1000]:
    start = ms // 100 * 100
    counts[start] = counts.get(start, 0) + 1
for start in sorted(counts):
    print(start, counts[start])
```

This prints `900 2` followed by `1000 3`. Iterating over a dictionary yields keys. Explicit sorting gives a predictable display order.

To retain run identifiers within each group, associate a list with each key. `groups.setdefault(start, [])` creates an entry on the first encounter with a key and returns the stored list on subsequent calls. Calling `append(run)` on it preserves the order of acquisition.

```text
>>> groups = {}
>>> groups.setdefault(1000, []).append(1)
>>> groups.setdefault(900, []).append(2)
>>> groups.setdefault(1000, []).append(3)
>>> groups[1000]
[1, 3]
>>> len(groups[900])
1
```

A dictionary looks up a key where a list looks up a position. The expression `groups[900]` selects the group labelled 900. It requires no preceding 900 entries. Use `for start, runs in groups.items():` to visit both keys and values, or sort the keys first when order matters.

<a id="section-4"></a>

## 6.4. Sets and membership

Sometimes all that matters is whether a name has occurred. A set contains distinct items and supports union, intersection and difference. The spelling for an empty set is `set()` because `{}` already denotes an empty dictionary.

```python
monday = {"Bay", "Hill", "Town"}
tuesday = {"Bay", "Town", "Farm"}
print(sorted(monday & tuesday))
print(sorted(monday - tuesday))
print("Hill" in tuesday)
```

Bay and Town reported on both days. Hill appears only on Monday. The calls to `sorted` turn results into lists ordered by name. A set has no first position. To count how often each station reported we would need the original records, as a set keeps each name only once.

<a id="section-5"></a>

## 6.5. Nested lists

For a rectangular table, each element of the outer list can be a row. The comprehension below builds a fresh row at every pass. Assigning to `table[1][2]` changes only the third column of the second row.

```python
table = [[0] * 3 for i in range(2)]
table[1][2] = 7
print(table)
columns = [[row[j] for row in table] for j in range(3)]
print(columns)
```

The outer part of the second comprehension visits column indices. The inner part selects the corresponding entry from each row, so `columns[2]` is `[0, 7]`. Starting with `[[0] * 3] * 2` would instead put references to a single row in both positions. An assignment through either position would show up in both.
