# 绘图和像素

数学坐标由 ViewWindow 映射到绘图区。像素命令直接使用行号和列号，左上角为第 1 行、第 1 列。图形屏幕上的绘图操作会保留到清除或重绘为止。

## ViewWindow

`ViewWindow xmin,xmax,xscale,ymin,ymax,yscale`　设置语句，无返回值　fx-9860GII / fx-9860GIII

设置横纵轴的两端和刻度间距。每轴的最大、最小值不能相同。刻度间距不决定像素大小。

```basic
ViewWindow -6,6,1,-3,3,1
```

## ClrGraph

`ClrGraph`　语句，无返回值　fx-9860GII / fx-9860GIII

擦除图形屏幕，不接受范围参数。文字屏幕由 ClrText 单独清除。

```basic
ClrGraph
```

## F-Line

`F-Line x1,y1,x2,y2`　语句，无返回值　fx-9860GII / fx-9860GIII

按数学坐标连接两个端点。四个坐标均需提供数值，线段完全在视窗外时没有可见部分。

```basic
ViewWindow -5,5,1,-3,3,1:F-Line -4,-2,4,2
```

## Circle

`Circle x,y,r`　语句，无返回值　fx-9860GII / fx-9860GIII

以给定点为圆心按半径 r 作圆。半径取正值。两轴单位长度不同时，屏幕上的圆会显得扁长。

```basic
ViewWindow -63,63,10,-31,31,10:Circle 0,0,20
```

## Horizontal

`Horizontal y`　语句，无返回值　fx-9860GII / fx-9860GIII

在数值纵坐标 y 处画水平线。超出视窗的线不可见。

```basic
Horizontal 0
```

## Vertical

`Vertical x`　语句，无返回值　fx-9860GII / fx-9860GIII

在数值横坐标 x 处画垂直线。超出视窗的线不可见。

```basic
Vertical 0
```

## Text

`Text row,column,item`　语句，无返回值　fx-9860GII / fx-9860GIII

把文字或数值放在图形屏幕的指定像素位置。先写行号再写列号，起点须在绘图区内。

```basic
Text 8,12,"SPEED"
```

## PxlTest

`PxlTest(row,column)`　函数　fx-9860GII / fx-9860GIII

读取屏幕像素，点亮时返回 1，否则返回 0。行号 1 到 63，列号 1 到 127。不会改变该点。

```basic
PxlOn 10,40:PxlTest(10,40)◢
```

## RclCapt

`RclCapt n`　语句，无返回值　fx-9860GII / fx-9860GIII

显示指定捕获存储区中的画面。选择已有图像的编号，范围为 1 到 20。例中先把一幅画面存入第 1 号位置。

```basic
RclCapt 1
```

## PlotOn

`PlotOn x,y`　语句，无返回值　fx-9860GII / fx-9860GIII

点亮数学坐标 (x,y) 对应的像素。需要两个数值，视窗外的坐标无法显示。

```basic
PlotOn 0,0
```

## PlotOff

`PlotOff x,y`　语句，无返回值　fx-9860GII / fx-9860GIII

熄灭数学坐标 (x,y) 对应的像素。需要两个数值，视窗外的坐标无法显示。

```basic
PlotOff 0,0
```

## PlotChg

`PlotChg x,y`　语句，无返回值　fx-9860GII / fx-9860GIII

反转数学坐标 (x,y) 对应的像素。需要两个数值，视窗外的坐标无法显示。

```basic
PlotChg 0,0
```

## PxlOn

`PxlOn row,column`　语句，无返回值　fx-9860GII / fx-9860GIII

点亮指定行列的像素。行号须为 1 到 63，列号须为 1 到 127。

```basic
PxlOn 10,40
```

## PxlOff

`PxlOff row,column`　语句，无返回值　fx-9860GII / fx-9860GIII

熄灭指定行列的像素。行号须为 1 到 63，列号须为 1 到 127。

```basic
PxlOff 10,40
```

## PxlChg

`PxlChg row,column`　语句，无返回值　fx-9860GII / fx-9860GIII

反转指定行列的像素。行号须为 1 到 63，列号须为 1 到 127。

```basic
PxlChg 10,40
```

## Cls

`Cls`　草图命令，无参数或返回值　fx-9860G 1.11 / fx-9860GII 2.11 / fx-9860GIII 3.50

清除当前图形画面。例如在 GRAPH 中调出保存在 Pict 1 的图像后，从 SKTCH 菜单选择 Cls，画面上的图像消失。重新调出 Pict 1 仍能看到原图。删除存储的图像是另一项操作。

程序运行过程中要清屏，用 [ClrGraph](basic-12-graphics.zh_CN.md#section-2)。若要清除 Locate 写出的文字，则用 [ClrText](basic-09-console.zh_CN.md#section-7)。
