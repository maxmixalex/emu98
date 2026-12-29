# Mathematics and random numbers

[CASIO Python](python.en.md) » [Library reference](python-library.en.md) » Mathematics and random numbers  |  [Previous](python-12-types-exceptions.en.md)  |  [Next](python-13-math.en.md)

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
