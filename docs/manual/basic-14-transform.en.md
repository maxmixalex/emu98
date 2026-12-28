# 14. Statistics and matrix operations

## List results

Given `{2,5,9}→List 1`, the functions below return new values. Assign the result to keep it.

| Expression | Result | Meaning |
| --- | --- | --- |
| `Sum List 1`　`Prod List 1` | 16, 90 | Sum and product |
| `Cuml List 1` | `{2,7,16}` | Running totals of the same length |
| `ΔList 1` | `{3,4}` | Consecutive differences, one fewer item |
| `Mean(List 1)`　`Median(List 1)` | 16÷3, 5 | Arithmetic mean and median |

## Mutation and return values

| Form | Target and constraints |
| --- | --- |
| `Fill(0,List 1)` | Write zeros in place and keep the length. `ClrList 1` clears the list. |
| `SortA(List 1,List 2)` | Reorder both equal-length lists by ascending List 1, preserving pairs. |
| `Trn Mat A` | Return the transpose. An m by n matrix becomes n by m. |
| `Identity 3` | Return a 3 by 3 identity matrix. |
| `Augment(Mat A,Mat B)` | Join columns. The row counts must agree. |
| `Mat A×Mat B` | Columns on the left must match rows on the right. |

## Dimension checks

```basic
[[1,2,3][4,5,6]]→Mat A
Trn Mat A→Mat B
Mat A×Mat B→Mat C
Mat C[1,2]◢
```

A is 2 by 3, B is 3 by 2 and C is 2 by 2. Row 1 dotted with column 2 gives 32. For a dimension error inspect both operands with `Dim Mat A` and `Dim Mat B`.

[Table of contents](basic.en.md)　[‹ Numeric functions](basic-13-numbers.en.md)　[Source locations and breakpoints ›](basic-15-debug.en.md)
