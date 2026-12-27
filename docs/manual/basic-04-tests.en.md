# Tests and branches

## Truth values

The comparisons `=`, `≠`, `<`, `>`, `≤` and `≥` yield 1 for true or 0 for false. As a condition, any nonzero number is true. Use equals for comparison.

| Expression | True when |
| --- | --- |
| `Not (A=0)` | A is nonzero |
| `(A>0) And (B>0)` | Both are true |
| `(A=0) Or (B=0)` | At least one is true |
| `(A=0) Xor (B=0)` | Exactly one is true |

And precedes Or and Xor. Use parentheses to group mixed operations.

## Condition ⇒ one statement

A false test skips one statement. In `A<0⇒0→A:B+1→B` the increment of B always runs.

## If block

Write the test after If. Then starts the true branch and an optional Else starts the false branch. Close each If with its own IfEnd.

```basic
?→A
If A≥0
Then √A→B
Else √(-A)→B
IfEnd
B◢
```

Entering −9 takes the Else branch and stores 3 in B.

[Contents](basic.en.md)　[‹ Values and operators](basic-03-values.en.md)　[Loops and exits ›](basic-05-loops.en.md)
