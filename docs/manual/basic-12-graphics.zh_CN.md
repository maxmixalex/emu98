# 绘图命令

## 视窗

`ViewWindow xmin,xmax,xscale,ymin,ymax,yscale` 依次设置两轴的下限、上限和刻度间隔。间隔只决定相邻刻度间的数值差。`ClrGraph` 清除图形。在 127 列、63 行的绘图区中，两端像素的中心相隔 126 列间距和 62 行间距。

```basic
ClrGraph
ViewWindow -63,63,10,-31,31,10
Circle 0,0,20
F-Line 0,0,12,16
PlotOn 12,16
```

两个方向上相邻像素均相差 1 个单位，因此半径 20 的圆保持圆形。线段终点在圆上，因为 `12²+16²=20²`。

## 数学坐标

`PlotOn x,y`、`PlotOff x,y` 和 `PlotChg x,y` 分别点亮、清除和反转点。`F-Line x1,y1,x2,y2` 连接两端点。`Circle x,y,r` 画圆，前两个参数给出圆心。横坐标向右增大，纵坐标向上增大。

## 屏幕坐标

`PxlOn`、`PxlOff`、`PxlChg` 和 `PxlTest` 先给行号，再给列号。行号向下增加。`Text row,column,item` 按像素放置文字，和按字符格定位的 [Locate](basic-09-console.zh_CN.md#section-2) 参数顺序正好相反。

```basic
ClrGraph
PxlOn 10,40
PxlTest(10,40)→A
PxlChg 10,40
PxlTest(10,40)→B
Text 20,10,A
Text 30,10,B
```

两次读取同一个像素，第一次为 1，反转后为 0。
