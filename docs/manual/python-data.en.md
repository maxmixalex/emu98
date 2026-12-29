# 4. Structuring data

[CASIO Python](python.en.md) » [The Python tutorial](python-tutorial.en.md) » 4. Structuring data  |  [Previous](python-decisions.en.md)  |  [Next](python-functions.en.md)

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

## 4.2. Count occurrences by key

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

## 4.3. Exercise

Change the interval width to 50. Check the groups containing 950 and 1,000. Try an empty list and decide whether to print a zero for unobserved groups.
