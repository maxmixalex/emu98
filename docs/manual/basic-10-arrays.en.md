# 10. Lists and matrices

A list is an ordered sequence. A matrix arranges values in rows and columns. Both use one-based indices. Names such as `List 1` and `Mat A` denote calculator storage that survives the end of a program.

## List

`File n` selects a list file, with `n` from 1 to 6. Each file has its own `List 1` through `List 26`. After `File 2`, for instance, `List 1` names the first list in the second file.

| Form | Effect |
| --- | --- |
| `{4,8,12}→List 1` | Replace the whole list with three entries. |
| `7→List 1[2]` | Set just the second item to 7. |
| `Dim List 1` | Read the number of items, here 3. |
| `10→Dim List 1` | Create a list of ten zeros. |
| `Fill(5,List 1)` | Keep the length and replace each entry with 5. |

A list created by specifying its dimension has 1 to 999 items. Enough free memory must remain for the result and intermediate values. Assigning a new dimension replaces the previous contents.

## Seq, Sum and Prod

```text
Seq(expression,variable,start,end,step)
```

Starting at `start`, evaluate the expression for each successive value of the variable, adding `step` each time. Stop before the next value would pass `end`. The endpoint contributes only if a step lands on it.

```basic
Seq(I²,I,1,8,2)→List 1
Sum List 1◢
Prod List 1◢
```

The values of `I` are 1, 3, 5 and 7, giving `{1,9,25,49}`. `Sum` returns 84 and `Prod` returns 11025. Neither changes the list. See also [cumulative sums and successive differences](basic-14-transform.en.md#section-1).

## Mat

Models with matrix support provide `Mat A` through `Mat Z`. The outer brackets enclose the matrix. Each inner pair encloses one row. There is no comma between rows.

```basic
[[1,2,3][4,5,6]]→Mat A
9→Mat A[2,1]
Dim Mat A→List 2
Mat A[2,1]◢
```

There are two rows and three columns, so `List 2` contains `{2,3}`. `Mat A[2,1]` originally held 4 and now displays 9. Conversely, assigning `{2,3}` to `Dim Mat B` creates a zero matrix of this shape. `Fill(1,Mat B)` sets every entry to 1.

## Converting lists and matrices

`List→Mat(` places successive lists in **columns**. All lists must be equally long. `Mat→List(` extracts one column by its one-based number.

```basic
{2,4,6}→List 1
{3,5,7}→List 2
List→Mat(List 1,List 2)→Mat A
Mat→List(Mat A,2)→List 3
List 3[3]◢
```

`Mat A` has three rows and two columns. Its first row is `[2,3]`. The second column gives `{3,5,7}`, so the program displays 7. To retrieve a row, transpose the matrix with [Trn](basic-14-transform.en.md#section-2), then extract the corresponding column.

## Answer memories and deletion

`List Ans` and `Mat Ans` hold the latest list and matrix results respectively. Assign a result to a named list or matrix before doing further calculations that would replace it.

`ClrList 1` deletes the data in list 1 and `ClrMat A` deletes matrix A. To zero the entries while retaining the dimensions, use `Fill(0,List 1)` or `Fill(0,Mat A)`.

> [!WARNING]
> Omitting the target of `ClrList` clears every list in the current list file. `ClrMat` without a name clears all matrices.
