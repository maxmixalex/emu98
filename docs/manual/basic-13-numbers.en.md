# Numeric operations

## Integral parts and rounding

`Int` truncates towards zero. `Intg` takes the greatest integer no larger than its argument. `Frac A` is equivalent to `A-Int A`. For −3.2 the three results are −3, −4 and −0.2. `Abs` takes the absolute value.

```basic
Fix 2
2÷3→A
RndFix(A,2)→B
3×A◢
3×B◢
Norm 1
```

`Fix` sets displayed decimal places and `Sci` sets significant digits for scientific notation. `RndFix` returns a rounded value. A and B both display as 0.67. Multiplying by 3 gives 2.00 and 2.01 respectively. The last line restores normal display.

## Angle units

`Deg`, `Rad` and `Gra` select degrees, radians and grads. A right angle is 90, π÷2 or 100 respectively. Set the unit before finding the legs of a right triangle with a hypotenuse of 10 and an acute angle of 30 degrees.

```basic
Deg
10×cos 30◢
10×sin 30◢
```

## Integer arithmetic and counting

`GCD(a,b)` and `LCM(a,b)` give the greatest common divisor and least common multiple. Divide both parts of a fraction by their greatest common divisor to reduce it.

```basic
45→A:60→B
GCD(A,B)→D
A÷D◢
B÷D◢
```

`n!` multiplies the integers from 1 to n, with `0!` equal to 1. For r selections without replacement from n distinct objects, `nCr` ignores order and `nPr` counts it. Choosing three people out of eight gives 56 groups or 336 assignments to three distinct roles.

## Random numbers

`Ran#` produces a pseudorandom number greater than or equal to 0 and less than 1. `RanList#(n)` generates n such numbers. `RanInt#(low,high)` selects an integer in the inclusive interval. An optional third argument supplies a count.

```basic
RanInt#(1,6,2)→List 1
Sum List 1◢
```

The two items simulate two dice. Their sum ranges from 2 to 12.
