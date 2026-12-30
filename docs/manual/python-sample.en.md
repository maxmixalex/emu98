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

## Combining two samples

The first mean is 5. The squared deviations are 9, 1, 1 and 9, giving a sample variance of 20/3. The second input is constant, so its variance is zero. A single observation has a mean, but `n - 1` is zero and the sample variance is undefined.

| `x` | `n` | `delta` | `mean` | `m2` |
| --- | --- | --- | --- | --- |
| 2 | 1 | 2 | 2 | 0 |
| 4 | 2 | 2 | 3 | 2 |
| 6 | 3 | 3 | 4 | 8 |
| 8 | 4 | 4 | 5 | 20 |

For a first reading, the updated mean equals the reading, so the increment of `m2` is zero. For the fourth, the old mean is 4, the new mean is 5 and the increment is `4 * 3`. Adding 100 to every observation increases the mean by 100 and leaves the deviations unchanged. Multiplying each observation by 10 multiplies each deviation by 10 and hence the variance by 100.

For observations made over two days, keep a separate `(n, mean, m2)` for each day and combine the two nonempty samples. The readings 2 and 4 on the first day have mean 3 and sum of squared deviations 2. The readings 6 and 8 on the second day have mean 7 and the same sum of 2. Adding the sums gives only 4. That misses a contribution of 16 from the separation of the daily means.

```python
def merge(a, b):
    n, x, u = a
    m, y, v = b
    delta = y - x
    mean = x + delta * m / (n + m)
    m2 = u + v + delta * delta * n * m / (n + m)
    return n + m, mean, m2

n, mean, m2 = merge((2, 3, 2), (2, 7, 2))
print(n, mean, m2)  # 4 5.0 20.0
print(m2 / (n - 1))
```

The first center moves by `delta * m / (n + m)`. The second moves in the opposite direction by `delta * n / (n + m)`. Squaring the displacements, multiplying by their respective counts and adding gives the correction after `u + v` in the program. When the second group contains just one reading this reduces to the single-observation update.

<a id="section-3"></a>

## Consuming one-shot input

Each call to `input` reads one line of text. Use an empty line to mark the end of the observations and press [[key:EXE]] on its own after the last reading. This complete program makes input a generator so the same variance function can consume either keyboard input or a list.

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

try:
    print(stats(readings()))
except ValueError:
    print("Need 2 values")
```

Enter `12`, `14` and an empty line to obtain `(13.0, 2.0)`. Entering `0` records a genuine zero. Malformed lines are handled in `readings`, where `continue` returns to the prompt without advancing the count in `stats`. For fewer than two observations `stats` raises an exception for the outer caller to handle.
