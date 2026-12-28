# 12. Graphics and coordinate systems

## Graph coordinates

`ViewWindow xmin,xmax,xscale,ymin,ymax,yscale` sets the lower bound, upper bound and tick spacing for the horizontal axis and then the vertical axis. ClrGraph clears the graph.

```basic
ViewWindow -6,6,1,-3,3,1
ClrGraph
F-Line -4,-2,4,2
PlotOn 0,2
```

The line runs from (−4, −2) to (4, 2). The final statement marks (0, 2) on the vertical axis.

| Form | Parameters and effect |
| --- | --- |
| `PlotOn x,y`, `PlotOff x,y`, `PlotChg x,y` | Set, clear or invert a point |
| `F-Line x1,y1,x2,y2` | Supply two endpoints |
| `Circle x,y,r` | Supply center and radius |
| `Vertical x` or `Horizontal y` | Line at constant x or y |
| `DrawGraph` or `DrawStat` | Plot configured functions or statistical data |

## Screen coordinates

`PxlOn row,col`, `PxlOff row,col` and `PxlChg row,col` address pixels directly, row first. `PxlTest(row,col)` tests a pixel. `Text row,col,item` displays text or a number on the graph. Reverse the coordinate order for [Locate](basic-09-console.en.md) on the text screen.

[Table of contents](basic.en.md)　[‹ String operations](basic-11-strings.en.md)　[Numeric functions ›](basic-13-numbers.en.md)
