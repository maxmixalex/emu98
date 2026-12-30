# Lists and matrices

## List and Dim

`List n` retrieves a whole list in the current list file. `List n[i]` retrieves item i, starting at 1. `Dim List n` gives the number of items. Assignment to a whole list replaces its contents.

```basic
{3,6,9}→List 1
List 1[1]+List 1[3]→List 1[2]
List 1◢
```

Only the second item changes to 12. Establish a sufficient list length before writing by index.

## Seq, Sum and Prod

`Seq(expression,variable,start,end,step)` builds a list by evaluating the expression at successive values of the variable. `Sum` adds the items and `Prod` multiplies them.

```basic
Seq(I²,I,1,5,2)→List 1
Sum List 1◢
Prod List 1◢
```

The items 1, 9 and 25 have sum 35 and product 225.

## Mat and Dim

Matrix literals are written row by row. In `Mat A[i,j]` the indices give the row and column respectively, both starting at 1. `Dim Mat A` returns a list containing the numbers of rows and columns.

```basic
[[2,4,6][1,3,5]]→Mat A
8→Mat A[2,3]
Dim Mat A◢
Mat A[2,3]◢
```

## Converting columns to and from lists

`List→Mat` arranges equal-length lists as columns. `Mat→List` extracts one column. After both conversions below `List 3` and `List 2` contain the same values, `{1,4}`.

```basic
{2,3}→List 1
{1,4}→List 2
List→Mat(List 1,List 2)→Mat A
Mat→List(Mat A,2)→List 3
List 3◢
```
