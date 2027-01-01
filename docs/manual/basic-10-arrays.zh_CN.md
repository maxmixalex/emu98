# 列表与统计

当前列表文件中的 List 1 至 List 26 可用来保存读数。下面的例子会替换所用的列表。若其中有需要保留的数据，请先备份。

## List

`List n[i]`　数据访问　fx-9860GII / fx-9860GIII

读取当前文件中编号 n 的列表，附加下标 i 则只取第 i 项。n 为 1 到 26 的整数，每表最多 999 项。读取时 i 从 1 起，不能超过当前长度。整表赋值会替换先前的数据。

```basic
{3,8,5}->List 1:List 1[2]◢
```

## Dim

`Dim List n`　维数读写　fx-9860GII / fx-9860GIII

读取列表时返回长度，读取矩阵时按行、列次序返回两个维数。向 `Dim` 赋值会重建相应存储区，元素初值为 0。每个维数为 1 到 999 的整数，所需空间还必须在可用内存以内。

```basic
{2,5,9}->List 1:Dim List 1◢
```

## Seq

`Seq(expr,V,start,end,step)`　函数　fx-9860GII / fx-9860GIII

从 start 开始，依次把相差 step 的值代入 expr 中的变量 V，按次序返回各次结果组成的列表。恰好到达 end 时包括该项。步长须非零且朝向终值，结果最多 999 项。

```basic
Seq(I²,I,1,5,2)◢
```

## Sum

`Sum list`　函数　fx-9860GII / fx-9860GIII

返回非空数值列表的各项之和，不改变列表。加法结果须在计算范围内。例中为 18。

```basic
Sum {3,6,9}◢
```

## Prod

`Prod list`　函数　fx-9860GII / fx-9860GIII

返回数值列表各项的乘积。任一中间乘积都不能溢出。例中为 24。

```basic
Prod {2,3,4}◢
```

## Cuml

`Cuml list`　函数　fx-9860GII / fx-9860GIII

按顺序累加数值列表，返回等长的部分和列表。若累加值溢出则出错。

```basic
Cuml {2,3,4}◢
```

## Percent

`Percent list`　函数　fx-9860GII / fx-9860GIII

用各项除以总和再乘以 100，返回百分数列表。总和必须非零。

```basic
Percent {1,3}◢
```

## ΔList

`ΔList list`　函数　fx-9860GII / fx-9860GIII

返回后一项减前一项的差，结果比原表少一项。至少需要两项。

```basic
ΔList {2,7,3}◢
```

## Mean

`Mean(data[,freq])`　函数　fx-9860GII / fx-9860GIII

返回平均数。若指定频数列表，其长度须与数据列表相同，总频数须为正。例中为 4。

```basic
Mean({2,5},{1,2})◢
```

## Median

`Median(data[,freq])`　函数　fx-9860GII / fx-9860GIII

返回非空数据列表的中位数。可选的频数列表须与数据列表等长，表示相应数值各出现几次。总频数须为正。总频数为偶数时取中间两项的平均值。

```basic
Median({1,4,9},{5,1,2})◢
```

## Min

`Min(list)`　函数　fx-9860GII / fx-9860GIII

取一个非空实数列表的最小值。例中为 -3，原列表次序不变。

```basic
Min({2,-3,6})◢
```

## Max

`Max(list)`　函数　fx-9860GII / fx-9860GIII

取一个非空实数列表的最大值。例中为 6，原列表次序不变。

```basic
Max({2,-3,6})◢
```

## SortA

`SortA(List n[,List m,...])`　语句，无返回值　fx-9860GII / fx-9860GIII

以第一张列表为排序依据，按升序重排各行。可同时指定 1 到 6 张等长列表。其余各表按同样的行序交换，保留原来各行之间的对应关系。所有参与排序的列表都会被改写。

```basic
{3,1,2}->List 1:SortA(List 1):List 1◢
```

## SortD

`SortD(List n[,List m,...])`　语句，无返回值　fx-9860GII / fx-9860GIII

以第一张列表为排序依据，按降序重排各行。可同时指定 1 到 6 张等长列表。其余各表按同样的行序交换，保留原来各行之间的对应关系。所有参与排序的列表都会被改写。

```basic
{3,1,2}->List 1:SortD(List 1):List 1◢
```

## ClrList

`ClrList [n]`　语句，无返回值　fx-9860GII / fx-9860GIII

删除当前文件指定列表的数据。编号范围为 1 到 26，也可指定 Ans。省略目标会清空所有列表。

```basic
{1,2}->List 1:ClrList 1
```

## File

`File n`　设置语句，无返回值　fx-9860GII / fx-9860GIII

选择列表文件 n，n 为 1 到 6 的整数。每个文件各有 26 个编号列表。切换文件不会复制或删除数据，但往后的列表操作都以新选择的文件为准。例中依次查看两个文件的 List 1 长度，最后选中第一个文件。

```basic
File 1:Dim List 1◢File 2:Dim List 1◢File 1
```
