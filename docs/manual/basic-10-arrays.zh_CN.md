# 列表与统计

当前列表文件中的 List 1 至 List 26 可用来保存读数。下面的例子会替换所用的列表。若其中有需要保留的数据，请先备份。

## List

`List n[i]`　数据访问　fx-9860GII / fx-9860GIII

取出列表 n 的第 i 项。省略下标时取整个列表。下标从 1 开始。整表赋值替换已有数据，读取时下标不得超过表长。

```basic
{3,8,5}->List 1:List 1[2]◢
```

## Dim

`Dim List n`　数据访问　fx-9860GII / fx-9860GIII

返回列表长度。对矩阵使用 Dim 则返回含行数和列数的列表。向 Dim 赋正整数可重新设置列表大小，原数据会改变。

```basic
{2,5,9}->List 1:Dim List 1◢
```

## Seq

`Seq(expr,V,start,end,step)`　函数或运算符　fx-9860GII / fx-9860GIII

把一系列 V 值代入 expr，按求值次序返回列表。步长须使数列向终值靠近，项数不能超过列表容量。

```basic
Seq(I²,I,1,5,2)◢
```

## Sum

`Sum list`　函数或运算符　fx-9860GII / fx-9860GIII

返回数值列表各项的和，保留原表。例中为 18。

```basic
Sum {3,6,9}◢
```

## Prod

`Prod list`　函数或运算符　fx-9860GII / fx-9860GIII

返回数值列表各项的乘积。任一中间乘积都不能溢出。例中为 24。

```basic
Prod {2,3,4}◢
```

## Cuml

`Cuml list`　函数或运算符　fx-9860GII / fx-9860GIII

按顺序累加数值列表，返回等长的部分和列表。若累加值溢出则出错。

```basic
Cuml {2,3,4}◢
```

## Percent

`Percent list`　函数或运算符　fx-9860GII / fx-9860GIII

用各项除以总和再乘以 100，返回百分数列表。总和必须非零。

```basic
Percent {1,3}◢
```

## ΔList

`ΔList list`　函数或运算符　fx-9860GII / fx-9860GIII

返回后一项减前一项的差，结果比原表少一项。至少需要两项。

```basic
ΔList {2,7,3}◢
```

## Mean

`Mean(data[,freq])`　函数或运算符　fx-9860GII / fx-9860GIII

返回平均数。若指定频数列表，其长度须与数据列表相同，总频数须为正。例中为 4。

```basic
Mean({2,5},{1,2})◢
```

## Median

`Median(data[,freq])`　函数或运算符　fx-9860GII / fx-9860GIII

返回中位数。频数列表须与数据等长。总频数为偶数时，取中间两项的平均值。

```basic
Median({1,4,9},{5,1,2})◢
```

## Min

`Min(list)`　函数或运算符　fx-9860GII / fx-9860GIII

取一个非空实数列表的最小值。例中为 -3，原列表次序不变。

```basic
Min({2,-3,6})◢
```

## Max

`Max(list)`　函数或运算符　fx-9860GII / fx-9860GIII

取一个非空实数列表的最大值。例中为 6，原列表次序不变。

```basic
Max({2,-3,6})◢
```

## SortA

`SortA(List n[,List m,...])`　命令，无返回值　fx-9860GII / fx-9860GIII

按首表升序原地排列，其余指定列表随之交换行。列表长度必须一致。

```basic
{3,1,2}->List 1:SortA(List 1):List 1◢
```

## SortD

`SortD(List n[,List m,...])`　命令，无返回值　fx-9860GII / fx-9860GIII

按首表降序重排所有指定列表，会改写原表。参与排序的列表必须等长。

```basic
{3,1,2}->List 1:SortD(List 1):List 1◢
```

## ClrList

`ClrList [n]`　命令，无返回值　fx-9860GII / fx-9860GIII

删除当前文件指定列表的数据。编号范围为 1 到 26，也可指定 Ans。省略目标会清空所有列表。

```basic
{1,2}->List 1:ClrList 1
```
