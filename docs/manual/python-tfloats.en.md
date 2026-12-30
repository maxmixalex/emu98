# 15. Floating-point arithmetic and its limitations

Floating-point numbers are stored as binary fractions. For example, the decimal fraction `0.625` has the value 6/10 + 2/100 + 5/1000, and the binary fraction `0.101` has the value 1/2 + 0/4 + 1/8. The fractions have the same value, written in base ten in the first case and base two in the second.

<a id="section-1"></a>

## 15.1. Representation error

Most decimal fractions cannot be represented exactly by a finite binary fraction. The same problem arises in decimal notation. Consider 1/3. Its decimal approximations include `0.3`, then `0.33`, then `0.333`. Each additional digit brings the approximation closer to 1/3, but no finite number of threes will make it equal to 1/3.

Similarly, the decimal fraction 1/10 has an infinitely repeating binary expansion.

```text
0.0001100110011001100110011001100110011001100110011...
```

Stopping at any digit gives only an approximation. With 53 significant binary digits the nearest representable value is `3602879701896397 / 2 ** 55`, slightly larger than 1/10. This difference is seldom visible because the interpreter displays a decimal approximation to the stored binary value.

```pycon
>>> 1 / 10
0.1
```

The display can make the following comparison surprising. Each `0.1` already carries a representation error, the sum must be rounded to a representable value, and the `0.3` on the right is converted independently.

```pycon
>>> 0.1 + 0.1 + 0.1 == 0.3
False
```

```python
print(0.125 * 5 == 0.625)
print(0.1 + 0.2 == 0.3)
print("{:.2f}".format(0.1 + 0.2))
```

The program displays `True`, `False` and `0.30`. Both `0.125` and `0.625` have denominators that are powers of two and are exactly representable. Formatting with `.2f` changes the resulting string without changing the value itself.

<a id="section-2"></a>

## 15.2. Rounding and accumulation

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

## 15.3. Comparing approximations

To compare computed results to a specified precision, compare their absolute difference with an allowable error. A relative tolerance scales with the larger magnitude. An absolute tolerance has the same units as the input and is particularly useful near zero. This function takes finite real numbers and non-negative tolerances.

```python
def close(a, b, rel, absolute):
    scale = max(abs(a), abs(b))
    return abs(a - b) <= max(absolute, rel * scale)

print(close(0.1 + 0.2, 0.3, 1e-6, 1e-9))
print(close(0, 0.0004, 1e-6, 0.001))
```

When `b` is zero, `abs(a - b)` equals `scale`. With only a relative tolerance smaller than 1, no nonzero `a` can pass this comparison. The second call allows an absolute error of 0.001 and returns `True`.

<a id="section-4"></a>

## 15.4. Subtracting nearly equal numbers

When `x` is small, `sqrt(1 + x)` is very close to 1. Subtraction cancels the leading digits the two numbers share. A rounding error in the square root can then account for a large fraction of the difference. Multiplying and dividing `sqrt(1 + x) - 1` by `sqrt(1 + x) + 1` reduces the numerator to `x`.

```python
from math import sqrt

x = 1e-12
root = sqrt(1 + x)
print(root - 1)
print(x / (root + 1))
```

The denominator of the second expression is close to 2 and the result is close to `5e-13`. Even if `1 + x` rounds to 1 for a smaller increment, the numerator retains the original `x`. The first expression would then give 0.
