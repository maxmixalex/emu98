# 10. Lists and matrices

```text
list_item   ::= "List" number "[" index "]"
matrix_item ::= "Mat" name "[" row "," column "]"
```

## List

Lists in the active file are numbered 1 through 26. Element indices start at **1**.

| Form | Effect |
| --- | --- |
| `{4,8,12}→List 1` | Replace the list |
| `7→List 1[2]` | Change item 2 from 8 to 7 |
| `Dim List 1` | Read length |
| `10→Dim List 1` | Set length to 10 |
| `SortA(List 1)` and `SortD(List 1)` | Sort in place, ascending or descending |

## Seq, Sum and Prod

`Seq(expr,var,start,end,step)` evaluates an expression for each successive variable value and returns the resulting list. Sum adds the elements. Prod multiplies them. This example generates 1, 4, 9, 16 and 25 for a sum of 55.

```basic
Seq(I²,I,1,5,1)→List 1
Sum List 1→S
S◢
```

## Mat

| Form | Effect |
| --- | --- |
| `[[1,2][3,4]]→Mat A` | One row per pair of inner brackets |
| `Mat A[2,1]` | Read 3 at row 2, column 1 |
| `{2,3}→Dim Mat B` | Allocate two rows by three columns |
| `Fill(0,Mat B)` | Set all entries to zero |

**Data loss**　`ClrList 1` clears the first list and `ClrMat A` clears matrix A. Omitting the target can erase the entire group. Some models lack matrix commands.

[Table of contents](basic.en.md)　[‹ Text input and output](basic-09-console.en.md)　[String operations ›](basic-11-strings.en.md)
