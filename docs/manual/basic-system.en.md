# Solving simultaneous equations

## Forming the augmented matrix

To solve `2x+y=7` and `x-y=2`, put the coefficients of each equation in a row and keep the constants in a separate column. `Augment` joins two matrices with the same row count, appending the columns of the second to the first.

```basic
[[2,1][1,-1]]->Mat A
[[7][2]]->Mat B
Augment(Mat A,Mat B)->Mat C
Rref Mat C->Mat D
Mat D◢
```

## Reading the result

The rows are `[1,0,3]` and `[0,1,1]`. The first two columns form the identity matrix. The last column is the solution. Substitution gives `2×3+1=7` and `3-1=2`.

Change the second equation to `4x+2y=15` and reduce again. A row with all coefficients zero and a nonzero constant means there is no solution. With 14 in place of 15 the second equation is twice the first. Reduction leaves a zero row and only one independent constraint on the two unknowns.
