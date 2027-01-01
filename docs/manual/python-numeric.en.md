# Numeric and Mathematical Modules

The modules described in this chapter provide numeric and math-related functions and data types. The [`math`](python-13-math.en.md) module contains various mathematical functions for floating-point numbers. The [`random`](python-13-random.en.md) module provides functions for generating pseudo-random numbers and sampling from sequences.

- [math - Mathematical functions](python-13-math.en.md)
  - [Floating-point arithmetic](python-13-math.en.md#section-1)
  - [Power and logarithmic functions](python-13-math.en.md#section-2)
  - [Trigonometric functions](python-13-math.en.md#section-3)
  - [Hyperbolic functions](python-13-math.en.md#section-4)
  - [Constants](python-13-math.en.md#section-5)
  - [Domains and errors](python-13-math.en.md#section-6)
  - [Example - Resolving a vector into components](python-13-math.en.md#section-7)
- [random - Generate pseudo-random numbers](python-13-random.en.md)
  - [Generator state](python-13-random.en.md#section-1)
  - [Integers and sequences](python-13-random.en.md#section-2)
  - [Real-valued distributions](python-13-random.en.md#section-3)
  - [Common intervals](python-13-random.en.md#section-4)
  - [Example - Sampling without replacement](python-13-random.en.md#section-5)
  - [Example - Counting outcomes](python-13-random.en.md#section-6)

<a id="section-1"></a>

## Choosing an operation

| Task | Interface | Notes |
| --- | --- | --- |
| Square root of a nonnegative real | `math.sqrt(x)` | Negative values are outside its domain |
| Integer exponentiation | `n ** k` | Integers `n` and `k`, with `k >= 0` |
| Direction from two components | `math.atan2(y, x)` | Vertical coordinate first, result in radians |
| Choose a sequence element | `random.choice(s)` | Requires a nonempty sequence |
| Sample an index | `random.randrange(n)` | Includes zero and excludes `n` |

**Example**  Find the distance of `(-3, 4)` from the origin and its direction measured from the positive horizontal axis.

```python
import math
x, y = -3, 4
distance = math.sqrt(x * x + y * y)
angle = math.atan2(y, x) * 180 / math.pi
print(distance, angle)
```

This gives 5 and approximately 126.87 degrees. Using `atan(y/x)` would lose quadrant information and require special handling of `x == 0`.

A distance can be calculated without squaring the larger component directly. Factor out the larger magnitude `m`. For nonzero `m`, both scaled components have magnitude at most one. One has magnitude exactly one, so the sum of squares lies between one and two. Restore the original units after taking the square root.

```python
import math

def length(x, y):
    m = max(abs(x), abs(y))
    if m == 0:
        return 0.0
    u = x / m
    v = y / m
    return m * math.sqrt(u*u + v*v)

print(length(-3, 4))  # 5.0
print(length(0, 0))   # 0.0
```

This scaling reduces the risk of overflow in the intermediate squares. The final length must still fit the floating-point range. For the zero vector, returning early avoids division by zero. Its length is well defined even though its direction is not.

For a numerical experiment, seed the random generator once and compare a computed quantity with a known bound. A random point inside the square `[-1, 1]` by `[-1, 1]` has distance at most `sqrt(2)` from its center. To count points inside the inscribed unit circle, compare the squared distance with 1. This avoids evaluating the square root on each pass.

For two observations, let `x` and `y` be the changes in coordinates. Then `distance` is the magnitude of the displacement. If both are zero, the distance is zero and the direction is undefined. Use `if x or y:` before computing a direction. To express negative angles as positive angles within one revolution, use `angle % 360`.

Random numbers can also be used for numerical estimation. For uniform points in the unit square `[0, 1] × [0, 1]`, the region satisfying `x*x + y*y <= 1` is a quarter of the unit circle. Each point is needed only until its membership in this region has been decided.

**Example**  Estimate pi by counting samples inside a quarter circle.

```python
import random

def estimate(n):
    if n <= 0:
        raise ValueError("sample size")
    hits = 0
    for i in range(n):
        x = random.random()
        y = random.random()
        if x*x + y*y <= 1:
            hits += 1
    return 4 * hits / n

print(estimate(500))
```

The typical error of this estimator scales as the reciprocal of the square root of the sample size. Increasing the count from 500 to 2000 roughly halves the typical fluctuation. The error of an individual run can still increase. A program needing the value of π can use [math.pi](python-13-math.en.md#api-math.pi) directly.
