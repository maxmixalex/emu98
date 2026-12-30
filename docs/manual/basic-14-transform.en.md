# Statistics and matrix operations

## Medians and frequencies

`Median(data[,frequencies])` uses the items in the second list as frequencies of the corresponding values in the first. The lists must have equal lengths. Without frequencies each item counts once.

```basic
{1,4,9}→List 1
{5,1,2}→List 2
Median(List 1)◢
Median(List 1,List 2)◢
```

The first calculation takes 4, the middle of three values. The second counts eight observations. Both middle values are 1.

## Products and transposes

Multiplying an m by n matrix by an n by p matrix gives an m by p matrix. `Trn` exchanges rows and columns. Multiplying a row by its transpose below gives a one-by-one matrix with the sole entry 25.

```basic
[[3,4]]→Mat A
Trn Mat A→Mat B
Mat A×Mat B→Mat C
Mat C[1,1]◢
```

## Row operations

These operations modify A in place. The last row number specifies the destination, except for an exchange which changes both rows.

| Command | Result |
| --- | --- |
| `Swap A,1,2` | Exchange rows 1 and 2 |
| `*Row 3,A,1` | Multiply row 1 by 3 |
| `Row+ A,1,2` | Add row 1 to row 2 |
| `*Row+ 3,A,1,2` | Add three times row 1 to row 2 |

`Ref` and `Rref` return row echelon and reduced row echelon form. `Det` takes the determinant of a square matrix. See [Solving simultaneous equations](basic-system.en.md).
