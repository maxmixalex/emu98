# 列表与矩阵

## List 与 Dim

`List n` 取出当前列表文件中的整个列表。`List n[i]` 取出第 i 项，下标从 1 开始。`Dim List n` 给出项数。给整个列表赋值会替换它原有的内容。

```basic
{3,6,9}→List 1
List 1[1]+List 1[3]→List 1[2]
List 1◢
```

只有第二项改为 12。给下标超出当前长度的元素赋值之前，应先确定列表已有足够的项。

## Seq、Sum 与 Prod

`Seq(expression,variable,start,end,step)` 依次代入变量的各个值，返回结果列表。`Sum` 求和，`Prod` 求积。

```basic
Seq(I²,I,1,5,2)→List 1
Sum List 1◢
Prod List 1◢
```

列表的三项是 1、9 和 25。和为 35，积为 225。

## Mat 与 Dim

矩阵按行给出。`Mat A[i,j]` 的两个下标依次是行号和列号，都从 1 开始。`Dim Mat A` 返回含行数和列数的列表。

```basic
[[2,4,6][1,3,5]]→Mat A
8→Mat A[2,3]
Dim Mat A◢
Mat A[2,3]◢
```

## 列与列表的转换

`List→Mat` 把等长列表按列排列，`Mat→List` 从给定矩阵取出一列。以下两次转换后 `List 3` 与 `List 2` 的内容相同，均为 `{1,4}`。

```basic
{2,3}→List 1
{1,4}→List 2
List→Mat(List 1,List 2)→Mat A
Mat→List(Mat A,2)→List 3
List 3◢
```
