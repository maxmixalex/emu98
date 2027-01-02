# Graphics and pixels

ViewWindow maps mathematical coordinates into the plotting area. Pixel commands take a row and a column, with row 1 and column 1 at the upper left. Drawings remain on the graph screen until cleared or redrawn.

## ViewWindow

`ViewWindow xmin,xmax,xscale,ymin,ymax,yscale`　Setting statement, no return value　fx-9860GII / fx-9860GIII

Set the limits and tick spacing for each axis. The two limits on an axis must differ. Tick spacing does not set the size of a pixel.

```basic
ViewWindow -6,6,1,-3,3,1
```

## ClrGraph

`ClrGraph`　Statement, no return value　fx-9860GII / fx-9860GIII

Clear the graph screen. No range argument is accepted. Use ClrText separately for the text screen.

```basic
ClrGraph
```

## F-Line

`F-Line x1,y1,x2,y2`　Statement, no return value　fx-9860GII / fx-9860GIII

Draw a segment between two points in graph coordinates. Supply all four numeric coordinates. A segment outside the window may be invisible.

```basic
ViewWindow -5,5,1,-3,3,1:F-Line -4,-2,4,2
```

## Circle

`Circle x,y,r`　Statement, no return value　fx-9860GII / fx-9860GIII

Draw a circle with the given center and positive radius. Unequal axis scales distort its appearance on screen.

```basic
ViewWindow -63,63,10,-31,31,10:Circle 0,0,20
```

## Horizontal

`Horizontal y`　Statement, no return value　fx-9860GII / fx-9860GIII

Draw a horizontal line at numeric ordinate y. A line outside the window is invisible.

```basic
Horizontal 0
```

## Vertical

`Vertical x`　Statement, no return value　fx-9860GII / fx-9860GIII

Draw a vertical line at numeric abscissa x. A line outside the window is invisible.

```basic
Vertical 0
```

## Text

`Text row,column,item`　Statement, no return value　fx-9860GII / fx-9860GIII

Place text or a number at a pixel location on the graph display. Supply a valid starting row before the column.

```basic
Text 8,12,"SPEED"
```

## PxlTest

`PxlTest(row,column)`　Function　fx-9860GII / fx-9860GIII

Read a pixel without changing it. Return 1 if set and 0 otherwise. Use rows 1 to 63 and columns 1 to 127.

```basic
PxlOn 10,40:PxlTest(10,40)◢
```

## RclCapt

`RclCapt n`　Statement, no return value　fx-9860GII / fx-9860GIII

Display the image stored in capture slot n. Choose an occupied slot from 1 through 20. Store a capture in slot 1 before trying the example.

```basic
RclCapt 1
```

## PlotOn

`PlotOn x,y`　Statement, no return value　fx-9860GII / fx-9860GIII

Set the pixel at numeric graph coordinates (x,y). Points outside the window are not visible.

```basic
PlotOn 0,0
```

## PlotOff

`PlotOff x,y`　Statement, no return value　fx-9860GII / fx-9860GIII

Clear the pixel at numeric graph coordinates (x,y). Points outside the window are not visible.

```basic
PlotOff 0,0
```

## PlotChg

`PlotChg x,y`　Statement, no return value　fx-9860GII / fx-9860GIII

Toggle the pixel at numeric graph coordinates (x,y). Points outside the window are not visible.

```basic
PlotChg 0,0
```

## PxlOn

`PxlOn row,column`　Statement, no return value　fx-9860GII / fx-9860GIII

Set the addressed pixel. Supply a row in 1 to 63 and a column in 1 to 127.

```basic
PxlOn 10,40
```

## PxlOff

`PxlOff row,column`　Statement, no return value　fx-9860GII / fx-9860GIII

Clear the addressed pixel. Supply a row in 1 to 63 and a column in 1 to 127.

```basic
PxlOff 10,40
```

## PxlChg

`PxlChg row,column`　Statement, no return value　fx-9860GII / fx-9860GIII

Toggle the addressed pixel. Supply a row in 1 to 63 and a column in 1 to 127.

```basic
PxlChg 10,40
```

## Cls

`Cls`　Sketch command, no arguments or return value　fx-9860G 1.11 / fx-9860GII 2.11 / fx-9860GIII 3.50

Clears the current graph screen. In GRAPH, for instance, recall a picture stored in Pict 1 and choose Cls from the SKTCH menu. The image disappears from the display. Recall Pict 1 again and the original picture reappears. Deleting the stored picture is a separate operation.

To clear the graph screen during program execution, use [ClrGraph](basic-12-graphics.en.md#section-2). To clear text written by Locate, use [ClrText](basic-09-console.en.md#section-7).
