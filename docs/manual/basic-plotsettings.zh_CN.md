# 视窗、图形存储与作图样式

以下命令采用 fx-9860GII 2.11 和 fx-9860GIII 3.50 的 PRGM 记法，均不返回数值。视窗、公式组和像素图有不同的存储区。要改动比例再画一次，需要保留函数；若只想保留一张带有手绘线的图，保存图像即可。运行存储命令会替换对应位置的内容。编号必须在相应范围内，调用前应确认位置已有数据。

## StoV-Win

`StoV-Win n`

把当前坐标范围、刻度等保存到视窗存储区 1 至 6。保存的是视窗设置，公式仍留在函数列表中。

```basic
ViewWindow -5,5,1,-3,3,1:StoV-Win 1
```

## RclV-Win

`RclV-Win n`

将第 n 组参数恢复为当前视窗，n 为 1 至 6。这里先保存旧视窗，临时改变范围，随后恢复。

```basic
StoV-Win 1:ViewWindow -2,2,1,-2,2,1:RclV-Win 1
```

## StoGMEM

`StoGMEM n`

将图形关系列表及其类型、线型、选择状态和一组视窗参数保存在图形存储区 1 至 20。用来保留一整组相互关联的曲线。

```basic
StoGMEM 1
```

## RclGMEM

`RclGMEM n`

用第 n 组已保存的图形数据替换当前图形列表和设置。例中先取回 1 号位置，再绘制其中启用的公式。

```basic
RclGMEM 1:DrawGraph
```

## StoPict

`StoPict n`

把已经画出的图像写入图片存储区。PRGM 语法表给出的编号为 1 至 6；GRAPH 的 PICT 菜单另列出 20 个位置。示例改写第 1 张图。

```basic
ClrGraph:Circle 0,0,1:StoPict 1
```

## RclPict

`RclPict n`

显示已保存的图片，程序中的编号范围同 StoPict。图上的线已是像素，改变公式不会重新计算这些线。

```basic
RclPict 1
```

## BG-Pict

`BG-Pict n[,a]`

把图片 1 至 20 设为背景。附加 a 时一并取回随图片保存的视窗参数。背景会影响后续作图。

```basic
BG-Pict 1:DrawGraph
```

## BG-None

`BG-None`

取消背景图的显示，保留图片存储区的内容。

```basic
BG-None
```

## AxesOn

`AxesOn`

开启坐标轴显示。原点在视窗以外时，可能只看到一条轴或看不到轴。

```basic
AxesOn:DrawGraph
```

## AxesOff

`AxesOff`

隐藏坐标轴，保留当前坐标系与视窗。适合把绘图区用作独立的示意图。

```basic
AxesOff:DrawGraph
```

## GridOn

`GridOn`

开启网格显示。改变视窗的刻度间隔也会改变网格间距。

```basic
GridOn:DrawGraph
```

## GridOff

`GridOff`

关闭网格，不改变刻度设置。

```basic
GridOff:DrawGraph
```

## LabelOn

`LabelOn`

开启坐标轴名称显示。例中同时打开轴。

```basic
AxesOn:LabelOn:DrawGraph
```

## LabelOff

`LabelOff`

关闭轴名称显示，坐标轴本身由 AxesOn 和 AxesOff 控制。

```basic
LabelOff:DrawGraph
```

## CoordOn

`CoordOn`

开启跟踪点的坐标显示。它控制读图时的提示，不改变点的数值。

```basic
CoordOn
```

## CoordOff

`CoordOff`

关闭坐标读数，减少读图时对曲线的遮挡。

```basic
CoordOff
```

## Factor

`Factor xf,yf`

指定横向和纵向的缩放因子。应使用有效的正因子。此命令只设定倍率。

```basic
Factor 2,2
```

## ZoomAuto

`ZoomAuto`

按当前作图数据自动调整视窗。需要有效的函数及可计算的数据；运行后原视窗参数可能改变。

```basic
ZoomAuto
```

## NormalG

`NormalG n`

为第 n 项图形指定普通线型。n 为 1 至 20，也可指定递推式元素。以下各项以已选中的 Y1 为例。

```basic
NormalG 1:DrawGraph
```

## ThickG

`ThickG n`

将第 n 项改为粗线，突出显示多条曲线中的一条。图形编号为 1 至 20。

```basic
ThickG 1:DrawGraph
```

## BrokenThickG

`BrokenThickG n`

为第 n 项设置粗虚线，n 为 1 至 20。更改的是该项的样式，函数内容不变。

```basic
BrokenThickG 1:DrawGraph
```

## DotG

`DotG n`

将图形 1 至 20 的指定项设为点线样式。它不改变函数求值的采样间隔。

```basic
DotG 1:DrawGraph
```

## SketchNormal

`SketchNormal statement`

以普通线型执行紧跟的绘图语句。需要完整的作图命令和该命令的参数。

```basic
SketchNormal Horizontal 1
```

## SketchThick

`SketchThick statement`

用粗线画出紧随其后的图形。示例用粗线标出纵坐标 1。

```basic
SketchThick Horizontal 1
```

## SketchBroken

`SketchBroken statement`

用虚线执行紧随其后的绘图语句。示例给出一条竖直参考线。

```basic
SketchBroken Vertical 1
```

## SketchDot

`SketchDot statement`

用点线绘制紧随其后的图形。圆心和半径使用数学坐标。

```basic
SketchDot Circle 0,0,1
```

## Tangent

`Tangent function,x`

画指定函数在 x 处的切线。示例先在 GRAPH 定义 Y1 为 X²。点须在函数定义域内，且要能求出该点的导数。

```basic
Tangent \Y 1,1
```

## Normal

`Normal function,x`

画过曲线上指定点且垂直于切线的法线。示例使用已定义的 Y1 为 X²，取 x 为 1。

```basic
Normal \Y 1,1
```

## Inverse

`Inverse function`

交换曲线上各点的横纵坐标来画反关系。若原函数不单调，作出的图形未必是单值函数。先在 GRAPH 定义 Y1。

```basic
Inverse \Y 1
```

## Line

`Line`

连接最近指定的两个描点。没有端点参数；需要明确指定四个坐标时使用 F-Line。

```basic
PlotOn 0,0:PlotOn 1,1:Line
```
