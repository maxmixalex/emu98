# 13. math and random

## math

`import math`

All trigonometric arguments and results are in radians. The calculator's BASIC angle mode has no effect. `math.pi` and `math.e` are floating-point approximations to π and e.

| Function | Result |
| --- | --- |
| `ceil(x)`, `floor(x)` | Least integer ≥ x, greatest integer ≤ x |
| `fabs(x)`, `fmod(x, y)` | Absolute value, remainder with the sign of x |
| `modf(x)` | Fractional and integral parts as a pair of floats |
| `frexp(x)`, `ldexp(m, e)` | Split x into (m, e) and reconstruct `m * 2**e` |
| `sqrt(x)`, `pow(x, y)`, `exp(x)` | Square root, x raised to y, e raised to x |
| `log(x[, base])`, `log10(x)` | Natural or specified-base logarithm, decimal logarithm |
| `sin(x)`, `cos(x)`, `tan(x)` | Sine, cosine, tangent |
| `asin(x)`, `acos(x)`, `atan(x)` | Inverse sine, cosine and tangent |
| `atan2(y, x)` | Angle of vector (x, y), taking the quadrant into account |
| `sinh(x)`, `cosh(x)`, `tanh(x)` | Hyperbolic sine, cosine, tangent |

`math.sqrt(-1)` raises `ValueError`. `math.isqrt`, `math.gcd` and `math.radians` are absent. To convert degrees to radians multiply by `math.pi / 180`.

```python
import math
m, e = math.frexp(12)
print(math.ldexp(m, e) == 12)  # True
print(math.log(8, 2))          # 3
```

## random

`import random`

| Function | Result |
| --- | --- |
| `seed(n)` | Initialise the generator with an integer. Omitting n raises TypeError. |
| `getrandbits(k)` | Nonnegative integer with k random bits. Values above 32 raise ValueError. |
| `random()` | A float in [0, 1) |
| `uniform(a, b)` | A float between a and b |
| `randrange(stop)`, `randrange(start, stop[, step])` | An element of the corresponding range. The stop value is excluded. |
| `randint(a, b)` | Integer from a through b, including both endpoints |
| `choice(seq)` | One element of a nonempty sequence |

```python
import random
random.seed(42)
print(random.choice("ABC"))
print(random.randrange(1, 10, 2))
```

[Table of contents](python.en.md)　[‹ Built-in types and methods](python-12-methods.en.md)　[casioplot ›](python-14-plot.en.md)
