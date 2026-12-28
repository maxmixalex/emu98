# 13. Numeric functions

Examples use real mode. See [angles and display](basic-03-values.en.md) for settings that affect results.

## Whole and fractional parts

| Input | Result | Definition |
| --- | --- | --- |
| `Abs (-2.7)` | 2.7 | Absolute value |
| `Int (-2.7)` | −2 | Truncate towards zero |
| `Intg (-2.7)` | −3 | Greatest integer at most the input |
| `Frac (-2.7)` | −0.7 | Input minus its Int result |

## Powers, exponentials and angles

| Form | Real domain or setting |
| --- | --- |
| `√(x)`　`x²` | Real roots require x ≥ 0. Squaring applies to the adjacent operand. |
| `log x`　`ln x` | Base 10 and base e respectively, x > 0 |
| `sin x`　`cos x`　`tan x` | Use the current angle unit. Tangent is undefined at zeros of cosine. |
| `GCD(a,b)`　`LCM(a,b)` | Greatest common divisor and least common multiple of integers |
| `nCr`　`nPr` | Sample without replacement for integers 0 ≤ r ≤ n. Permutations count order and combinations ignore it. |

## RanInt

`RanInt#(low,high)`　`RanInt#(low,high,count)`

Both integer endpoints are inclusive. Two arguments return one integer. A positive count requests a list. `Ran#` returns a number from zero inclusive to one exclusive.

```basic
RanInt#(1,6,2)→List 1
Sum List 1◢
```

Overwrite List 1 and display the sum of two rolls. The possible results run from 2 to 12.

[Table of contents](basic.en.md)　[‹ Graphics and coordinate systems](basic-12-graphics.en.md)　[Statistics and matrix operations ›](basic-14-transform.en.md)
