# 12. Graphics and coordinate systems

Drawing commands use two coordinate systems. Graph coordinates scale with the viewing window and suit functions, geometric figures and data points. Screen coordinates address pixels directly, which is useful for labels, readings and fixed markers.

## Graph coordinates

```text
ViewWindow xmin,xmax,xscale,ymin,ymax,yscale
```

The first three arguments set the horizontal limits and tick interval. The last three do the same for the vertical axis. `xscale` and `yscale` specify the distance in graph units between successive ticks. Changing a tick interval leaves the visible range unchanged.

The monochrome graph area is 127 pixels wide and 63 pixels high. There are 126 intervals between the outermost column centers and 62 between the outermost row centers. Equal graph units per pixel on both axes preserve the shape of a circle.

```basic
ClrGraph
ViewWindow -6.3,6.3,1,-3.1,3.1,1
Circle 0,0,2
F-Line 0,0,2,0
PlotOn 0,2
```

Both scales give 0.1 units per pixel. The circle is centered on the display, with a radius of about 20 pixels. `F-Line` draws its rightward radius. `PlotOn` sets the pixel at the top of the circle.

## Screen coordinates

`PxlOn`, `PxlOff` and `PxlChg` take a row followed by a column. Rows increase downwards and columns increase to the right from `(1,1)` at the upper left. The center pixel is `(32,64)`. `PxlTest(row,col)` returns 1 for a set pixel and 0 otherwise.

```basic
ClrGraph
PxlOn 12,50
PxlTest(12,50)→A
PxlChg 12,50
PxlTest(12,50)→B
Text 20,5,A
Text 30,5,B
```

The program sets and then toggles the same pixel. `A` is 1 and `B` is 0. `Text row,col,item` draws text or the value of an expression at a pixel position. Allow room for the complete glyph. On the text screen [Locate](basic-09-console.en.md#section-3) works in character cells and takes the column first.

## Points, lines and circles

| Command | Effect |
| --- | --- |
| `PlotOn x,y` | Set the point in graph coordinates. |
| `PlotOff x,y` | Clear the point. |
| `PlotChg x,y` | Toggle the point. |
| `F-Line x1,y1,x2,y2` | Join two endpoints. |
| `Horizontal y` | Draw a horizontal line at y. |
| `Vertical x` | Draw a vertical line at x. |
| `Circle x,y,r` | Draw the circle with center (x,y) and radius r. |

Both `PlotChg` and `PxlChg` toggle points. Toggling the same point twice restores its former state. This lets a temporary marker move across an existing graph without erasing the underlying point.

## Joining data points

```basic
{2,4,3,6,5}→List 1
ClrGraph
ViewWindow 0,6,1,0,7,1
For 2→I To Dim List 1
F-Line I-1,List 1[I-1],I,List 1[I]
Next
```

Use the index for x and the list item for y. The loop starts at 2 because the first segment needs items 1 and 2. Five points form four segments. When changing the data supply at least two [list items](basic-10-arrays.en.md#section-1) and adjust the viewing window.

## Function and statistical graphs

`DrawGraph` plots the selected graph functions. `DrawStat` uses the current statistical graph settings and their data lists. To annotate a curve, draw the base graph first and follow it with sketch commands. `ClrGraph` between these steps clears the existing drawing as well.
