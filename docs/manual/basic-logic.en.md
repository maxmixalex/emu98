# Truth, quotients and remainders

The following operations apply in ordinary computation mode on the fx-9860GII 2.11 and fx-9860GIII 3.50. They return numbers without modifying the operands. Zero is false and other numbers are true. The similarly named `and`, `or` and `xor` in base calculations operate on individual bits.

## And

`a And b`

Return 1 if both conditions hold and 0 otherwise. Here 3 lies in the closed interval. Either endpoint would also pass.

```basic
3->A:0≤A And A≤5◢
```

## Or

`a Or b`

Return 1 if at least one condition holds, including when both hold. The example returns 0.

```basic
3->A:A<0 Or A>5◢
```

## Xor

`a Xor b`

Return 1 if exactly one condition holds. This example compares the signs of two nonzero values.

```basic
-2->A:3->B:(A<0) Xor (B<0)◢
```

## Not

`Not a`

Return 1 for zero and 0 otherwise. Parenthesize a comparison to negate its entire result.

```basic
3->A:Not (A=3)◢
```

## Int÷

`a Int÷ b`

Return the integer quotient of two integers. The divisor must be nonzero. There are four whole groups of five in 23. Use ordinary division for a fractional quotient.

```basic
23 Int÷ 5◢
```

## Rmdr

`a Rmdr b`

Return the remainder of integer division. Zero is an invalid divisor. For positive integers multiply the quotient by the divisor and add the remainder to reconstruct the dividend. The remainder here is 3.

```basic
23 Rmdr 5◢
```

## Rnd

`Rnd`

Round the internal result to the current display precision. Set the number of places or significant digits first. Fix alone leaves the stored number unchanged. The example rounds one third to two places and restores Norm 1.

```basic
Fix 2:1÷3:Rnd:Ans×3◢Norm 1
```

## Ans

`Ans`

Read answer memory. An expression referring to Ans uses the previous answer before the new one replaces it. Copy a value to a variable if several later calculations require it.

```basic
7×8◢Ans->A:A+1◢
```
