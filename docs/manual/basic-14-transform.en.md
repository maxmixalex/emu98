# Matrices and vectors

Matrix names are single letters. Row and column numbers start at 1. The examples use Mat A, Mat B or Vct A. Row operations change their target in place. Evaluation functions return results.

## Mat

`Mat name[row,column]`　Data access　fx-9860GII / fx-9860GIII

Read a named matrix or select a single entry by row and column. Names run from A to Z, plus Ans. Indices start at 1 and must fit the declared dimensions. Each dimension can be at most 999, subject to available memory. Whole-matrix assignment overwrites existing data.

```basic
[[2,3][5,7]]->Mat A:Mat A[2,1]◢
```

## Trn

`Trn matrix`　Function　fx-9860GII / fx-9860GIII

Return the transpose of a defined matrix. Each original row becomes a column.

```basic
[[3,4]]->Mat A:Trn Mat A◢
```

## Det

`Det matrix`　Function　fx-9860GII / fx-9860GIII

Return the determinant. The argument must be square. The result here is -1.

```basic
[[2,3][5,7]]->Mat A:Det Mat A◢
```

## Identity

`Identity n`　Function　fx-9860GII / fx-9860GIII

Return a square matrix of order n with ones on the main diagonal and zeros elsewhere. Use an integer n from 1 through 999. The allocation for n² entries must fit in free memory.

```basic
Identity 3◢
```

## Augment

`Augment(left,right)`　Function　fx-9860GII / fx-9860GIII

Return a new matrix with the columns of right appended to left. Both matrices must have the same row count.

```basic
Augment([[1][2]],[[3][4]])◢
```

## List->Mat

`List->Mat(List n,List m,...)`　Function　fx-9860GII / fx-9860GIII

Return a matrix with equal-length lists as columns in argument order. The `\x{7F4A}` token in the example includes the opening parenthesis.

```basic
{1,2}->List 1:{3,4}->List 2:\x{7F4A}List 1,List 2)◢
```

## Mat->List

`Mat->List(matrix,column)`　Function　fx-9860GII / fx-9860GIII

Return one column as a list in row order. The column must exist. The `\x{7F4B}` token includes the opening parenthesis.

```basic
[[1,2][3,4]]->Mat A:\x{7F4B}Mat A,2)◢
```

## Ref

`Ref matrix`　Function　fx-9860GII / fx-9860GIII

Return the row echelon form of a defined matrix. Assign the result separately to retain it.

```basic
[[1,2][2,4]]->Mat A:Ref Mat A◢
```

## Rref

`Rref matrix`　Function　fx-9860GII / fx-9860GIII

Return reduced row echelon form. An augmented matrix is acceptable. The input matrix must exist.

```basic
[[1,1,5][1,-1,1]]->Mat A:Rref Mat A◢
```

## Swap

`Swap name,r,s`　Statement, no return value　fx-9860GII / fx-9860GIII

Exchange two rows of a defined matrix. Both row numbers must exist.

```basic
[[1,2][3,4]]->Mat A:Swap A,1,2:Mat A◢
```

## \*Row

`*Row k,name,r`　Statement, no return value　fx-9860GII / fx-9860GIII

Multiply row r by scalar k in place. The row must exist and products must remain in range.

```basic
[[1,2][3,4]]->Mat A:*Row 3,A,1:Mat A◢
```

## Row+

`Row+ name,r,s`　Statement, no return value　fx-9860GII / fx-9860GIII

Add row r into row s, changing the latter. Both row numbers must be valid.

```basic
[[1,2][3,4]]->Mat A:Row+ A,1,2:Mat A◢
```

## \*Row+

`*Row+ k,name,r,s`　Statement, no return value　fx-9860GII / fx-9860GIII

Add k times row r into row s. Supply valid row indexes and a numeric coefficient.

```basic
[[1,2][3,4]]->Mat A:*Row+ -3,A,1,2:Mat A◢
```

## ClrMat

`ClrMat [name]`　Statement, no return value　fx-9860GII / fx-9860GIII

Delete the matrix named by a letter A through Z or Ans. Omitting the name deletes all matrices.

```basic
Identity 2->Mat A:ClrMat A
```

## ClrVct

`ClrVct [name]`　Statement, no return value　fx-9860GII / fx-9860GIII

Delete a vector named A through Z or Ans. Omitting the name deletes all vectors. Unavailable on fx-9750GII.

```basic
ClrVct A
```
