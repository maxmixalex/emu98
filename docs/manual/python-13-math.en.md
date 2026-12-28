# math — Mathematical functions

[CASIO Python](python.en.md) » math — Mathematical functions　|　[previous](python-12-types-exceptions.en.md)　|　[next](python-13-random.en.md)

This module supplies functions and constants for real arithmetic. Import it with `import math`. Arguments outside the real domain can raise `ValueError`, as in `math.sqrt(-1)` and `math.log(0)`.

## Number-theoretic and representation functions

`math.ceil(x)`

Return the least integer greater than or equal to x.

`math.floor(x)`

Return the greatest integer less than or equal to x. For negative numbers this can differ from truncation.

`math.fabs(x)`

Return the absolute value of x as a float.

`math.fmod(x, y)`

Return the floating-point remainder of x divided by y. A nonzero result takes the sign of x, whereas `%` takes the sign of y.

`math.frexp(x)`

Return `(m, e)` such that `x == m * 2**e`. For nonzero x the magnitude of m lies in [0.5, 1).

`math.ldexp(m, e)`

Return `m * 2**e` for integer e. This inverts `frexp`.

`math.modf(x)`

Return the fractional and integral parts as two floats with the sign of x.

```python
import math
m, e = math.frexp(12)
print(m, e)                 # 0.75 4
print(math.ldexp(m, e))     # 12.0
print(math.floor(-1.25), int(-1.25))  # -2 -1
```

## Power and logarithmic functions

`math.exp(x)`

Return e raised to the power x.

`math.log(x[, base])`

Return the natural logarithm of positive x, or the logarithm to the given positive base other than 1.

`math.log10(x)`

Return the base-10 logarithm of positive x.

`math.pow(x, y)`

Compute x to the power y in floating point. Use `**` for integer powers.

`math.sqrt(x)`

Return the nonnegative square root of nonnegative x.

## Trigonometric functions

Angular arguments and results use radians, independently of angle settings in other calculator applications.

`math.sin(x)`

`math.cos(x)`

`math.tan(x)`

Return the sine, cosine or tangent of x, respectively.

`math.asin(x)`

Return the inverse sine in [−π/2, π/2] for x in [−1, 1].

`math.acos(x)`

Return the inverse cosine in [0, π] for x in [−1, 1].

`math.atan(x)`

Return the inverse tangent in [−π/2, π/2].

`math.atan2(y, x)`

Return the signed angle from the positive x-axis to (x, y). The signs of both arguments determine the quadrant.

```python
import math
angle = math.atan2(1, -1)
print(round(angle * 180 / math.pi))  # 135
```

## Hyperbolic functions

`math.sinh(x)`

`math.cosh(x)`

`math.tanh(x)`

Return the hyperbolic sine, cosine or tangent of x, respectively.

## Constants

`math.pi`

Floating-point approximation of π.

`math.e`

Floating-point approximation of Euler’s number e.

[CASIO Python](python.en.md) » math — Mathematical functions　|　[previous](python-12-types-exceptions.en.md)　|　[next](python-13-random.en.md)
