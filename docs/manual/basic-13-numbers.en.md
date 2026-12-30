# 13. Numeric functions

The examples use real mode. `Deg`, `Rad` and `Gra` affect the arguments of trigonometric functions and the results of inverse trigonometric functions. `Fix`, `Sci` and `Norm` control the display of numbers. For evaluation order see [Expressions and assignment](basic-03-values.en.md).

## Whole and fractional parts

| Expression | Value | Definition |
| --- | --- | --- |
| `Abs (-2.7)` | 2.7 | Absolute value |
| `Int (-2.7)` | −2 | Truncate toward zero |
| `Intg (-2.7)` | −3 | Greatest integer no larger than the argument |
| `Frac (-2.7)` | −0.7 | Argument minus its `Int` part |

`Int` and `Intg` agree for nonnegative inputs. For negative nonintegers their results differ by 1. `Frac` can return a negative value. Subtract `Intg` instead to obtain a remainder in the half-open interval from 0 to 1.

```basic
-2.7→A
A-Int A◢
A-Intg A◢
```

The outputs are −0.7 and 0.3. The second form is useful for reducing a phase expressed in cycles to a position within one cycle, including for negative phases.

## Powers, exponentials and angles

| Form | Description |
| --- | --- |
| `√(x)`  `x²` | A real square root requires x ≥ 0. Parenthesize a negative base before squaring. |
| `x^y`  `10^x`  `e^x` | General power, base-ten exponential and natural exponential |
| `log x`  `ln x` | Base-ten and natural logarithms, with x > 0 |
| `logab(a,b)` | Logarithm of b to base a, with a > 0, a ≠ 1 and b > 0 |
| `sin x`  `cos x`  `tan x` | Use the current angle unit. Tangent is undefined where cosine vanishes. |

When working with lengths and directions, establish the angle unit before the first trigonometric calculation. The example resolves a vector of length 10 at an angle of 30° into horizontal and vertical components.

```basic
Deg
30→A
10×cos A→B
10×sin A→C
B◢
C◢
```

At normal display precision `B` is about 8.660254 and `C` is 5. To work in radians replace the first two lines with `Rad` and `π÷6→A`.

## RanInt

```text
RanInt#(low,high[,count])
RanList#(count)
Ran#
```

`RanInt#` draws integers between the given integer bounds, including both endpoints. Supplying a count returns a list. A value can occur more than once. `Ran#` generates a random fraction between 0 and 1. `RanList#` generates a list of such fractions.

```basic
RanInt#(1,6,2)→List 1
Sum List 1→S
S◢
```

`List 1` holds the results of two dice and `S` holds their sum, from 2 to 12. This has a different distribution from a single call to `RanInt#(2,12)`. Just one pair gives 2, while six ordered pairs give 7.

## Common divisors and multiples

`GCD(a,b)` returns the greatest common divisor of two integers and `LCM(a,b)` their least common multiple. For example, `GCD(18,30)` is 6 and `LCM(18,30)` is 90. Divide each term of a ratio of positive integers by their greatest common divisor to reduce it to lowest terms.

```basic
18→A
30→B
GCD(A,B)→D
A÷D◢
B÷D◢
```

## Factorials, permutations and combinations

For a nonnegative integer `n`, `n!` is the product of the integers from 1 to `n`, with `0!` equal to 1. When choosing `r` of `n` distinct objects without replacement, `nPr` counts ordered arrangements and `nCr` counts unordered selections. Both arguments are integers with 0 ≤ r ≤ n.

There are 56 ways to choose three people from eight. Giving the three distinct roles multiplies each selection by `3!`, yielding 336 assignments. Use the permutation and combination operators directly when factorials in an equivalent quotient might overflow before division.

## Display precision and rounding

`Fix 2` displays two decimal places. Subsequent arithmetic can still use a value that has not been rounded to those two places. To make rounding a step of the calculation, store the result of `RndFix(value,places)`.

```basic
Fix 2
1÷3→A
RndFix(A,2)→B
3×A◢
3×B◢
Norm 1
```

Both `A` and `B` display as 0.33. Multiplying by 3 produces displayed results of 1.00 and 0.99 respectively. The final line sets the display mode to `Norm 1`.
