# 8. Strings and compound values

Strings, lists and matrices have separate names and indexing rules. Assignment stores the result of an evaluation. Changing an input variable later does not cause a stored expression's result to be recomputed.

## Strings and expressions

```text
string_variable ::= "Str" number
string_expression ::= string_literal | string_variable
                    | string_function | string_expression "+" string_expression
```

Double quotes delimit strings. Each of `Str 1` through `Str 20` holds one string. Between strings, `+` denotes concatenation. Compare the contents of two strings with `StrCmp`, which returns zero for equal strings.

```basic
"A+1"->Str 1
3->A
Exp(Str 1)◢
8->A
Exp(Str 1)◢
```

The same three characters remain in `Str 1`. Each call to `Exp` evaluates them as an expression using the current value of A, producing 4 and then 9. If the string contains an invalid expression the error occurs during evaluation.

## List and matrix subscripts

```text
list_element   ::= "List" list_number "[" index "]"
matrix_element ::= "Mat" name "[" row "," column "]"
```

Indices start at 1. A list subscript selects an element. Matrix subscripts specify the row followed by the column. Reading outside the dimensions causes a dimension error. Assignment to one entry leaves the others unchanged. Whole-list assignment replaces both the dimensions and the values.

```basic
{3,5,7}->List 1
List 1->List 2
8->List 1[2]
List 2[2]◢
[[2,4][6,8]]->Mat A
Mat A[2,1]◢
```

Assigning the first list to the second copies three numbers. Replacing the second entry of the first list leaves 5 in the second list. The entry at row 2, column 1 of the matrix is 6.

## Dimensions and storage

`Dim List 1` gives a length. `Dim Mat A` gives a two-element list containing the row count and then the column count. Assignment to `Dim` allocates storage for the new dimensions. Copy the original data elsewhere first if you need to retain them. The active list file determines which list a number identifies. See [File](basic-10-arrays.en.md#section-16).

## Shape and arithmetic

```basic
{2,4,6}->List 1
{1,3,5}->List 2
List 1×List 2->List 3
Sum List 3◢
```

Two lists multiply element by element. The result is `{2,12,30}` with sum 44. Unequal lengths prevent pairing and produce Dim ERROR. A scalar multiplier instead applies to each element. Sorting one column can destroy the correspondence between observations, so move related columns together using one common sort key.

Matrix multiplication requires as many rows on the right as there are columns on the left. The product has the rows of the left matrix and the columns of the right. Multiplying a row by a column below produces a one-by-one matrix. Two indices still select its single number.

```basic
[[2,4,6]]->Mat A
[[1][3][5]]->Mat B
Mat A×Mat B->Mat C
Mat C[1,1]◢
```

Both programs display 44. The list calculation retains all three products. Matrix multiplication sums them in the product element itself. Where vector operations are available, `DotP` provides a direct inner product.

## List files and lifetime

Each list file has 26 numbered positions. A single list can contain up to 999 cells, subject to available memory. After `File 2`, `List 1` refers to the first column of file 2. Switching back makes the original values accessible again. A file change in a subroutine affects subsequent references made by the caller.
