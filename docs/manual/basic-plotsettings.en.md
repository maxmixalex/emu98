# Windows, graph storage and styles

These commands use fx-9860GII 2.11 and fx-9860GIII 3.50 program syntax and have no numeric return. Windows, graph definitions and pictures occupy separate memories. To redraw at a new scale, retain functions. To keep the resulting image with sketched lines, store a picture. Saving replaces the selected slot. Use a slot within the stated range and check that it contains data before recalling it.

## StoV-Win

`StoV-Win n`

Save current coordinate limits and scale settings to window memory 1 through 6. Graph formulas remain in the function list.

```basic
ViewWindow -5,5,1,-3,3,1:StoV-Win 1
```

## RclV-Win

`RclV-Win n`

Restore window 1 through 6. Here an existing window is saved, temporarily changed and restored.

```basic
StoV-Win 1:ViewWindow -2,2,1,-2,2,1:RclV-Win 1
```

## StoGMEM

`StoGMEM n`

Store the relation list with graph types, styles, selection flags and one window in graph memory 1 through 20. This keeps a group of related curves together.

```basic
StoGMEM 1
```

## RclGMEM

`RclGMEM n`

Replace the active relation list and settings from graph memory 1 through 20. The example recalls slot one and draws its enabled graphs.

```basic
RclGMEM 1:DrawGraph
```

## StoPict

`StoPict n`

Save the rendered image. The PRGM syntax table specifies numbers 1 through 6, while the GRAPH PICT menu lists 20 slots. The example overwrites picture one.

```basic
ClrGraph:Circle 0,0,1:StoPict 1
```

## RclPict

`RclPict n`

Display a stored picture using the same program slot range as StoPict. Lines in the picture are pixels and are not recalculated when formulas change.

```basic
RclPict 1
```

## BG-Pict

`BG-Pict n[,a]`

Select picture 1 through 20 as background. The optional a recalls the window stored with the image. The background remains in effect for later graphs.

```basic
BG-Pict 1:DrawGraph
```

## BG-None

`BG-None`

Hide the background image while retaining its stored picture.

```basic
BG-None
```

## AxesOn

`AxesOn`

Enable axes. When the origin is outside the window, one or both axes may lie outside the display.

```basic
AxesOn:DrawGraph
```

## AxesOff

`AxesOff`

Hide the axes while retaining coordinates and window limits. This is useful for a diagram drawn without a graph frame.

```basic
AxesOff:DrawGraph
```

## GridOn

`GridOn`

Enable the grid. Changing the window scale intervals changes the grid spacing.

```basic
GridOn:DrawGraph
```

## GridOff

`GridOff`

Disable the grid without changing scale intervals.

```basic
GridOff:DrawGraph
```

## LabelOn

`LabelOn`

Show axis labels. The example also enables the axes.

```basic
AxesOn:LabelOn:DrawGraph
```

## LabelOff

`LabelOff`

Suppress axis labels. AxesOn and AxesOff separately govern the axes.

```basic
LabelOff:DrawGraph
```

## CoordOn

`CoordOn`

Enable the coordinate readout during tracing. This changes the display of coordinates, leaving the point unchanged.

```basic
CoordOn
```

## CoordOff

`CoordOff`

Hide the coordinate readout when it would obscure a curve.

```basic
CoordOff
```

## Factor

`Factor xf,yf`

Set positive horizontal and vertical zoom factors for subsequent zoom operations. This command sets the factors only.

```basic
Factor 2,2
```

## ZoomAuto

`ZoomAuto`

Adjust the window automatically from current graph data. Supply a valid function and evaluable data. Existing window parameters can change.

```basic
ZoomAuto
```

## NormalG

`NormalG n`

Assign normal lines to graph n, from 1 through 20, or to a recursion element. These examples assume Y1 is enabled.

```basic
NormalG 1:DrawGraph
```

## ThickG

`ThickG n`

Use a thick line to emphasize graph n among several curves. Graph numbers run from 1 through 20.

```basic
ThickG 1:DrawGraph
```

## BrokenThickG

`BrokenThickG n`

Use a thick broken line for graph 1 through 20 without changing its formula.

```basic
BrokenThickG 1:DrawGraph
```

## DotG

`DotG n`

Use a dotted style for the specified graph 1 through 20. The sampling interval is unchanged.

```basic
DotG 1:DrawGraph
```

## SketchNormal

`SketchNormal statement`

Draw the following sketch in normal style. Supply a complete drawing statement with its arguments.

```basic
SketchNormal Horizontal 1
```

## SketchThick

`SketchThick statement`

Draw the following statement with a thick stroke, here marking y equal to 1.

```basic
SketchThick Horizontal 1
```

## SketchBroken

`SketchBroken statement`

Use a broken stroke for the following statement, here a vertical reference line.

```basic
SketchBroken Vertical 1
```

## SketchDot

`SketchDot statement`

Use a dotted stroke for the following statement. The circle uses mathematical coordinates for centre and radius.

```basic
SketchDot Circle 0,0,1
```

## Tangent

`Tangent function,x`

Draw the tangent at x. First define Y1 as X² in GRAPH. The function and its derivative must be available at the chosen point.

```basic
Tangent \Y 1,1
```

## Normal

`Normal function,x`

Draw the normal through the specified point, perpendicular to its tangent. Use Y1 defined as X² and x equal to 1 here.

```basic
Normal \Y 1,1
```

## Inverse

`Inverse function`

Reflect a graph by exchanging the coordinates of its points. A nonmonotonic graph can yield a relation with several values at one x. Define Y1 in GRAPH first.

```basic
Inverse \Y 1
```

## Line

`Line`

Join the last two plotted points. There are no endpoint arguments. Use F-Line to specify four coordinates explicitly.

```basic
PlotOn 0,0:PlotOn 1,1:Line
```
