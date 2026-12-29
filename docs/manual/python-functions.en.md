# 5. Functions and modules

<a id="section-1"></a>

## 5.1. Name a calculation

Package filtering and averaging in a function. The caller can choose the interval. Return `None` for an empty selection so a valid mean of zero remains distinguishable.

```python
def mean(data, low=950, high=1050):
    total = 0
    count = 0
    for x in data:
        if low <= x <= high:
            total += x
            count += 1
    if count:
        return total / count
    return None

values = [1010, 945, 1020, 970]
print(mean(values))
print(mean(values, high=1000))
print(mean(values, 1, 10))
```

The calls produce 1,000, 970 and `None`. The second supplies just the upper bound, retaining the default lower bound. Each call starts with fresh `total` and `count` variables.

<a id="section-2"></a>

## 5.2. Import the calculation

Save the function from `def` through `return None` as `stats1.py`. Move its tests to a different file so importing it does not run them. This program imports `stats1` from the same directory.

```python
from stats1 import mean
answer = mean([980, 1000, 1020])
if answer is not None:
    print(answer)
```

Run the caller from the file list. For `ImportError`, check the files are together and omit the extension in the import. If an old result persists, leave the shell, save both files and start the caller again.

`import stats1` binds the module itself. The call then reads `stats1.mean(values)`. This form keeps the source of each function visible and lets two modules export the same name. With `from stats1 import mean`, assigning a number to `mean` replaces the imported reference in the caller. A later `mean(values)` then raises `TypeError`.

<a id="section-3"></a>

## 5.3. Exercise

Add a parameter `offset=0` and apply it to each reading before checking the limits. Keep `values` intact. Test zero readings, no accepted readings and one accepted reading.

```python
def mean(data, low=950, high=1050, offset=0):
    total = count = 0
    for raw in data:
        ms = raw + offset
        if low <= ms <= high:
            total += ms
            count += 1
    if count == 0:
        return None
    return total / count

values = [945, 1048]
print(mean(values, offset=5))
print(values)
print(mean([]) is None)
print(mean([0], low=0))
```

A correction of 5 moves 945 onto the lower boundary and 1,048 beyond the upper boundary. Only 950 contributes to the mean. Correcting the final mean instead would have kept the wrong observation. The second output shows the original pair of readings. The last two calls distinguish missing data from a measured zero.

Add an explicit check for `low > high` at the start of the function if a reversed interval indicates a programming error. Raising `ValueError("limits")` there keeps a bad interval distinct from a valid interval containing no observations.
