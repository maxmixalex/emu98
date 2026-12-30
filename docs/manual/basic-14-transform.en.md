# 14. Statistics and matrix operations

The examples use the notation in [Lists and matrices](basic-10-arrays.en.md). A program can process a whole series of observations at once or assemble several series into a matrix with each row representing one observation.

## List results

Assume `{2,5,9}→List 1`. Each row uses the same original list and leaves it unchanged.

| Expression | Result | Meaning |
| --- | --- | --- |
| `Min(List 1)`  `Max(List 1)` | 2, 9 | Minimum and maximum |
| `Sum List 1`  `Prod List 1` | 16, 90 | Sum and product |
| `Mean(List 1)` | 16÷3 | Arithmetic mean |
| `Median(List 1)` | 5 | Median |
| `Cuml List 1` | `{2,7,16}` | Running totals |
| `ΔList 1` | `{3,4}` | Each item minus its predecessor |

`Cuml` preserves the item count. `ΔList` needs at least two entries and returns one fewer item. Taking differences of running totals recovers all original values except the first. Prepend a zero to recover that first value as well.

```basic
{2,5,9}→List 1
Cuml List 1→List 2
{0}→List 3
Augment(List 3,List 2)→List 4
ΔList 4→List 5
List 5◢
```

## Mutation and return values

| Form | Effect |
| --- | --- |
| `SortA(List 1,List 2)` | Sort both lists in ascending order of the first. |
| `SortD(List 1,List 2)` | Perform the corresponding descending sort. |
| `Trn Mat A` | Return the transpose, exchanging rows and columns. |
| `Identity 3` | Return the order-three identity matrix. |
| `Augment(Mat A,Mat B)` | Join matrices horizontally. The row counts must match. |

`SortA` and `SortD` reorder lists in place. Supply one to six lists of equal length. Only the first determines the ordering. Copy the lists first to preserve the input order.

```basic
{32,18,25}→List 1
{101,102,103}→List 2
SortA(List 1,List 2)
List 2[1]◢
```

The readings become 18, 25 and 32 and their identifiers become 102, 103 and 101. The display shows 102, the identifier for the smallest reading. Sorting the two lists independently would destroy the pairing.

## Dimension checks

Matrix addition and subtraction require identical shapes. In `Mat A×Mat B`, the number of columns of A must equal the number of rows of B. An m by n matrix multiplied by an n by p matrix gives an m by p matrix. Each entry is the dot product of a row on the left with a column on the right.

```basic
[[1,2,3][4,5,6]]→Mat A
Trn Mat A→Mat B
Mat A×Mat B→Mat C
Mat C[1,2]◢
```

A is 2 by 3, B is 3 by 2 and C is 2 by 2. The entry in row 1, column 2 is `1×4+2×5+3×6`, giving 32. The reverse product also exists but is 3 by 3. Use `Dim Mat A` and `Dim Mat B` to inspect the operands.

## Median with frequencies

`Median(values,frequencies)` uses the second list to specify the number of occurrences of each value in the first. Both lists must have the same length and corresponding items form pairs.

```basic
{10,20,30}→List 1
{1,2,5}→List 2
Median(List 1)◢
Median(List 1,List 2)◢
```

Without frequencies the median of the three numbers is 20. Including frequencies gives eight observations. In sorted order the fourth and fifth are both 30, so the median is 30. The three counts suffice without building a list of eight observations.

## Row operations

These commands modify the matrix directly. Supply the letter alone as the matrix name, for example `A`. Rows are numbered from 1. In commands with a plus sign the last row specified receives the result.

| Command | Operation on matrix A |
| --- | --- |
| `Swap A,1,2` | Exchange rows 1 and 2. |
| `*Row 3,A,1` | Multiply row 1 by 3. |
| `Row+ A,1,2` | Add row 1 to row 2. |
| `*Row+ 3,A,1,2` | Add three times row 1 to row 2. |

## Solving a system with an augmented matrix

Consider `x+y=5` and `2x-y=1`. Store the coefficients in A and the constants in B. Append the column of constants to the right of the coefficient matrix.

```basic
[[1,1][2,-1]]→Mat A
[[5][1]]→Mat B
Augment(Mat A,Mat B)→Mat C
Rref Mat C→Mat D
Mat D[1,3]◢
Mat D[2,3]◢
```

`Rref` returns reduced row echelon form. Here the first two columns form the identity matrix and the last column gives 2 and 3 for `x` and `y`. Substitution gives `2+3=5` and `2×2-3=1`. A row with all zero coefficients but a nonzero constant represents a contradiction, so that system has no solution.

Use `Ref` if row echelon form alone is sufficient. `Det Mat A` gives the determinant of a square matrix. In this case it is −3, so the coefficient matrix is invertible. Take the determinant of the coefficient matrix before appending the constants, since the augmented matrix is no longer square.
