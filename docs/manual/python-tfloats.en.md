# 15. Floating-Point Arithmetic, Issues and Limitations

Floating point numbers are represented in computer hardware as base 2 fractions. For example, the decimal fraction `0.625` has value 6/10 + 2/100 + 5/1000, and the binary fraction `0.101` has value 1/2 + 0/4 + 1/8. These fractions have identical values. The first is written in base 10, the second in base 2.

Unfortunately, most decimal fractions cannot be represented exactly as binary fractions. In general the decimal floating point numbers you enter can only be stored approximately in binary.

It is easier to understand this problem in decimal. Consider the fraction 1/3. We can approximate it with the decimal fraction

```text
0.3
```

or, better,

```text
0.33
```

or, better still,

```text
0.333
```

However many digits you write, the result will never be exactly 1/3. It will only become an increasingly close approximation.

In the same way, no finite number of base 2 digits can exactly represent the decimal value 0.1. In base 2, 1/10 has an infinitely repeating expansion.

```text
0.0001100110011001100110011001100110011001100110011...
```

Stop at any position and the result is an approximation. On most machines the numerator of a floating point value uses 53 significant binary digits and the denominator is a power of two. For 1/10 the stored fraction is `3602879701896397 / 2 ** 55`, close to but distinct from 1/10.

The exact decimal value of this fraction is

```text
0.1000000000000000055511151231257827021181583404541015625
```

Python keeps the number of printed digits manageable by displaying a rounded value instead.

```pycon
>>> 1 / 10
0.1
```

Remember, even though the printed result looks exactly like 1/10, the stored value is the nearest representable binary fraction.

This is inherent in binary floating point. You will encounter the same phenomenon in all languages that use the hardware’s floating point arithmetic, though some languages hide the difference by default.

It follows that adding three copies of `0.1` does not necessarily give the value stored for `0.3`.

```pycon
>>> 0.1 + 0.1 + 0.1 == 0.3
False
```

Rounding the inputs beforehand with [`round()`](python-11-builtins.en.md#api-round) does not help because neither 1/10 nor 3/10 is exactly representable.

```pycon
>>> round(0.1, 1) + round(0.1, 1) + round(0.1, 1) == round(0.3, 1)
False
```

<a id="section-1"></a>

## 15.1. Representation Error

This section explains the `0.1` example in detail and shows how to analyse similar cases exactly. Some familiarity with binary floating point representation is assumed.

Representation error occurs because most decimal fractions cannot be expressed exactly in binary. This is the main reason that Python and many other languages sometimes appear to give an unexpected decimal result.

An IEEE 754 binary64 value has 53 bits of precision. On input, the goal is to approximate 0.1 by the nearest fraction of the form `J / 2**N` where `J` is an integer containing exactly 53 bits. Rewrite

```text
1 / 10 ~= J / (2**N)
```

as

```text
J ~= 2**N / 10
```

Since `J` must have exactly 53 bits, meaning `2**52 <= J < 2**53`, the best value of `N` is 56.

```pycon
>>> 2**52 <=  2**56 // 10  < 2**53
True
```

The only value of `N` that leaves `J` with exactly 53 bits is 56. The best value of `J` is the quotient rounded to the nearest integer.

```pycon
>>> q, r = divmod(2**56, 10)
>>> r
6
```

The remainder is more than half of 10, so the best approximation is obtained by rounding up.

```pycon
>>> q+1
7205759403792794
```

The closest approximation to 1/10 in IEEE 754 double precision is therefore

```text
7205759403792794 / 2 ** 56
```

Dividing numerator and denominator by two reduces this to

```text
3602879701896397 / 2 ** 55
```

Since we rounded up, this result is slightly larger than 1/10. Without rounding up it would be slightly smaller. Neither value is exactly 1/10.

<a id="section-2"></a>

## 15.2. Rounding and Summation

Decimal rounding introduces errors of its own. Suppose a timer records 3025 milliseconds for three cycles. Rounding the average period to a whole millisecond before converting to seconds discards the extra precision gained by timing several cycles.

```python
elapsed = 3025
cycles = 3
whole, left = divmod(elapsed, cycles)
seconds = elapsed / (1000 * cycles)
print(whole, left)
print("{:.6f} s".format(seconds))
print("{:.6f} s".format(whole / 1000))
```

```text
1008 1
1.008333 s
1.008000 s
```

The remainder 1 is the millisecond left over across all three cycles. Keeping both total time and cycle count as integers until the final division allows the program to round only the displayed result.

The spacing between neighbouring floats varies with magnitude. A small increment may be exactly representable yet disappear when added to a large number. If a series of readings measures small changes from an initial height, summing the changes before adding the initial height once is often more accurate than updating the height at each step.

<a id="section-3"></a>

## 15.3. Comparing Approximations

To compare computed results to a specified precision, compare their absolute difference with an allowable error. A relative tolerance scales with the larger magnitude. An absolute tolerance has the same units as the input and is particularly useful near zero. This function takes finite real numbers and non-negative tolerances.

```python
def close(a, b, rel, absolute):
    scale = max(abs(a), abs(b))
    return abs(a - b) <= max(absolute, rel * scale)

print(close(0.1 + 0.2, 0.3, 1e-6, 1e-9))
print(close(0, 0.0004, 1e-6, 0.001))
```

When `b` is zero, `abs(a - b)` equals `scale`. With only a relative tolerance smaller than 1, no nonzero `a` can pass this comparison. The second call allows an absolute error of 0.001 and returns [`True`](python-12-constants.en.md#api-True).

<a id="section-4"></a>

## 15.4. Subtracting Nearby Values

When `x` is small, `sqrt(1 + x)` is very close to 1. Subtraction cancels the leading digits the two numbers share. A rounding error in the square root can then account for a large fraction of the difference. Multiplying and dividing `sqrt(1 + x) - 1` by `sqrt(1 + x) + 1` reduces the numerator to `x`.

```python
from math import sqrt

x = 1e-12
root = sqrt(1 + x)
print(root - 1)
print(x / (root + 1))
```

The denominator of the second expression is close to 2 and the result is close to `5e-13`. Even if `1 + x` rounds to 1 for a smaller increment, the numerator retains the original `x`. The first expression would then give 0.
