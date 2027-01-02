# 8. Putting batches in a matrix

A single index identifies a reading in a list. For two batches of five observations we want both the batch and the order of measurement. A matrix with two rows and five columns preserves both. A row represents a batch and a column holds the two observations from the same round.

## Rows before columns

This program replaces `Mat A`. Each inner pair of brackets encloses one row, with commas between values in that row.

```basic
[[18,23,21,17,21][19,20,21,19,21]]->Mat A
Mat A[1,2]◢
Mat A[2,1]◢
```

The second reading of batch one is 23. The first reading of batch two is 19. Interchanging the indices can select another perfectly valid element. Two positions known to contain different values make a good check on the order of the indices.

## Processing one batch at a time

```basic
[[18,23,21,17,21][19,20,21,19,21]]->Mat A
For 1->I To 2
0->S
For 1->J To 5
S+Mat A[I,J]->S
Next
S÷5◢
Next
```

For each fixed I, J visits the five columns of the row. Clearing S between the two loops starts a fresh total for each batch. Both means are 20, although the readings have very different spreads. The largest and smallest readings differ by six in the first batch and by only two in the second.

A separate program that computes both mean and range would be useful to both batches. We will start with one batch to establish how the programs exchange data.
