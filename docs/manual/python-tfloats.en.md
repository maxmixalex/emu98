# 15. Floating-point arithmetic and its limits

When we write one third as a decimal on paper, there is always a little left over, however many threes we write. The same difficulty arises when writing one tenth in binary. It is easy to overlook when only a few digits are displayed.

<a id="section-1"></a>

## 15.1. Which fractions have a finite representation?

In decimal notation the places to the right of the point represent tenths, hundredths, thousandths and so on. In binary they represent halves, quarters, eighths and so on. The decimal number `0.625` is exactly a half plus an eighth, written `0.101` in binary. In general a finite binary fraction can be written as an integer divided by a power of two. If the denominator of a fraction in lowest terms has any other prime factor, its binary expansion does not terminate.

```python
print(0.125 * 5 == 0.625)
print(0.1 + 0.2 == 0.3)
print("{:.2f}".format(0.1 + 0.2))
```

The first answer is `True`. The second is `False` on the fx-9860GIII 3.50, although the last line displays `0.30`. The literals `0.1`, `0.2` and `0.3` have already undergone approximation, and the sum has to be rounded to a representable number in turn. Formatting to two decimal places changes the characters you see. The comparison still used the original numbers.

Floating-point spacing varies with magnitude. On fx-9860GIII OS 3.50 the expression `1.0 + 2.0**-52` is greater than `1.0`, yet `1.0 + 2.0**-53` equals `1.0`. The smaller increment is representable by itself. The loss occurs in the addition. Repeatedly adding tiny readings to a large initial value can leave the sum unchanged after every addition.

Suppose a sequence records changes relative to a fixed height. Sum the changes first and add the reference height just once at the end. That can preserve contributions lost in separate additions to the reference. For a variance calculation, work directly with the changes. Adding a common constant to all observations leaves variance unchanged.

<a id="section-2"></a>

## 15.2. When to round

A clock that counts whole milliseconds records the time for three periods together. Dividing by three gives the average number of milliseconds per period. Taking the integer part before converting to seconds discards some of the resolution gained by timing several periods at once.

```python
elapsed = 3025
cycles = 3
whole, left = divmod(elapsed, cycles)
seconds = elapsed / (1000 * cycles)
print(whole, left)
print("{:.6f} s".format(seconds))
print("{:.6f} s".format(whole / 1000))
```

The quotient is 1008 with one millisecond left over for the three periods together. The two lines read `1.008333 s` and `1.008000 s`. Even unlimited decimal precision could not undo the loss from discarding the remainder at integer division. We can keep the two integers, total time and number of periods, until we actually need to display a mean.

<a id="section-3"></a>

## 15.3. Comparing two approximations

To ask whether two results are close enough we must decide what close means. For a clock with one-millisecond resolution an absolute error is useful. Over a wide span of magnitudes it is often more useful to let the error vary in proportion to the values. This function is for finite real numbers and retains an absolute allowance near zero.

```python
def close(a, b, rel, absolute):
    scale = max(abs(a), abs(b))
    return abs(a - b) <= max(absolute, rel * scale)

print(close(0.1 + 0.2, 0.3, 1e-6, 1e-9))
print(close(0, 0.0004, 1e-6, 0.001))
```

With a purely relative allowance and `b` equal to zero, the absolute difference is just `scale`. For any `rel` less than one the comparison would reject every nonzero `a`. The second call permits an absolute error of one thousandth, so it returns true. Choose nonnegative allowances according to the units and the purpose of the data.

<a id="section-4"></a>

## 15.4. Rearranging a calculation

In `sqrt(1 + x) - 1`, a small `x` makes the square root very close to one. Subtraction cancels the matching leading digits, leaving the remaining ones sensitive to earlier rounding. Multiply numerator and denominator by `sqrt(1 + x) + 1`. The numerator simplifies to `x`.

```python
from math import sqrt

x = 1e-12
root = sqrt(1 + x)
print(root - 1)
print(x / (root + 1))
```

The expressions are equal algebraically. The denominator in the second is close to two and the addition involves no cancellation of leading digits. The result is close to `5e-13`. To compute a small increment, isolating the small quantity from a subtraction can be more useful than printing extra digits at the end.
