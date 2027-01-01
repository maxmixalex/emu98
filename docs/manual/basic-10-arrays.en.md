# Lists and statistics

List 1 through List 26 belong to the active list file. Examples replace the numbered lists they use. Back up any data you need first.

## List

`List n[i]`　Data access　fx-9860GII / fx-9860GIII

Read list n in the current file, or use subscript i to read a single entry. List numbers run from 1 to 26. A list holds up to 999 items. A read requires i between 1 and the current length. Assigning a whole list replaces all previous entries.

```basic
{3,8,5}->List 1:List 1[2]◢
```

## Dim

`Dim List n`　Dimension access　fx-9860GII / fx-9860GIII

Return the length of a list or a two-item list containing a matrix's row and column counts, in that order. Assigning dimensions to `Dim` recreates the area with zero entries. Use integers from 1 to 999 for each dimension. The allocation must fit in free memory.

```basic
{2,5,9}->List 1:Dim List 1◢
```

## Seq

`Seq(expr,V,start,end,step)`　Function　fx-9860GII / fx-9860GIII

Substitute successive values of V into expr, starting at start and advancing by step. Return the results in order as a list. Include end if reached exactly. The step must be nonzero and approach the endpoint. At most 999 items can be stored.

```basic
Seq(I²,I,1,5,2)◢
```

## Sum

`Sum list`　Function　fx-9860GII / fx-9860GIII

Return the sum of a nonempty numeric list without modifying the entries. Additions must remain in range. The example gives 18.

```basic
Sum {3,6,9}◢
```

## Prod

`Prod list`　Function　fx-9860GII / fx-9860GIII

Return the product of numeric list elements. Intermediate products must stay in range. The result here is 24.

```basic
Prod {2,3,4}◢
```

## Cuml

`Cuml list`　Function　fx-9860GII / fx-9860GIII

Return a list of successive partial sums with the same length. The running total must remain in range.

```basic
Cuml {2,3,4}◢
```

## Percent

`Percent list`　Function　fx-9860GII / fx-9860GIII

Return each value as a percentage of the list total. The total must be nonzero.

```basic
Percent {1,3}◢
```

## ΔList

`ΔList list`　Function　fx-9860GII / fx-9860GIII

Return successive differences, later element minus earlier. The result has one fewer entry. Supply at least two values.

```basic
ΔList {2,7,3}◢
```

## Mean

`Mean(data[,freq])`　Function　fx-9860GII / fx-9860GIII

Return the arithmetic mean. A frequency list must match the data in length and have positive total frequency. The result here is 4.

```basic
Mean({2,5},{1,2})◢
```

## Median

`Median(data[,freq])`　Function　fx-9860GII / fx-9860GIII

Return the median of a nonempty dataset. The optional frequency list supplies a multiplicity for each value. It must match the data in length and have a positive total. For an even total, average the two central values.

```basic
Median({1,4,9},{5,1,2})◢
```

## Min

`Min(list)`　Function　fx-9860GII / fx-9860GIII

Return the smallest element of a nonempty real list. This example gives -3 without rearranging the input.

```basic
Min({2,-3,6})◢
```

## Max

`Max(list)`　Function　fx-9860GII / fx-9860GIII

Return the largest element of a nonempty real list. This example gives 6 without rearranging the input.

```basic
Max({2,-3,6})◢
```

## SortA

`SortA(List n[,List m,...])`　Statement, no return value　fx-9860GII / fx-9860GIII

Sort rows in ascending order by the first list. Supply one to six lists of equal length. The same permutation is applied to the remaining lists so the columns stay paired. This operation modifies all named lists in place.

```basic
{3,1,2}->List 1:SortA(List 1):List 1◢
```

## SortD

`SortD(List n[,List m,...])`　Statement, no return value　fx-9860GII / fx-9860GIII

Sort rows in descending order by the first list. Supply one to six lists of equal length. The same permutation is applied to the remaining lists so the columns stay paired. This operation modifies all named lists in place.

```basic
{3,1,2}->List 1:SortD(List 1):List 1◢
```

## ClrList

`ClrList [n]`　Statement, no return value　fx-9860GII / fx-9860GIII

Delete the named list in the current file. Use 1 through 26 or Ans. Omitting the target clears all lists.

```basic
{1,2}->List 1:ClrList 1
```

## File

`File n`　Setting statement, no return value　fx-9860GII / fx-9860GIII

Select list file n, an integer from 1 through 6. Each file owns 26 numbered lists. This changes the file used by subsequent operations without copying or deleting data. Here the program checks List 1 in two files and leaves the first file active.

```basic
File 1:Dim List 1◢File 2:Dim List 1◢File 1
```
