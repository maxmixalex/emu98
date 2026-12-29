# 5. Functions and modules

[CASIO Python](python.en.md) » [The Python tutorial](python-tutorial.en.md) » 5. Functions and modules  |  [Previous](python-data.en.md)  |  [Next](python-draw.en.md)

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

## 5.2. Import the calculation

Save the function from `def` through `return None` as `stats1.py`. Move its tests to a different file so importing it does not run them. This program imports `stats1` from the same directory.

```python
from stats1 import mean
answer = mean([980, 1000, 1020])
if answer is not None:
    print(answer)
```

Run the caller from the file list. For `ImportError`, check the files are together and omit the extension in the import. If an old result persists, leave the shell, save both files and start the caller again.

## 5.3. Exercise

Add a parameter `offset=0` and apply it to each reading before checking the limits. Keep `values` intact. Test zero readings, no accepted readings and one accepted reading.
