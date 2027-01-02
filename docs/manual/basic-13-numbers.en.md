# Numeric functions and display settings

These examples use real mode. Values outside the domain of a function or the numeric range of the calculator cause a calculation error. Display settings persist after program exit.

## Abs

`Abs x`　Function　fx-9860GII / fx-9860GIII

Return the absolute value of real x. The example gives 3. To find the distance between A and B, put the entire difference in parentheses as in `Abs (A-B)`.

```basic
Abs (-3)◢
```

## Int

`Int x`　Function　fx-9860GII / fx-9860GIII

Truncate real x toward zero, returning an integer whose magnitude never exceeds that of x. The result here is -3. Use `Intg` to round a negative fraction down instead.

```basic
Int (-3.2)◢
```

## Intg

`Intg x`　Function　fx-9860GII / fx-9860GIII

Return the largest integer less than or equal to real x. Here -3.2 lies between -4 and -3, so the result is -4. Integer arguments are unchanged.

```basic
Intg (-3.2)◢
```

## Frac

`Frac x`　Function　fx-9860GII / fx-9860GIII

Return the fractional part of real x, equal to x minus `Int x`. Its magnitude is less than 1. Nonzero results have the sign of x. This example returns -0.2.

```basic
Frac (-3.2)◢
```

## RndFix

`RndFix(x,n)`　Function　fx-9860GII / fx-9860GIII

Round real x to n decimal places, with integer n from 0 to 9. The rounded number participates in subsequent operations. Here 0.67 multiplied by 3 gives 2.01. Use `Fix` to round the display only.

```basic
3*RndFix(2/3,2)◢
```

## GCD

`GCD(a,b)`　Function　fx-9860GII / fx-9860GIII

Return the greatest common divisor of integers a and b. Here the result is 15. Dividing each argument by 15 gives the relatively prime pair 3 and 4. Supply whole numbers for both arguments.

```basic
GCD(45,60)◢
```

## LCM

`LCM(a,b)`　Function　fx-9860GII / fx-9860GIII

Return the least common multiple of integers a and b. Here 180 is both the fourth multiple of 45 and the third multiple of 60. The result must fit within the calculator's numeric range.

```basic
LCM(45,60)◢
```

## MOD

`MOD(a,b)`　Function　fx-9860GII / fx-9860GIII

Return the remainder of integer a divided by integer b. The divisor must be nonzero. For nonnegative a and positive b the result is between 0 and b-1. Here 17 is 3 times 5 plus 2, giving 2.

```basic
MOD(17,5)◢
```

## `!`

`n!`　Postfix operator　fx-9860GII / fx-9860GIII

Return the product of the integers from 1 through n. The value of `0!` is 1. Supply an integer from 0 through 69. The value of `70!` exceeds the numeric range. The example returns 120.

```basic
5!◢
```

## log

`log x`　Function　fx-9860GII / fx-9860GIII

Return the base-10 logarithm of real x. The example gives 3. In real mode x must be at least 10 to the power -99 and less than 10 to the power 100. Zero and negative inputs are outside the domain.

```basic
log 1000◢
```

## ln

`ln x`　Function　fx-9860GII / fx-9860GIII

Return the natural logarithm of real x. The example gives 0. In real mode x must be at least 10 to the power -99 and less than 10 to the power 100. Zero and negative inputs are outside the domain.

```basic
ln 1◢
```

## logab

`logab(base,x)`　Function　fx-9860GII / fx-9860GIII

Return the logarithm of x to the given base. Require a positive base other than 1 and a positive x.

```basic
logab(2,8)◢
```

## Ran#

`Ran# [a]`　Function　fx-9860GII / fx-9860GIII

Generate a pseudorandom decimal between 0 and 1. Omit a for a random draw or choose a repeatable sequence with an integer from 1 to 9. Each call with the same number advances the sequence. `Ran# 0` initializes both this function and `RanList#`. Changing the number or omitting it also resets the sequence.

```basic
Ran# 1◢
```

## RanList#

`RanList#(n[,a])`　Function　fx-9860GII / fx-9860GIII

Return a list of n pseudorandom decimals between 0 and 1. Supply an integer n from 1 to 999. Omit a for random draws or pass an integer from 1 to 9 to take the next n entries of that sequence. Sequence state is shared with `Ran#`.

```basic
RanList#(4)◢
```

## RanInt#

`RanInt#(a,b[,n])`　Function　fx-9860GII / fx-9860GIII

Draw an integer in [a,b], including both endpoints. Supply integers with a less than b. The magnitudes of a and b and the difference b-a must each be less than 10 to the power 10. Omit n for one draw or give an integer from 1 to 999 for a list of n draws. Each draw advances the generator.

```basic
RanInt#(1,6,3)◢
```

## RanNorm#

`RanNorm#(sigma,mu[,n])`　Function　fx-9860GII / fx-9860GIII

Sample a normal distribution. The first argument is a strictly positive standard deviation and the second is a real mean. Omit n for one sample or supply an integer from 1 to 999 for a list of n samples. Sampling advances the generator.

```basic
RanNorm#(1,0,4)◢
```

## RanBin#

`RanBin#(trials,p[,n])`　Function　fx-9860GII / fx-9860GIII

Return the number of successes in a sequence of independent trials. The trial count is an integer from 1 to 100000 and p is a success probability from 0 to 1 inclusive. Omit n for one count or give an integer from 1 to 999 for a list of n counts. Sampling advances the generator.

```basic
RanBin#(10,0.5,4)◢
```

## Fix

`Fix n`　Setting statement, no return value　fx-9860GII / fx-9860GIII

Set a fixed number of decimal places. Require an integer n from 0 through 9. Display rounding does not round the stored variable.

```basic
Fix 2:2/3◢Norm 1
```

## Sci

`Sci n`　Setting statement, no return value　fx-9860GII / fx-9860GIII

Select scientific notation. Integers 1 to 9 specify significant digits and 0 selects ten digits.

```basic
Sci 3:12345◢Norm 1
```

## Norm

`Norm [n]`　Setting statement, no return value　fx-9860GII / fx-9860GIII

Choose decimal or exponential notation by magnitude. With argument 1 the lower limit is 0.01, with 2 it is 0.000000001. Nonzero magnitudes below this limit or at least 10 to the power 10 use exponential notation. Omitting the number switches from Norm 1 to Norm 2 and from other formats to Norm 1.

```basic
Norm 2:0.001◢
```

## Deg

`Deg`　Setting statement, no return value　fx-9860GII / fx-9860GIII

Select degrees as the active angle unit. No arguments are accepted. A right angle is 90 and a full turn is four times this value.

```basic
Deg:sin 90◢
```

## Rad

`Rad`　Setting statement, no return value　fx-9860GII / fx-9860GIII

Select radians as the active angle unit. No arguments are accepted. A right angle is (π/2) and a full turn is four times this value.

```basic
Rad:sin (π/2)◢
```

## Gra

`Gra`　Setting statement, no return value　fx-9860GII / fx-9860GIII

Select grads as the active angle unit. No arguments are accepted. A right angle is 100 and a full turn is four times this value.

```basic
Gra:sin 100◢
```

## sin

`sin x`　Function　fx-9860GII / fx-9860GIII

Return the sine of real x. Its absolute value must be less than 9 billion degrees, 50 million times π radians or 10 billion grads, according to the current angle setting. The result lies between -1 and 1.

```basic
Deg:sin 30◢
```

## cos

`cos x`　Function　fx-9860GII / fx-9860GIII

Return the cosine of real x. Its absolute value must be less than 9 billion degrees, 50 million times π radians or 10 billion grads, according to the current angle setting. The result lies between -1 and 1.

```basic
Deg:cos 60◢
```

## tan

`tan x`　Function　fx-9860GII / fx-9860GIII

Return the tangent of real x. Its absolute value must be less than 9 billion degrees, 50 million times π radians or 10 billion grads, according to the current angle setting. Odd multiples of a right angle are outside the domain.

```basic
Deg:tan 45◢
```

## nPr

`n P r`　Permutation operator　fx-9860GII / fx-9860GIII

Return the number of ordered selections of r distinct objects from n, without replacement. Supply integers satisfying 0 <= r <= n with n below 10 to the power 10. The result must be below 10 to the power 100. Five people can fill two distinct roles in 20 ways.

```basic
5nPr2◢
```

## nCr

`n C r`　Combination operator　fx-9860GII / fx-9860GIII

Return the number of unordered selections of r distinct objects from n. Supply integers satisfying 0 <= r <= n with n below 10 to the power 10. The result must be below 10 to the power 100. A pair can be chosen from five people in 10 ways.

```basic
5nCr2◢
```

## EngOn

`EngOn`　Setting statement, no return value　fx-9860GII / fx-9860GIII

Enable engineering symbols for suitable powers of 1000 without changing stored values. This takes no argument. The example displays 1200 as 1.2k and then disables the symbols.

```basic
EngOn:1200◢EngOff
```

## EngOff

`EngOff`　Setting statement, no return value　fx-9860GII / fx-9860GIII

Turn off engineering symbols. This takes no argument. Subsequent results use the selected Fix, Sci or Norm format. Stored values are unchanged.

```basic
EngOff:1200◢
```

## Eng

`Eng`　Setting statement, no return value　fx-9860GII / fx-9860GIII

Toggle engineering symbols. The command takes no argument. If the current state is unknown and the program requires a particular display format, use `EngOn` or `EngOff` explicitly.

```basic
EngOff:Eng:1200◢EngOff
```

## MOD_Exp

`MOD_Exp(n,p,m)`　Function　fx-9860GII 2.11 / fx-9860GIII 3.50 / fx-FD10 Pro

Returns the remainder after dividing n raised to the power p by m. The arguments are the base, exponent and divisor, in that order. Select the exponential remainder operation from NUM. Use an integer base, a nonnegative integer exponent and a positive integer divisor. A zero divisor leaves the remainder undefined. The arguments are unchanged.

For example, start at position 0 on a cycle of length 7 and advance 2 to the fifth power, or 32 steps. The new position is 4. If the step count is already known, `MOD(32,7)` gives the same answer.

```basic
MOD_Exp(2,5,7)◢
```
