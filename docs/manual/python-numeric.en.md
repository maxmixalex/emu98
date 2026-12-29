# Mathematics and random numbers

<a id="section-1"></a>

## Choosing an operation

| Task | Interface | Notes |
| --- | --- | --- |
| Square root of a nonnegative real | `math.sqrt(x)` | Negative values are outside its domain |
| Integer exponentiation | `n ** k` | Integers `n` and `k`, with `k >= 0` |
| Direction from two components | `math.atan2(y, x)` | Vertical coordinate first, result in radians |
| Choose a sequence element | `random.choice(s)` | Requires a nonempty sequence |
| Sample an index | `random.randrange(n)` | Includes zero and excludes `n` |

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

<a id="section-2"></a>

## Modules

- [Mathematical functions (math)](python-13-math.en.md)
  - [Number-theoretic and representation functions](python-13-math.en.md#section-1)
  - [Power and logarithmic functions](python-13-math.en.md#section-2)
  - [Trigonometric functions](python-13-math.en.md#section-3)
  - [Hyperbolic functions](python-13-math.en.md#section-4)
  - [Constants](python-13-math.en.md#section-5)
  - [Domains and errors](python-13-math.en.md#section-6)
  - [Resolving a vector into components](python-13-math.en.md#section-7)

- [Pseudo-random numbers (random)](python-13-random.en.md)
  - [Generator state](python-13-random.en.md#section-1)
  - [Integers and sequences](python-13-random.en.md#section-2)
  - [Real-valued distributions](python-13-random.en.md#section-3)
  - [Common intervals](python-13-random.en.md#section-4)
  - [Sampling without replacement](python-13-random.en.md#section-5)
  - [Counting outcomes](python-13-random.en.md#section-6)
