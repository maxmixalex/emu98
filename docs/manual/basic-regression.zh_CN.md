# 统计量、拟合与统计图

本页按 fx-9860GII 2.11 与 fx-9860GIII 3.50 的 STAT、PRGM 命令说明。每个程序使用当前列表文件，赋值会覆盖同名列表。成对数据的横坐标、纵坐标和频数必须逐项对应。最后一项为频数时，可给常数 1 表示每项只出现一次，或给一个等长的频数列表。

回归语句更新相应的统计结果变量，随后另一次拟合可能把它们覆盖。各阶多项式需要足够多的不同横坐标来确定系数；即使有很多观测，若所有横坐标相同，斜率也无法确定。非线性拟合还可能无法收敛。

## StdDev

`StdDev(data[,freq])`

返回指定列表的标准差。可选第二列给出各个值的频数，不能用观测的另一列替代。

```basic
{2,4,6}->List 1:StdDev(List 1)◢
```

## Variance

`Variance(data[,freq])`

返回方差，量纲为输入单位的平方。数据全部相同时结果为 0。

```basic
{3,3,3}->List 1:Variance(List 1)◢
```

## 1-Variable

`1-Variable data,freq`

计算一列观测的个数、均值、离散程度等统计量。结果写入单变量统计区。示例均值为 4。

```basic
{2,4,6}->List 1:1-Variable List 1,1
```

## 2-Variable

`2-Variable xs,ys,freq`

计算两列观测的汇总量，包括横纵坐标的乘积之和。两列必须等长。

```basic
{1,2,3}->List 1:{3,5,7}->List 2
2-Variable List 1,List 2,1
```

## LinearReg(ax+b)

`LinearReg(ax+b) xs,ys,freq`

最小二乘直线中 a 表示斜率，b 为截距。示例结果 a 为 2，b 为 1。

```basic
{1,2,3}->List 1:{3,5,7}->List 2
LinearReg(ax+b) List 1,List 2,1
```

## LinearReg(a+bx)

`LinearReg(a+bx) xs,ys,freq`

拟合同一条直线，但 a 取截距、b 取斜率。例中 a 为 1、b 为 2，读取系数时注意次序。

```basic
{1,2,3}->List 1:{3,5,7}->List 2
LinearReg(a+bx) List 1,List 2,1
```

## Med-MedLine

`Med-MedLine xs,ys,freq`

按横坐标位置将数据分成三组，以中位点确定直线。至少要有足够的点形成三组，且两端中位点的横坐标应不同。

```basic
{1,2,3,4,5,6}->List 1:{2,3,5,8,9,10}->List 2
Med-MedLine List 1,List 2,1
```

## QuadReg

`QuadReg xs,ys,freq`

拟合二次多项式，至少要有三个不同横坐标。示例各点位于 y 等于 x 的平方的曲线上。

```basic
{1,2,3,4}->List 1:{1,4,9,16}->List 2
QuadReg List 1,List 2,1
```

## CubicReg

`CubicReg xs,ys,freq`

拟合三次多项式，至少需要四个不同横坐标。例中三次项系数为 1。

```basic
{0,1,2,3,4}->List 1:{0,1,8,27,64}->List 2
CubicReg List 1,List 2,1
```

## QuartReg

`QuartReg xs,ys,freq`

拟合四次多项式，至少要有五个不同横坐标。横坐标过大时构造高次幂容易损失精度。

```basic
{0,1,2,3,4,5}->List 1:{0,1,16,81,256,625}->List 2
QuartReg List 1,List 2,1
```

## LogReg

`LogReg xs,ys,freq`

使用横坐标的自然对数作线性拟合。每个 x 都必须为正。

```basic
{1,2,4,8}->List 1:{0,1,2,3}->List 2
LogReg List 1,List 2,1
```

## PowerReg

`PowerReg xs,ys,freq`

拟合幂函数。横纵坐标都需要为正，才能对两列取对数。示例指数约为 2。

```basic
{1,2,3,4}->List 1:{1,4,9,16}->List 2
PowerReg List 1,List 2,1
```

## ExpReg(a e^bx)

`ExpReg(a∙e^bx) xs,ys,freq`

以自然常数为底拟合指数增长，y 须为正。例中每前进一步翻倍，指数系数约为 ln 2。

```basic
{0,1,2,3}->List 1:{1,2,4,8}->List 2
ExpReg(a∙e^bx) List 1,List 2,1
```

## ExpReg(a b^x)

`ExpReg(a∙b^x) xs,ys,freq`

将指数拟合的底数作为 b 返回。要求正的 y 数据。例中 b 约为 2。

```basic
{0,1,2,3}->List 1:{1,2,4,8}->List 2
ExpReg(a∙b^x) List 1,List 2,1
```

## SinReg

`SinReg xs,ys`

拟合周期性的正弦曲线。该形式只接收两列。应提供覆盖足够周期的观测，过短的一段不能可靠地确定周期。

```basic
{0,1,2,3,4,5,6,7,8}->List 1
{0,2,0,-2,0,2,0,-2,0}->List 2
SinReg List 1,List 2
```

## LogisticReg

`LogisticReg xs,ys`

根据两列观测拟合趋于饱和的增长曲线。若数据没有足够变化，迭代可能无法得到稳定的参数。

```basic
{1,2,3,4,5,6,7}->List 1
{2,5,12,25,38,45,48}->List 2
LogisticReg List 1,List 2
```

## S-Gph1

`S-Gph1 state,type,xs,ys,freq,mark`

定义第一幅统计图。示例设置成显示两列数据的散点图。方形点号只影响标记外观。设置完成后用 DrawStat 作图。

```basic
{1,2,3}->List 1:{3,5,4}->List 2
S-Gph1 DrawOn,Scatter,List 1,List 2,1,Square
DrawStat
```

## S-Gph2

`S-Gph2 state,type,xs,ys,freq,mark`

设置第二幅统计图。此处采用 xyLine，按列表顺序连接点，不自动按 x 排序。两表须等长。

```basic
{1,2,3}->List 1:{3,5,4}->List 2
S-Gph2 DrawOn,xyLine,List 1,List 2,1,Cross
DrawStat
```

## S-Gph3

`S-Gph3 state,type,xs,mark`

设置第三幅统计图。正态概率图 NPPlot 只需要一列观测和点号，不能照搬散点图的全部实参。

```basic
{1,2,3,4,6}->List 1
S-Gph3 DrawOn,NPPlot,List 1,Square
DrawStat
```
