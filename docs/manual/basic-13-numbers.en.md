# Numeric functions and display settings

These examples use real mode. Values outside the domain of a function or the numeric range of the calculator cause a calculation error. Display settings persist after program exit.

## Abs

`Abs x`　Function or operator　fx-9860GII / fx-9860GIII

Return the absolute value of a real expression. The example gives 3.

```basic
Abs (-3)◢
```

## Int

`Int x`　Function or operator　fx-9860GII / fx-9860GIII

Truncate a real number towards zero. For negative operands this can differ from rounding down. The result here is -3.

```basic
Int (-3.2)◢
```

## Intg

`Intg x`　Function or operator　fx-9860GII / fx-9860GIII

Return the greatest integer no larger than real x. The example gives -4.

```basic
Intg (-3.2)◢
```

## Frac

`Frac x`　Function or operator　fx-9860GII / fx-9860GIII

Return real x minus its integer part Int x. The fractional part of a negative value retains its sign.

```basic
Frac (-3.2)◢
```

## RndFix

`RndFix(x,n)`　Function or operator　fx-9860GII / fx-9860GIII

Return x rounded to the requested decimal precision n. Subsequent operations use the rounded number itself.

```basic
3*RndFix(2/3,2)◢
```

## GCD

`GCD(a,b)`　Function or operator　fx-9860GII / fx-9860GIII

Return the greatest common divisor of two integers. Fractional operands are invalid. The example gives 15.

```basic
GCD(45,60)◢
```

## LCM

`LCM(a,b)`　Function or operator　fx-9860GII / fx-9860GIII

Return the least common multiple of two integers. The result must also be in range. The example gives 180.

```basic
LCM(45,60)◢
```

## MOD

`MOD(a,b)`　Function or operator　fx-9860GII / fx-9860GIII

Return the remainder for integer arguments. The divisor b must be nonzero. The example gives 2.

```basic
MOD(17,5)◢
```

## `!`

`n!`　Function or operator　fx-9860GII / fx-9860GIII

Return the factorial of a nonnegative integer. Zero factorial is 1. Negative arguments are invalid and large results overflow.

```basic
5!◢
```

## log

`log x`　Function or operator　fx-9860GII / fx-9860GIII

Return the base-ten logarithm of positive real x. Zero has no logarithm.

```basic
log 1000◢
```

## ln

`ln x`　Function or operator　fx-9860GII / fx-9860GIII

Return the natural logarithm of a positive real number. Nonpositive inputs are outside the real domain.

```basic
ln 1◢
```

## logab

`logab(base,x)`　Function or operator　fx-9860GII / fx-9860GIII

Return the logarithm of x to the given base. Require a positive base other than 1 and a positive x.

```basic
logab(2,8)◢
```

## Ran#

`Ran# [a]`　Function or operator　fx-9860GII / fx-9860GIII

Return a pseudo-random number. Optional sequence numbers 1 through 9 select a sequence. Argument 0 initializes the sequences. Drawing advances generator state.

```basic
Ran# 1◢
```

## RanList#

`RanList#(n[,a])`　Function or operator　fx-9860GII / fx-9860GIII

Return a list of n pseudo-random numbers. Use a positive integer count within list capacity and an optional sequence number. Advances the random sequence.

```basic
RanList#(4)◢
```

## RanInt#

`RanInt#(a,b[,n])`　Function or operator　fx-9860GII / fx-9860GIII

Draw an integer from a through b inclusive. The lower bound must not exceed the upper bound. Supply n for a list of n draws. Advances the generator.

```basic
RanInt#(1,6,3)◢
```

## RanNorm#

`RanNorm#(sigma,mu[,n])`　Function or operator　fx-9860GII / fx-9860GIII

Sample a normal distribution. Supply the positive standard deviation before the mean. Optional positive count n requests a list instead of one sample. Advances the generator.

```basic
RanNorm#(1,0,4)◢
```

## RanBin#

`RanBin#(trials,p[,n])`　Function or operator　fx-9860GII / fx-9860GIII

Draw a binomial count given a positive integer trial count and probability p between 0 and 1. Supply n for a list of n counts. Advances the generator.

```basic
RanBin#(10,0.5,4)◢
```

## Fix

`Fix n`　Command, no return value　fx-9860GII / fx-9860GIII

Set a fixed number of decimal places. Require an integer n from 0 through 9. Display rounding does not round the stored variable.

```basic
Fix 2:2/3◢Norm 1
```

## Sci

`Sci n`　Command, no return value　fx-9860GII / fx-9860GIII

Select scientific notation. Integers 1 to 9 specify significant digits and 0 selects ten digits.

```basic
Sci 3:12345◢Norm 1
```

## Norm

`Norm n`　Command, no return value　fx-9860GII / fx-9860GIII

Select normal display. The argument must be 1 or 2 and determines the threshold for switching small values to exponential form.

```basic
Norm 2:0.001◢
```

## Deg

`Deg`　Command, no return value　fx-9860GII / fx-9860GIII

Select degrees as the active angle unit. No arguments are accepted. A right angle is 90 and a full turn is four times this value.

```basic
Deg:sin 90◢
```

## Rad

`Rad`　Command, no return value　fx-9860GII / fx-9860GIII

Select radians as the active angle unit. No arguments are accepted. A right angle is (π/2) and a full turn is four times this value.

```basic
Rad:sin (π/2)◢
```

## Gra

`Gra`　Command, no return value　fx-9860GII / fx-9860GIII

Select grads as the active angle unit. No arguments are accepted. A right angle is 100 and a full turn is four times this value.

```basic
Gra:sin 100◢
```

## sin

`sin x`　Function or operator　fx-9860GII / fx-9860GIII

Interpret x in the current angle unit and return its sine. The result lies between -1 and 1.

```basic
Deg:sin 30◢
```

## cos

`cos x`　Function or operator　fx-9860GII / fx-9860GIII

Interpret x in the current angle unit and return its cosine. The result lies between -1 and 1.

```basic
Deg:cos 60◢
```

## tan

`tan x`　Function or operator　fx-9860GII / fx-9860GIII

Interpret x in the current angle unit and return its tangent. Undefined at odd multiples of a right angle.

```basic
Deg:tan 45◢
```
