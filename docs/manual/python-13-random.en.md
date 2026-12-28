# random — Generate pseudo-random numbers

[CASIO Python](python.en.md) » random — Generate pseudo-random numbers　|　[previous](python-13-math.en.md)　|　[next](python-14-plot.en.md)

The module functions share generator state. On the same implementation a fixed initial state and the same sequence of calls reproduce a sample.

## Generator state

`random.seed(n)`

Initialize the generator with integer n. This implementation requires n and raises `TypeError` if omitted.

`random.getrandbits(k)`

Return a nonnegative integer with k random bits. Values outside 1 through 32 raise `ValueError`.

## Integers and sequences

`random.randrange(stop)`

`random.randrange(start, stop[, step])`

Choose an item from the corresponding nonempty `range`. The endpoint stop is excluded.

`random.randint(a, b)`

Return a random integer n with `a <= n <= b`. Both endpoints are possible.

`random.choice(seq)`

Return one item of a nonempty sequence. An empty sequence raises `IndexError`.

## Real-valued distributions

`random.random()`

Return a floating-point number in [0, 1).

`random.uniform(a, b)`

Return a uniformly distributed floating-point value between a and b. Rounding affects endpoint inclusion.

```python
import random
random.seed(42)
a = [random.randint(1, 6) for i in range(4)]
random.seed(42)
print(a == [random.randint(1, 6) for i in range(4)])  # True
```

[CASIO Python](python.en.md) » random — Generate pseudo-random numbers　|　[previous](python-13-math.en.md)　|　[next](python-14-plot.en.md)
