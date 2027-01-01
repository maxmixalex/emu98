# Lists and statistics

List 1 through List 26 belong to the active list file. Examples replace the numbered lists they use. Back up any data you need first.

## List

`List n[i]`　Data access　fx-9860GII / fx-9860GIII

Read element i of list n. Omit the subscript to read the entire list. Indexes start at 1. Assigning a complete list replaces its data. Reads must stay within its length.

```basic
{3,8,5}->List 1:List 1[2]◢
```

## Dim

`Dim List n`　Data access　fx-9860GII / fx-9860GIII

Return the list length. For a matrix, return a list of the row and column counts. Assigning a positive integer to Dim resizes a list and changes its data.

```basic
{2,5,9}->List 1:Dim List 1◢
```

## Seq

`Seq(expr,V,start,end,step)`　Function or operator　fx-9860GII / fx-9860GIII

Evaluate expr at successive values of V and return the results in order. Step towards the endpoint and stay within list capacity.

```basic
Seq(I²,I,1,5,2)◢
```

## Sum

`Sum list`　Function or operator　fx-9860GII / fx-9860GIII

Return the sum of the elements of a numeric list without changing it. The example gives 18.

```basic
Sum {3,6,9}◢
```

## Prod

`Prod list`　Function or operator　fx-9860GII / fx-9860GIII

Return the product of numeric list elements. Intermediate products must stay in range. The result here is 24.

```basic
Prod {2,3,4}◢
```

## Cuml

`Cuml list`　Function or operator　fx-9860GII / fx-9860GIII

Return a list of successive partial sums with the same length. The running total must remain in range.

```basic
Cuml {2,3,4}◢
```

## Percent

`Percent list`　Function or operator　fx-9860GII / fx-9860GIII

Return each value as a percentage of the list total. The total must be nonzero.

```basic
Percent {1,3}◢
```

## ΔList

`ΔList list`　Function or operator　fx-9860GII / fx-9860GIII

Return successive differences, later element minus earlier. The result has one fewer entry. Supply at least two values.

```basic
ΔList {2,7,3}◢
```

## Mean

`Mean(data[,freq])`　Function or operator　fx-9860GII / fx-9860GIII

Return the arithmetic mean. A frequency list must match the data in length and have positive total frequency. The result here is 4.

```basic
Mean({2,5},{1,2})◢
```

## Median

`Median(data[,freq])`　Function or operator　fx-9860GII / fx-9860GIII

Return the median. The optional frequency list must match the data length. For even total frequency, average the two central observations.

```basic
Median({1,4,9},{5,1,2})◢
```

## Min

`Min(list)`　Function or operator　fx-9860GII / fx-9860GIII

Return the smallest element of a nonempty real list. This example gives -3 without rearranging the input.

```basic
Min({2,-3,6})◢
```

## Max

`Max(list)`　Function or operator　fx-9860GII / fx-9860GIII

Return the largest element of a nonempty real list. This example gives 6 without rearranging the input.

```basic
Max({2,-3,6})◢
```

## SortA

`SortA(List n[,List m,...])`　Command, no return value　fx-9860GII / fx-9860GIII

Sort the first list in ascending order in place and apply the same row exchanges to the other named lists. Lengths must agree.

```basic
{3,1,2}->List 1:SortA(List 1):List 1◢
```

## SortD

`SortD(List n[,List m,...])`　Command, no return value　fx-9860GII / fx-9860GIII

Sort the first list in descending order and reorder every other named list in place. List lengths must agree.

```basic
{3,1,2}->List 1:SortD(List 1):List 1◢
```

## ClrList

`ClrList [n]`　Command, no return value　fx-9860GII / fx-9860GIII

Delete the named list in the current file. Use 1 through 26 or Ans. Omitting the target clears all lists.

```basic
{1,2}->List 1:ClrList 1
```
