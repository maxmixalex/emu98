# Computing a running mean and variance

[CASIO Python](python.en.md) » [Topic guides](python-howto.en.md) » Computing a running mean and variance  |  [Previous](python-roots.en.md)  |  [Next](python-transform.en.md)

## Choosing the state

For readings arriving in order with no known final count, retain the count `n`, mean `mean` and sum `m2` of squared deviations about the current mean. For each new value `x`, compute its displacement `delta` from the old mean. Move the mean by `delta / n`, with `n` including the new reading.

```python
def stats(values):
    n = 0
    mean = 0.0
    m2 = 0.0
    for x in values:
        n += 1
        delta = x - mean
        mean += delta / n
        m2 += delta * (x - mean)
    if n < 2:
        raise ValueError("need 2 values")
    return mean, m2 / (n - 1)

print(stats([2, 4, 6, 8]))
print(stats(3 for i in range(5)))
```

In the update for the sum of squares, `delta` uses the old mean and `x - mean` uses the new one. Reordering the updates changes the result. Dividing by `n - 1` gives the sample variance. For population variance divide by `n` and accept as few as one value.

## Checking the program

The first mean is 5. The squared deviations are 9, 1, 1 and 9, giving a sample variance of 20/3. The second input is constant, so its variance is zero. Test a one-item list to check the error path.

## Consuming one-shot input

The routine makes one pass over `values`. The second call supplies a generator expression that produces one value per iteration. Replace the expression with `float(input("x? ")) for i in range(5)` to read five values. An exhausted generator cannot supply the same data again.
