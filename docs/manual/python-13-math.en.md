# math - Mathematical functions

This module provides access to common mathematical functions and constants, including those defined by the C standard.

These functions cannot be used with complex numbers. Receiving an exception instead of a complex result allows earlier detection of an unexpected complex number used as a parameter, so that the programmer can determine how and why it was generated. For the magnitude of a complex number use the built-in [abs](python-11-builtins.en.md#api-abs) function.

The following functions are provided by this module. Except when explicitly noted otherwise, all return values are floats. On the calculator, the functions in `math` take positional arguments.

| Category | Functions and constants |
| --- | --- |
| Floating-point arithmetic | [`ceil`](python-13-math.en.md#api-math.ceil)　[`floor`](python-13-math.en.md#api-math.floor)　[`fabs`](python-13-math.en.md#api-math.fabs)　[`fmod`](python-13-math.en.md#api-math.fmod)　[`frexp`](python-13-math.en.md#api-math.frexp)　[`ldexp`](python-13-math.en.md#api-math.ldexp)　[`modf`](python-13-math.en.md#api-math.modf) |
| Power and logarithmic functions | [`exp`](python-13-math.en.md#api-math.exp)　[`log`](python-13-math.en.md#api-math.log)　[`log10`](python-13-math.en.md#api-math.log10)　[`pow`](python-13-math.en.md#api-math.pow)　[`sqrt`](python-13-math.en.md#api-math.sqrt) |
| Trigonometric functions | [`sin`](python-13-math.en.md#api-math.sin)　[`cos`](python-13-math.en.md#api-math.cos)　[`tan`](python-13-math.en.md#api-math.tan)　[`asin`](python-13-math.en.md#api-math.asin)　[`acos`](python-13-math.en.md#api-math.acos)　[`atan`](python-13-math.en.md#api-math.atan)　[`atan2`](python-13-math.en.md#api-math.atan2) |
| Hyperbolic functions | [`sinh`](python-13-math.en.md#api-math.sinh)　[`cosh`](python-13-math.en.md#api-math.cosh)　[`tanh`](python-13-math.en.md#api-math.tanh) |
| Constants | [`pi`](python-13-math.en.md#api-math.pi)　[`e`](python-13-math.en.md#api-math.e) |

<a id="section-1"></a>

## Floating-point arithmetic

<a id="api-math.ceil"></a>

`math.ceil(x)`

Return the least integer greater than or equal to x. For example, `math.ceil(2.25)` is `3` and `math.ceil(-2.25)` is `-2`. With eight entries per row, `math.ceil(n / 8)` gives the number of rows needed for n entries.

<a id="api-math.floor"></a>

`math.floor(x)`

Return the greatest integer less than or equal to x. For negative numbers this can differ from truncation. For example, `math.floor(-2.25)` is `-3`, while [int](python-11-builtins.en.md#api-int) truncates the same value to `-2`. The floor and ceiling coincide for integer values.

<a id="api-math.fabs"></a>

`math.fabs(x)`

Return the absolute value of x as a float. For example, `math.fabs(-3)` is `3.0`. To keep an integer result for an integer input, use the built-in [abs](python-11-builtins.en.md#api-abs) function.

<a id="api-math.fmod"></a>

`math.fmod(x, y)`

Return the floating-point remainder of x divided by y. A nonzero result takes the sign of x, whereas `%` takes the sign of y. The divisor must be nonzero. To reduce a negative angle to the interval `[0, 360)`, use `%` with a positive divisor of 360.

```python
import math
print(math.fmod(-370, 360))  # -10.0
print(-370 % 360)            # 350
```

<a id="api-math.frexp"></a>

`math.frexp(x)`

Return the mantissa and exponent of `x` as the pair `(m, e)`. For a finite nonzero `x`, `m` is a float satisfying `0.5 <= abs(m) < 1.0` and `e` is an integer such that `x == m * 2**e` holds exactly. For example, `math.frexp(-6)` gives `(-0.75, 3)`.

For zero the pair is `(0.0, 0)`. The exponent describes a binary scale, not the number of decimal places. For example, 8 and 15 both have exponent 4, while 16 has exponent 5. At a power of two the mantissa returns to 0.5.

<a id="api-math.ldexp"></a>

`math.ldexp(m, e)`

Return `m * 2**e` for integer e. This inverts `frexp`. A negative exponent scales the value down by a power of two. For example, `math.ldexp(5, -2)` is `1.25`.

<a id="api-math.modf"></a>

`math.modf(x)`

Return the fractional and integer parts of `x`. Both results carry the sign of `x` and are floats. For example, `math.modf(-2.75)` gives `(-0.75, -2.0)`. The integer part is truncated toward zero. To find the offset from the integer below, use `x - math.floor(x)`, which gives `0.25` here.

```python
import math
m, e = math.frexp(12)
print(m, e)                 # 0.75 4
print(math.ldexp(m, e))     # 12.0
print(math.floor(-1.25), int(-1.25))  # -2 -1
```

<a id="section-2"></a>

## Power and logarithmic functions

<a id="api-math.exp"></a>

`math.exp(x)`

Return e raised to the power x. For example, `math.exp(0)` is `1.0`. A quantity with initial value a and positive time constant t decays to `a * math.exp(-s / t)` after s units of time.

`math.exp(1000)` raises `ValueError`. The value of `math.exp(-1000)` is so small that it rounds to `0.0`, which is outside the domain of the logarithm.

<a id="api-math.log"></a>

`math.log(x[, base])`

With one argument, return the natural logarithm of `x` (to base `e`). With two arguments, return the logarithm of `x` to the given `base`, calculated as `log(x) / log(base)`. Both arguments must be positive and `base` must differ from 1. For example, `math.log(8, 2)` is approximately 3.

<a id="api-math.log10"></a>

`math.log10(x)`

Return the base-10 logarithm of positive x. For example, `math.log10(0.01)` is approximately −2. To express a ratio of two positive powers in decibels, use `10 * math.log10(p / p0)`.

<a id="api-math.pow"></a>

`math.pow(x, y)`

Compute x to the power y in floating point. Use `**` for integer powers. For instance, `math.pow(2, 3)` returns `8.0` and `2 ** 3` returns the integer `8`. For negative x, use an integral exponent. See also the built-in [pow](python-11-builtins.en.md#api-pow) function.

<a id="api-math.sqrt"></a>

`math.sqrt(x)`

Return the nonnegative square root of nonnegative x. For example, `math.sqrt(2.25)` is `1.5`. Check the sign of the discriminant before applying the quadratic formula. For equations without a closed form solution, see [bisection](python-roots.en.md).

The result is a float even for a perfect square. For a nonnegative integer candidate `n`, convert the result to an integer `r` and check `r*r == n` before treating the root as exact. For a distance from two large components, see the [scaled calculation](python-numeric.en.md#section-1).

<a id="section-3"></a>

## Trigonometric functions

Angular arguments and results use radians, independently of angle settings in other calculator applications.

<a id="api-math.sin"></a>

`math.sin(x)`

Return the sine of x. `math.sin(0)` is `0.0`. Convert an angle d in degrees to radians with `d * math.pi / 180` before calling the function.

The value `math.pi` is a finite approximation to π. Thus `math.sin(math.pi)` is about `1.23e-16`. When the phase is counted in whole cycles, use that count to identify zero crossings instead of testing the sine for exact equality to zero.

<a id="api-math.cos"></a>

`math.cos(x)`

Return the cosine of x. `math.cos(0)` is `1.0`. Since `math.pi` is an approximation, `math.cos(math.pi / 2)` may yield a small nonzero value.

<a id="api-math.tan"></a>

`math.tan(x)`

Return the tangent of x. `math.tan(math.pi / 4)` is approximately 1. The tangent is undefined at odd multiples of π/2. The magnitude of a floating-point result cannot reliably identify these angles.

For example, `math.tan(math.pi / 2)` returns approximately `1.63e16`. For angles originally given in whole degrees, `d % 180 == 90` identifies a pole before conversion.

<a id="api-math.asin"></a>

`math.asin(x)`

Return the arc sine of `x` in radians. The result is between `-pi/2` and `pi/2`. The argument must be in `[-1, 1]`.

At the endpoints the results approximate −π/2 and π/2 respectively. For instance, `math.asin(0.5)` is about π/6. If `0 < x < 1`, the other angle in `[0, π]` whose sine is `x` is `math.pi - math.asin(x)`.

<a id="api-math.acos"></a>

`math.acos(x)`

Return the arc cosine of `x` in radians. The result is between `0` and `pi`. The argument must be in `[-1, 1]`.

For two nonzero vectors with a common origin, divide the dot product by the product of their lengths and take the inverse cosine to obtain their separation. The result discards the sense of rotation. For an oriented angle in the plane, use the signed cross-product component and dot product as the two arguments to `atan2`.

<a id="api-math.atan"></a>

`math.atan(x)`

Return the arc tangent of `x` in radians. The result is between `-pi/2` and `pi/2`.

For a finite real argument the mathematical inverse tangent lies strictly between the endpoints. The result of `math.atan(1)` approximates π/4 and `math.atan(-1)` has the opposite sign. A slope alone gives the same value for opposite directions. Use `atan2` to distinguish them when both components are available.

<a id="api-math.atan2"></a>

`math.atan2(y, x)`

Return the signed angle from the positive x-axis to the vector `(x, y)` in radians, between `-pi` and `pi`. The signs of both inputs determine the quadrant. For example, `atan(1)` and `atan2(1, 1)` both give `pi/4`, but `atan2(-1, -1)` gives `-3*pi/4`. The vertical component comes first. No slope calculation is needed when the horizontal component is zero.

```python
import math
angle = math.atan2(1, -1)
print(round(angle * 180 / math.pi))  # 135
```

| `x` | `y` | Direction in degrees |
| --- | --- | --- |
| 1 | 0 | 0 |
| 0 | 1 | 90 |
| −1 | 1 | 135 |
| −1 | −1 | −135 |
| 0 | −1 | −90 |

For a compass-like display whose values must be nonnegative, convert to degrees and reduce the result with `degrees % 360`. Under this convention −90 becomes 270. Reducing with `math.fmod` would retain the negative sign.

A zero vector has no direction. Test `if x or y:` before computing an angle to avoid a `ValueError` from `math.atan2(0, 0)`.

This function calculates the oriented angle from a plane vector `(a, b)` to `(c, d)`. The determinant `a*d - b*c` gives the sense of rotation and the dot product `a*c + b*d` distinguishes acute from obtuse angles. Both contain the same length factor, so the vectors need no separate normalization.

```python
import math

def turn(a, b, c, d):
    if (a == b == 0) or (c == d == 0):
        raise ValueError("zero vector")
    return math.atan2(a*d - b*c, a*c + b*d)

print(round(180 * turn(1, 0, -1, 1) / math.pi))  # 135
print(round(180 * turn(0, 1, 1, 0) / math.pi))   # -90
```

<a id="section-4"></a>

## Hyperbolic functions

<a id="api-math.sinh"></a>

`math.sinh(x)`

Return the hyperbolic sine, defined as `(exp(x) - exp(-x)) / 2`. This odd function is zero at the origin.

Near zero, `sinh(x)` is close to `x`. Subtracting two independently evaluated exponentials magnifies the relative effect of rounding on their difference. Use the function directly to compute the hyperbolic sine.

<a id="api-math.cosh"></a>

`math.cosh(x)`

Return the hyperbolic cosine, defined as `(exp(x) + exp(-x)) / 2`. This even function attains its minimum value of 1 at the origin.

One expression for a uniform hanging chain is `y = a * math.cosh(x / a)` with `a > 0`. Its lowest point is `(0, a)`. For height above that point use `a * (math.cosh(x / a) - 1)`.

<a id="api-math.tanh"></a>

`math.tanh(x)`

Return the hyperbolic tangent, the ratio of the hyperbolic sine to the hyperbolic cosine. Calling this function directly avoids forming two potentially large intermediate results for large absolute values of x.

For moderate inputs the identity `cosh(x)**2 - sinh(x)**2 == 1` provides a consistency check. The code uses a tolerance because the two values are approximations. For large magnitudes, subtracting the squares loses significant digits as the two terms grow close in relative size.

```python
import math
x = 1.0
s = math.sinh(x)
c = math.cosh(x)
print(abs(c*c - s*s - 1) < 0.0001)
print(abs(math.tanh(x) - s/c) < 0.0001)
```

<a id="section-5"></a>

## Constants

<a id="api-math.pi"></a>

`math.pi`

Floating-point approximation of π.

A full turn is `2 * math.pi` radians. Use `r * 180 / math.pi` for radians to degrees and `d * math.pi / 180` for the reverse conversion. The trigonometric functions in `math` use radians. The turning functions of `turtle` use degrees.

<a id="api-math.e"></a>

`math.e`

Floating-point approximation of Euler’s number e. Both constants are numbers. Refer to them without parentheses.

```python
import math
print(round(math.pi * 1000))  # 3142
print(round(math.e * 1000))   # 2718
```

<a id="section-6"></a>

## Domains and errors

Both a function’s domain and the range of representable floating-point numbers limit a computation. For instance, `exp(1000)` is mathematically defined, but its result exceeds the largest representable finite float.

| Call | Exception | Reason |
| --- | --- | --- |
| `math.log(0)` | `ValueError` | A logarithm requires a positive argument |
| `math.log(5, 1)` | `ZeroDivisionError` | Change of base divides by `log(1)` |
| `math.sqrt(-1)` | `ValueError` | No real square root |
| `math.asin(2)` | `ValueError` | Argument outside the closed interval [−1, 1] |
| `math.fmod(1, 0)` | `ValueError` | Zero divisor |
| `math.pow(-1, 0.5)` | `ValueError` | No real result |

A value calculated for an inverse trigonometric function can lie just outside its domain through rounding. If the input is known mathematically to be a cosine, first reject discrepancies larger than a chosen tolerance. Then clamp only the remaining small excess. This preserves the distinction between a rounding effect and a physically impossible input.

```python
import math

def angle(c, tol):
    if tol < 0 or abs(c) > 1 + tol:
        raise ValueError("cosine")
    return math.acos(max(-1, min(1, c)))

print(angle(1.000001, 0.00001))  # 0.0
```

<a id="section-7"></a>

## Example - Resolving a vector into components

For a given length and angle, convert to radians and then project onto two perpendicular axes. Use a tolerance to check the floating-point result.

```python
import math
length = 5
theta = 30 * math.pi / 180
dx = length * math.cos(theta)
dy = length * math.sin(theta)
print(abs(dy - 2.5) < 0.0001)  # True
print(math.sqrt(dx * dx + dy * dy))
```

Recover the angle with `math.atan2(dy, dx)`. If both components are zero the vector has no unique direction. Handle this case separately.
