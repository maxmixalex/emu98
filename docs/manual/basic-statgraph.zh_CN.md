# 统计图类型、标志和数据源

在 fx-9860GII 2.11 和 fx-9860GIII 3.50 上，`S-Gph1`、`S-Gph2` 和 `S-Gph3` 各配置一幅统计图。绘图状态、类型和标志都在语句内部使用，不能单独求值。设置不返回数值。`DrawStat` 使用所有启用的图，运行下面的示例前，在 STAT 中关闭第二、三幅图。

下面用第一列保存时间，第二列保存测量值。这两列中的原数据会被替换。单变量例子只用第一列。频数位置的 1 表示每行计一次，换成列表时须为每个观测值提供对应的频数。成对数据也必须等长。

```basic
{1,2,3,4,5,6}->List 1
{2,4,7,10,12,13}->List 2
S-WindAuto
S-Gph1 DrawOn,Scatter,List 1,List 2,1,Square
DrawStat
```

下文的设置示例可以替换倒数第二行。选择回归图时，输入应当足以确定参数。数据过少、横坐标全部相同或超出模型定义域都可能使拟合失败。只需要回归系数时，使用[回归计算命令](basic-regression.zh_CN.md)。

## S-WindAuto

按统计数据选择绘图范围。图中比较多个样本时，每次自动选取的坐标范围可能不同。

```basic
S-WindAuto
```

## S-WindMan

使用手动设定的窗口。范围之外的数据不会显示。

```basic
S-WindMan:ViewWindow 0,7,1,0,14,2
```

## DrawOn

让第一幅图参加下一次 DrawStat。仍需给出图形类型和相应数据。

```basic
S-Gph1 DrawOn,Hist,List 1,1
```

## DrawOff

登记数据源但不参加绘制。测试多图时可用它逐个排除干扰。

```basic
S-Gph1 DrawOff,Hist,List 1,1
```

## Scatter

以每行的横纵坐标绘制一个点，不连接各点。末参数指定点形。

```basic
S-Gph1 DrawOn,Scatter,List 1,List 2,1,Dot
```

## xyLine

依次连结相邻两行的点。数据不会先按横坐标排序。

```basic
S-Gph1 DrawOn,xyLine,List 1,List 2,1,Dot
```

## NPPlot

绘制正态概率图，观察样本分位数与正态分布的关系。只需一列数据和标志。

```basic
S-Gph1 DrawOn,NPPlot,List 1,Square
```

## Hist

将横轴分组，柱高表示组内频数。改变组距会影响分布的外观。

```basic
S-Gph1 DrawOn,Hist,List 1,1
```

## H Start

从 VARS 的统计项读出直方图第一组的起点。先在 STAT 设置分组。

```basic
H Start◢
```

## H pitch

读取相邻直方图组界之差。组距应为正值。

```basic
H pitch◢
```

## Broken

连接各直方柱顶边的中点形成频数折线。横坐标为各组中点。

```basic
S-Gph1 DrawOn,Broken,List 1,1
```

## N-Dist

按单变量数据描绘正态分布曲线。应提供有离散程度的数据。求区间概率使用 DrawDistNorm。

```basic
S-Gph1 DrawOn,N-Dist,List 1,1
```

## MedBox

按中位数与四分位数绘制箱线图。倒数第二项为频数，末项 1 单独标出离群点，0 则关闭该选项。

```basic
S-Gph1 DrawOn,MedBox,List 1,1,1
```

## Q1Q3TypeStd

把数据按中间位置分成两组，取各组中位数作为第一和第三四分位数。该设置会改变箱体边界。

```basic
Q1Q3TypeStd
```

## Q1Q3TypeOnData

分别选累计频率刚超过 1/4 和 3/4 的观测值。两个四分位数都取自原数据。

```basic
Q1Q3TypeOnData
```

## Pie

最多使用 20 行数据，各扇区对应一行。要显示比例，使用总和为正的非负数据。

```basic
S-Gph1 DrawOn,Pie,List 1,%,None
```

## %

饼图标注各项百分比。末参数可指定输出列表，写入时会替换旧数据。

```basic
S-Gph1 DrawOn,Pie,List 1,%,None
```

## Data

按原数据标注扇区，避免将数量误读为百分数。

```basic
S-Gph1 DrawOn,Pie,List 1,Data,None
```

## None

在饼图中省去百分比输出列表，在条形图中表示未使用的系列。

```basic
S-Gph1 DrawOn,Pie,List 1,%,None
```

## Bar

并排绘制一至三列等长数据。长度不同引发 Dimension ERROR。跳过第二列而指定第三列，或与其他种类的图同时绘制，都会引发 Condition ERROR。

```basic
S-Gph1 DrawOn,Bar,List 1,List 2,None,StickLength
```

## StickLength

按列表行号排列各柱，柱高表示数值。

```basic
S-Gph1 DrawOn,Bar,List 1,None,None,StickLength
```

## StickHoriz

水平绘制条形，横向长度表示数值。

```basic
S-Gph1 DrawOn,Bar,List 1,None,None,StickHoriz
```

## Resid-List

将随后计算的回归残差写入当前文件的指定列表，编号 1 至 26。选用空闲列，以免覆盖观测数据。

```basic
Resid-List 3
```

## Resid-None

关闭残差计算。此设置不选择新的输出列表。

```basic
Resid-None
```

## Square

把散点、折线或正态概率图的标志设为方形，不改变数据值。

```basic
S-Gph1 DrawOn,Scatter,List 1,List 2,1,Square
```

## Dot

把散点、折线或正态概率图的标志设为点形，不改变数据值。

```basic
S-Gph1 DrawOn,Scatter,List 1,List 2,1,Dot
```

## Cross

把散点、折线或正态概率图的标志设为十字形，不改变数据值。

```basic
S-Gph1 DrawOn,Scatter,List 1,List 2,1,Cross
```

## Linear

拟合并绘制直线，斜率和截距由数据估计。最后一个参数指定频数。

```basic
S-Gph1 DrawOn,Linear,List 1,List 2,1
```

## Med-Med

拟合并绘制中位数回归直线，须有足够的点分为三组。最后一个参数指定频数。

```basic
S-Gph1 DrawOn,Med-Med,List 1,List 2,1
```

## Quad

拟合并绘制二次多项式，至少需要三个不同的横坐标。最后一个参数指定频数。

```basic
S-Gph1 DrawOn,Quad,List 1,List 2,1
```

## Cubic

拟合并绘制三次多项式，至少需要四个不同的横坐标。最后一个参数指定频数。

```basic
S-Gph1 DrawOn,Cubic,List 1,List 2,1
```

## Quart

拟合并绘制四次多项式，至少需要五个不同的横坐标。最后一个参数指定频数。

```basic
S-Gph1 DrawOn,Quart,List 1,List 2,1
```

## Log

拟合并绘制对数模型 a+b ln(x)，横坐标须为正。最后一个参数指定频数。

```basic
S-Gph1 DrawOn,Log,List 1,List 2,1
```

## Exp(a∙e^bx)

拟合并绘制指数模型 a exp(bx)，纵坐标须为正。最后一个参数指定频数。

```basic
S-Gph1 DrawOn,Exp(a∙e^bx),List 1,List 2,1
```

## Exp(a∙b^x)

拟合并绘制以 b 为底的指数模型，纵坐标须为正。最后一个参数指定频数。

```basic
S-Gph1 DrawOn,Exp(a∙b^x),List 1,List 2,1
```

## Power

拟合并绘制幂函数 a x^b，两列数据均须为正。最后一个参数指定频数。

```basic
S-Gph1 DrawOn,Power,List 1,List 2,1
```

## Sinusoidal

按 y=a sin(bx+c)+d 绘制周期模型。只给两列数据。绘制此图会把角度单位改为弧度，仅执行 SinReg 则不会。

```basic
{0,1,2,3,4,5,6,7,8}->List 1
{0,2,0,-2,0,2,0,-2,0}->List 2
S-Gph1 DrawOn,Sinusoidal,List 1,List 2
DrawStat
```

## Logistic

绘制 y=c/(1+a exp(-bx))，适合先增长后趋于饱和的数据。只给两列数据。未观测到弯曲趋势时难以确定饱和值。

```basic
S-Gph1 DrawOn,Logistic,List 1,List 2
```
