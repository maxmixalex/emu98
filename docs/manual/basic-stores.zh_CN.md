# 8. 字符串与复合值

字符串、列表和矩阵各有独立的命名空间和下标规则。把一个值写进存储区时，保存的是该次求值得到的结果。以后改变表达式中使用的变量，不会重新计算已经保存的内容。

## 字符串与表达式

```text
string_variable ::= "Str" number
string_expression ::= string_literal | string_variable
                    | string_function | string_expression "+" string_expression
```

双引号限定字符串。`Str 1` 到 `Str 20` 各保存一个字符串。两个字符串之间的 `+` 表示连接。需要按内容比较字符串时使用 `StrCmp`，其结果为数值，两个字符串相等时得到 0。

```basic
"A+1"->Str 1
3->A
Exp(Str 1)◢
8->A
Exp(Str 1)◢
```

`Str 1` 一直保存三个字符。只有执行 `Exp` 时才把它们作为表达式求值，因此两次结果分别为 4 和 9。若字符串内容不是合法的表达式，错误发生在求值时。

## 列表和矩阵下标

```text
list_element   ::= "List" list_number "[" index "]"
matrix_element ::= "Mat" name "[" row "," column "]"
```

下标从 1 开始。列表下标选取一项，矩阵下标依次指定行和列。读取越界的元素会引起维数错误。对某一项赋值不影响同一存储区的其他项。整表赋值则用右侧的结果替换原有维数和数据。

```basic
{3,5,7}->List 1
List 1->List 2
8->List 1[2]
List 2[2]◢
[[2,4][6,8]]->Mat A
Mat A[2,1]◢
```

把第一张列表赋给第二张时，复制的是三个数。改写第一张列表的第二项后，第二张列表仍保留 5。矩阵中第二行第一列的数为 6。

## 维数与存储

`Dim List 1` 的结果是长度。`Dim Mat A` 的结果是二元列表，先给行数再给列数。以 `Dim` 为赋值目标时，计算器根据新维数建立数据区。若要保留原值，应先复制到另一存储区。列表编号还取决于当前选择的列表文件，见 [File](basic-10-arrays.zh_CN.md#section-16)。
