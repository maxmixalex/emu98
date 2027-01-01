# 函数表、递推表与图像

以下绘图命令读取计算器中已登记的公式和设置。示例在所述模式中准备数据后运行。图表替换显示内容，生成数表时会占用工作内存。

## DrawGraph

`DrawGraph`　语句，无返回值　fx-9860GII / fx-9860GIII

按当前 GRAPH 设置绘制选中的公式。无参数。先选中有效的 Y1，例如 X²。非法公式会导致求值失败。

```basic
DrawGraph
```

## DrawDyna

`DrawDyna`　语句，无返回值　fx-9860GII / fx-9860GIII

按 DYNA 的变量范围绘制动态图。无参数。先在 DYNA 选定含动态变量的式子，如 AX，并为 A 设置起点、终点和非零步长。

```basic
DrawDyna
```

## DrawStat

`DrawStat`　语句，无返回值　fx-9860GII / fx-9860GIII

按当前统计图设置绘图。无参数。例中先在 STAT 选择以 List 1 为横坐标、List 2 为纵坐标的散点图，两表须等长。

```basic
{1,2,3}->List 1:{2,4,3}->List 2:DrawStat
```

## DispF-Tbl

`DispF-Tbl`　语句，无返回值　fx-9860GII / fx-9860GIII

生成并显示当前函数表。先在 TABLE 选中有效公式，如 Y1=X²。表格范围内的步长不能为 0。

```basic
VarRange:1->F Start:5->F End:1->F pitch:DispF-Tbl
```

## DispR-Tbl

`DispR-Tbl`　语句，无返回值　fx-9860GII / fx-9860GIII

生成并显示递推表。先在 RECUR 登记递推式和初值。例中为序号 1 到 5 生成数表。初值不足时不能求出后续项。

```basic
1->R Start:5->R End:DispR-Tbl
```

## DrawWeb

`DrawWeb recurrence[,lines]`　语句，无返回值　fx-9860GII / fx-9860GIII

绘制递推蛛网图。先在 RECUR 设置一阶递推式和初值，参数中选择该递推项。省略线数时取 30。未定义的递推项无效。

```basic
DrawWeb \x{7FA1},5
```

## PlotPhase

`PlotPhase xseq,yseq`　语句，无返回值　fx-9860GII / fx-9860GIII

从递推表选取横纵坐标序列绘制相图。先为两列生成数表。所选序列没有数值时出现 Memory ERROR。

```basic
PlotPhase aₙ,bₙ
```

## VarRange

`VarRange`　设置语句，无返回值　fx-9860GII / fx-9860GIII

切换为按范围取函数表自变量。无参数。生成数表前必须设置有效起点、终点和非零步长。

```basic
VarRange:1->F Start:4->F End:1->F pitch
```

## VarList

`VarList n`　设置语句，无返回值　fx-9860GII / fx-9860GIII

切换为使用列表中的取样点生成函数表。列表号为 1 到 26，生成表格前须有数据。

```basic
{1,2,4}->List 1:VarList 1
```

## DrawFTG-Con

`DrawFTG-Con`　语句，无返回值　fx-9860GII / fx-9860GIII

按函数值绘图，将相邻点用线段连接。无参数。在 TABLE 选中 Y1=X²，取样范围为 1 到 5，步长为 1。无有效表格时不能生成预期图像。

```basic
DrawFTG-Con
```

## DrawFTG-Plt

`DrawFTG-Plt`　语句，无返回值　fx-9860GII / fx-9860GIII

按函数值绘图，只标出各点。无参数。在 TABLE 选中 Y1=X²，取样范围为 1 到 5，步长为 1。无有效表格时不能生成预期图像。

```basic
DrawFTG-Plt
```

## DrawR-Con

`DrawR-Con`　语句，无返回值　fx-9860GII / fx-9860GIII

按递推项绘图，将相邻点用线段连接。无参数。在 RECUR 定义首项为 1、每步加 2 的递推式。无有效表格时不能生成预期图像。

```basic
DrawR-Con
```

## DrawR-Plt

`DrawR-Plt`　语句，无返回值　fx-9860GII / fx-9860GIII

按递推项绘图，只标出各点。无参数。在 RECUR 定义首项为 1、每步加 2 的递推式。无有效表格时不能生成预期图像。

```basic
DrawR-Plt
```

## DrawRΣ-Con

`DrawRΣ-Con`　语句，无返回值　fx-9860GII / fx-9860GIII

按递推项的部分和绘图，将相邻点用线段连接。无参数。在 RECUR 定义首项为 1、每步加 2 的递推式，并生成部分和列。无有效表格时不能生成预期图像。

```basic
DrawRΣ-Con
```

## DrawRΣ-Plt

`DrawRΣ-Plt`　语句，无返回值　fx-9860GII / fx-9860GIII

按递推项的部分和绘图，只标出各点。无参数。在 RECUR 定义首项为 1、每步加 2 的递推式，并生成部分和列。无有效表格时不能生成预期图像。

```basic
DrawRΣ-Plt
```
