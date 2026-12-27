# Math and random numbers

## math

Use `import math` first. Trigonometric functions use radians. Allow for rounding when comparing floating-point results.

| Member | Meaning or domain |
| --- | --- |
| `math.pi` and `math.e` | Pi and the base of natural logarithms |
| `math.sqrt(x)` | Square root of a nonnegative real |
| `math.exp(x)` and `math.log(x)` | Exponential and natural logarithm. Use positive reals for log. |
| `math.sin(x)`, `math.cos(x)`, `math.tan(x)` | Sine, cosine and tangent |
| `math.floor(x)` and `math.ceil(x)` | Round down or up |

```python
import math
angle = 30 * math.pi / 180
print(abs(math.sin(angle) - 0.5) < 1e-5)
```

## random

On ROMs with the random module, `random.random()` produces a pseudorandom float from 0 up to but excluding 1. `random.randint(a, b)` includes both integer endpoints. This example rolls one die.

```python
import random
print(random.randint(1, 6))
```

Use **CATALOG** to check the module members on the calculator. The desktop analyzer can recognize functions beyond those implemented in firmware.

[Contents](python.en.md)　[‹ Input and exceptions](python-09-errors.en.md)　[casioplot graphics ›](python-11-plot.en.md)
