# Graphics

## Viewing window

`ViewWindow xmin,xmax,xscale,ymin,ymax,yscale` sets the lower bound, upper bound and tick interval for each axis. The interval determines the difference between successive tick marks. `ClrGraph` clears the graph. Across the 127 by 63 plotting area the outer pixel centres are 126 column intervals and 62 row intervals apart.

```basic
ClrGraph
ViewWindow -63,63,10,-31,31,10
Circle 0,0,20
F-Line 0,0,12,16
PlotOn 12,16
```

Adjacent pixels are one unit apart along both axes, so the circle of radius 20 appears round. The segment ends on the circle since `12²+16²=20²`.

## Graph coordinates

`PlotOn x,y`, `PlotOff x,y` and `PlotChg x,y` set, clear and toggle a point. `F-Line x1,y1,x2,y2` joins the endpoints. `Circle x,y,r` draws a circle with the given centre and radius. The horizontal coordinate increases to the right and the vertical coordinate upwards.

## Screen coordinates

`PxlOn`, `PxlOff`, `PxlChg` and `PxlTest` take a row followed by a column. Rows increase downwards. `Text row,column,item` positions text by pixel, reversing the argument order of the cell-based [Locate](basic-09-console.en.md#section-2).

```basic
ClrGraph
PxlOn 10,40
PxlTest(10,40)→A
PxlChg 10,40
PxlTest(10,40)→B
Text 20,10,A
Text 30,10,B
```

Reading the same pixel gives 1 before the toggle and 0 afterwards.
