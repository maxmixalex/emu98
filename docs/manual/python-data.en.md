# 4. Structuring data

<a id="section-1"></a>

## 4.1. Lists and tuples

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

**Keeping rejected records**　The first example tests only the lower bound with `ms >= 950`. To apply [both limits](python-decisions.en.md#section-1), split the complete records into two lists. Keeping the identifiers lets you locate each reading that needs checking.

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

<a id="section-2"></a>

## 4.2. Counting by group with a dictionary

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

<a id="section-3"></a>

## 4.3. Exercise

Change the interval width to 50. Check the groups containing 950 and 1,000. Try an empty list and decide whether to print a zero for unobserved groups.

```python
width = 50
data = [949, 950, 999, 1000, 1049, 1050]
groups = {}
for ms in data:
    lo = ms // width * width
    groups[lo] = groups.get(lo, 0) + 1
for lo in range(900, 1150, width):
    print(lo, groups.get(lo, 0))
print(sum(groups.values()) == len(data))
```

The five counts in order are `1 2 2 1 0`. A reading of 1,050 starts its own group. The last group is displayed even though `1100` is absent from the dictionary. Iterating over the fixed range gives comparable rows across runs. Iterating over `sorted(groups)` shows only occupied groups. A range that ends too early can hide a group from the display while the final check still succeeds.
