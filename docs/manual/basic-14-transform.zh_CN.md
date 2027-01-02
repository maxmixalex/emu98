# 矩阵和向量

矩阵名用单个字母表示。行、列从 1 开始。下列示例会占用 Mat A、Mat B 或 Vct A。行变换直接改写目标，求值函数只返回结果。

## Mat

`Mat name[row,column]`　数据访问　fx-9860GII / fx-9860GIII

读取指定矩阵，或按行号、列号取出其中一个元素。矩阵名可用 A 到 Z 或 Ans。行列下标从 1 开始，不能超出已设定的维数。每行与每列最多 999 项，实际容量还取决于可用内存。整矩阵赋值覆盖先前的数据。

```basic
[[2,3][5,7]]->Mat A:Mat A[2,1]◢
```

## Trn

`Trn matrix`　函数　fx-9860GII / fx-9860GIII

返回转置矩阵。原来的行变为列。输入必须是已定义的矩阵。

```basic
[[3,4]]->Mat A:Trn Mat A◢
```

## Det

`Det matrix`　函数　fx-9860GII / fx-9860GIII

计算方阵的行列式。非方阵不能作参数。例中结果为 -1。

```basic
[[2,3][5,7]]->Mat A:Det Mat A◢
```

## Identity

`Identity n`　函数　fx-9860GII / fx-9860GIII

返回主对角线各项为 1、其余为 0 的 n 阶方阵。n 为 1 到 999 的整数。存储 n² 个元素所需的空间不能超过可用内存。

```basic
Identity 3◢
```

## Augment

`Augment(left,right)`　函数　fx-9860GII / fx-9860GIII

将右矩阵的各列接到左矩阵的右侧，返回新矩阵。两矩阵必须有相同行数。

```basic
Augment([[1][2]],[[3][4]])◢
```

## List->Mat

`List->Mat(List n,List m,...)`　函数　fx-9860GII / fx-9860GIII

按参数次序将等长列表作为各列，返回新矩阵。将两列各有两项的列表合并，第一行是 1、3，第二行是 2、4。

```basic
{1,2}->List 1:{3,4}->List 2:List->Mat(List 1,List 2)◢
```

## Mat->List

`Mat->List(matrix,column)`　函数　fx-9860GII / fx-9860GIII

取矩阵的指定列，按行号顺序返回列表。列号不能超出矩阵宽度。示例取第二列，得到 {2,4}。

```basic
[[1,2][3,4]]->Mat A:Mat->List(Mat A,2)◢
```

## Ref

`Ref matrix`　函数　fx-9860GII / fx-9860GIII

返回原矩阵的行阶梯形。必须先定义矩阵，保存结果时需另行赋值。

```basic
[[1,2][2,4]]->Mat A:Ref Mat A◢
```

## Rref

`Rref matrix`　函数　fx-9860GII / fx-9860GIII

返回简化行阶梯形。增广矩阵也可作为参数。空的矩阵存储区不能参与化简。

```basic
[[1,1,5][1,-1,1]]->Mat A:Rref Mat A◢
```

## Swap

`Swap name,r,s`　语句，无返回值　fx-9860GII / fx-9860GIII

交换已定义矩阵的两行。两个行号都必须在范围内。

```basic
[[1,2][3,4]]->Mat A:Swap A,1,2:Mat A◢
```

## \*Row

`*Row k,name,r`　语句，无返回值　fx-9860GII / fx-9860GIII

将第 r 行乘以数值 k。行号须存在，乘积不能溢出。

```basic
[[1,2][3,4]]->Mat A:*Row 3,A,1:Mat A◢
```

## Row+

`Row+ name,r,s`　语句，无返回值　fx-9860GII / fx-9860GIII

把第 r 行加到第 s 行，仅改写后者。两个行号必须有效。

```basic
[[1,2][3,4]]->Mat A:Row+ A,1,2:Mat A◢
```

## \*Row+

`*Row+ k,name,r,s`　语句，无返回值　fx-9860GII / fx-9860GIII

将第 r 行的 k 倍加到第 s 行，结果写回第 s 行。行号和系数须有效。

```basic
[[1,2][3,4]]->Mat A:*Row+ -3,A,1,2:Mat A◢
```

## ClrMat

`ClrMat [name]`　语句，无返回值　fx-9860GII / fx-9860GIII

将指定矩阵从存储器中删除。可用名称 A 到 Z 或 Ans。省略名称会删除全部矩阵。

```basic
Identity 2->Mat A:ClrMat A
```

## ClrVct

`ClrVct [name]`　语句，无返回值　fx-9860GII / fx-9860GIII

删除向量。名称为 A 到 Z 或 Ans。省略时清除所有向量。fx-9750GII 无此命令。

```basic
ClrVct A
```
