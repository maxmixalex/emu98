# Computing a running mean and variance

<a id="section-1"></a>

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

To see the correction term, let `a` denote the previous mean and `b` the updated mean. The first `n - 1` deviations from `a` sum to zero. Replacing their center by `b` adds `(n - 1) * (b - a)**2` to their sum of squares. The new observation adds `(x - b)**2`. Since `b - a == (x - a) / n` in exact arithmetic, the combined increment reduces to `(x - a) * (x - b)`.

This form avoids subtracting two large, nearly equal totals when readings cluster around a large offset. Storing only the state also avoids a second pass over the input.

<a id="section-2"></a>

## Checking the program

The first mean is 5. The squared deviations are 9, 1, 1 and 9, giving a sample variance of 20/3. The second input is constant, so its variance is zero. Test a one-item list to check the error path.

| `x` | `n` | `delta` | `mean` | `m2` |
| --- | --- | --- | --- | --- |
| 2 | 1 | 2 | 2 | 0 |
| 4 | 2 | 2 | 3 | 2 |
| 6 | 3 | 3 | 4 | 8 |
| 8 | 4 | 4 | 5 | 20 |

For a first reading, the updated mean equals that reading, so the increment of `m2` is zero. For the fourth reading, the old mean is 4, the new mean is 5 and the increment is `4 * 3`. Adding 100 to every input should increase the returned mean by 100 and leave the variance unchanged. Multiplying each reading by 10 should multiply the variance by 100.

<a id="section-3"></a>

## Consuming one-shot input

The routine makes one pass over `values`. The second call supplies a generator expression that produces one value per iteration. Replace the expression with `float(input("x? ")) for i in range(5)` to read five values. An exhausted generator cannot supply the same data again.

A sentinel can terminate a sample of unknown size. The generator below skips malformed input and does not yield anything for the terminating line. Save it in the same file as `stats`, replacing the two test calls with the final `try` statement.

```python
def readings():
    while True:
        line = input("x? ")
        if line == "":
            return
        try:
            x = float(line)
        except ValueError:
            print("Number?")
            continue
        yield x

try:
    print(stats(readings()))
except ValueError:
    print("Need 2 values")
```

The conversion handler consumes malformed input. Only successfully converted readings enter the count. An empty line after a single valid value therefore reaches the sample-size check.
