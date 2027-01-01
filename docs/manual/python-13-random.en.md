# random - Generate pseudo-random numbers

This module implements pseudo-random number generators for various distributions.

For integers, there is uniform selection from a range. For sequences, there is uniform selection of a random element. On the real line, there are functions to sample a uniform distribution over a given interval.

The basic function `random()` generates a random float uniformly in the half-open range `0.0 <= X < 1.0`. On the calculator, these functions accept positional arguments and share the same generator state.

| Category | Functions and constants |
| --- | --- |
| Generator state | [`seed`](python-13-random.en.md#api-random.seed)　[`getrandbits`](python-13-random.en.md#api-random.getrandbits) |
| Integers and sequences | [`randrange`](python-13-random.en.md#api-random.randrange)　[`randint`](python-13-random.en.md#api-random.randint)　[`choice`](python-13-random.en.md#api-random.choice) |
| Real-valued distributions | [`random`](python-13-random.en.md#api-random.random)　[`uniform`](python-13-random.en.md#api-random.uniform) |

<a id="section-1"></a>

## Generator state

<a id="api-random.seed"></a>

`random.seed(n)`

Initialize the generator with the required integer `n` and return `None`. On the same implementation, reusing a seed and making the same calls in the same order reproduces a sample. Seed once before sampling. Reseeding with the same value in a loop repeats the first item of the sequence.

```python
import random
random.seed(17)
first = random.randrange(100)
random.seed(17)
print(random.randrange(100) == first)  # True
```

<a id="api-random.getrandbits"></a>

`random.getrandbits(k)`

Return a nonnegative integer with k random bits. Values outside 1 through 32 raise `ValueError`. The result n satisfies `0 <= n < 2 ** k`. Leading zero bits are allowed. For example, `random.getrandbits(3)` returns an integer between 0 and 7. The following example reads three switch states from the same number, starting with the least significant bit.

```python
import random
n = random.getrandbits(3)
print(n)
print([n >> i & 1 for i in range(3)])
```

A second module importing `random` draws from the same generator. Even selecting a random symbol for a plot can change the sequence of subsequent observations. To compare two algorithms using identical observations, generate a short sample once or restart the generator before producing the second sequence of observations. Draw the observations separately from any random choices made inside the algorithms.

<a id="section-2"></a>

## Integers and sequences

<a id="api-random.randrange"></a>

`random.randrange(stop)`

Choose an integer from `range(stop)` at random. The upper bound is excluded. Supply a positive integer. A zero or negative stop raises `ValueError`. `randrange(6)` can return any value from 0 through 5.

`random.randrange(start, stop[, step])`

Choose an item from the corresponding nonempty `range`. The endpoint stop is excluded. Supply integer arguments. With one argument, start defaults to 0. The default step is 1. A positive step requires `start < stop`, and a negative step requires `start > stop`. See the built-in [range](python-11-builtins.en.md#api-range) type.

An empty candidate sequence raises `ValueError`. Even an integral floating-point argument as in `random.randrange(1.0, 5)` raises `TypeError`.

<a id="api-random.randint"></a>

`random.randint(a, b)`

Return a random integer `N` such that `a <= N <= b`, equivalent to `randrange(a, b + 1)`. Both endpoints are included. If `a == b`, that integer is the only possible result. Use `random.randint(1, 6)` for a six-sided die.

<a id="api-random.choice"></a>

`random.choice(seq)`

Return a random element from the nonempty sequence `seq`. An empty sequence raises `IndexError`. The function samples positions and leaves the sequence unchanged. In `['A', 'A', 'B']` two positions contain `'A'`, so its probability is 2/3.

To choose among outcomes with integer weights, draw one index in the combined interval and compare it with cumulative bounds. With weights 2, 3 and 1, indices 0 and 1 represent the first outcome, indices 2 through 4 the second, and index 5 the third. This avoids constructing a list with repeated entries.

```python
import random

def choose():
    n = random.randrange(6)
    if n < 2:
        return "A"
    if n < 5:
        return "B"
    return "C"

random.seed(17)
print([choose() for i in range(6)])
```

Each draw is independent of the counts already observed. Six draws can therefore include the same label six times. To obtain exactly two A labels, three B labels and one C label in arbitrary order, draw all six positions without replacement.

<a id="section-3"></a>

## Real-valued distributions

<a id="api-random.random"></a>

`random.random()`

Return the next random floating-point number in the range `0.0 <= X < 1.0`. The test `random.random() < p` simulates an event with probability `p` for `0 <= p <= 1`. The strict inequality makes the event impossible at 0 and certain at 1.

<a id="api-random.uniform"></a>

`random.uniform(a, b)`

Return a random floating-point number uniformly distributed between `a` and `b`. Whether the endpoint `b` can be returned depends on rounding in the floating-point calculation `a + (b - a) * random()`.

For example, `x + random.uniform(-0.5, 0.5)` adds uniform noise of amplitude 0.5 to a reading x. Use `randint` for equally likely integer results. Rounding a uniform real number to the nearest integer generally gives the end integers only half the interval width of the interior ones.

```python
import random

values = [12, 15, 14]
for x in values:
    print(x + random.uniform(-0.5, 0.5))
```

<a id="section-4"></a>

## Common intervals

| Call | Possible results |
| --- | --- |
| `random.randrange(3)` | 0, 1, 2 |
| `random.randrange(1, 8, 2)` | 1, 3, 5, 7 |
| `random.randrange(6, 0, -2)` | 6, 4, 2 |
| `random.randint(2, 3)` | 2, 3 |

A zero step or an empty range raises `ValueError`. Using `randint(0, len(s))` for an index can produce the length itself. Use `randrange(len(s))` or choose an element directly with `choice(s)`.

| Call | Result | Explanation |
| --- | --- | --- |
| `random.randrange(5, 6)` | `5` | Only the start value is in range |
| `random.randrange(5, 5)` | `ValueError` | The bounds coincide |
| `random.randrange(1, 5, -1)` | `ValueError` | The step points away from the stop value |
| `random.choice([])` | `IndexError` | There is no position to select |
| `random.getrandbits(0)` | `ValueError` | At least one bit is required |

<a id="section-5"></a>

## Example - Sampling without replacement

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

After `i` iterations, `len(pool) == len(values) - i` for a sequence input. The remaining entries are exactly the positions still eligible for a draw, though their order may have changed. Taking the last element to fill the selected slot eliminates the need to shift the entire suffix. If the chosen position was already the last one, the assignment simply writes it back before popping it.

With `n == 0` the loop runs zero times and the result is empty. With `n == len(pool)` every original position appears once. The check for a negative or excessive size occurs before any random draw, so an invalid request does not advance the generator.

<a id="section-6"></a>

## Example - Counting outcomes

The following example rolls a die 120 times. It stores six counters and subtracts one from the face value to obtain the list index.

```python
import random
random.seed(12)
counts = [0] * 6
for i in range(120):
    face = random.randint(1, 6)
    counts[face - 1] += 1
print(counts)
print(sum(counts))  # 120
```

For independent throws of a fair die, the count of ones has a binomial distribution. Its mean is `120 / 6`, or 20, and its variance is `120 * (1/6) * (5/6)`, giving a standard deviation of about 4.08. Counts of 16 for one face and 24 for another in a single run are consistent with this scale of fluctuation.

The six counts sum to 120, so they are dependent. Estimate the probability of a face by dividing its count by the number of throws. For the distribution of the sum of two dice, make two calls to `randint(1, 6)` per round and use the sum minus 2 as the index. That takes 11 counters. A sum of 7 has six ordered outcomes while 2 and 12 have one apiece, giving a nonuniform distribution.
