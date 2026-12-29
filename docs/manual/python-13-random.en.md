# Pseudo-random numbers (random)

[CASIO Python](python.en.md) » [Library reference](python-library.en.md) » [Mathematics and random numbers](python-numeric.en.md) » Pseudo-random numbers (random)  |  [Previous](python-13-math.en.md)  |  [Next](python-graphics.en.md)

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

## Common intervals

| Call | Possible results |
| --- | --- |
| `random.randrange(3)` | 0, 1, 2 |
| `random.randrange(1, 8, 2)` | 1, 3, 5, 7 |
| `random.randrange(6, 0, -2)` | 6, 4, 2 |
| `random.randint(2, 3)` | 2, 3 |

A zero step or an empty range raises `ValueError`. Using `randint(0, len(s))` for an index can produce the length itself. Use `randrange(len(s))` or choose an element directly with `choice(s)`.

## Sampling without replacement

At each step choose a position and fill it with the last remaining item. The next draw has one fewer candidate. The algorithm copies the sequence once and leaves the caller’s list unchanged.

```python
import random

def draw(values, n):
    pool = list(values)
    if n < 0 or n > len(pool):
        raise ValueError("sample size")
    picked = []
    for i in range(n):
        j = random.randrange(len(pool))
        picked.append(pool[j])
        pool[j] = pool[-1]
        pool.pop()
    return picked

random.seed(42)
print(draw(range(1, 11), 3))
```

Sampling without replacement concerns positions in the original sequence. Equal values may still be drawn if they occur at several positions. To reproduce an experiment, preserve the input order and sequence of random calls as well as the seed.
