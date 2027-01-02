# Direct plots and graph functions

PRGM on the fx-9860GII 2.11 and fx-9860GIII 3.50 offers two ways to plot a curve. A `Graph` statement plots immediately in the current window. To reuse a formula, set its type, store it in a function area and use `DrawGraph`. The first method requires no prior definition of Y1. The second allows several functions to be selected. Drawing and setup statements have no return value.

Start with `ViewWindow -4,4,1,-4,4,1` for the one-line examples. Expressions must give real values at sample points. Parts of a curve outside the window are invisible. For a polar or parametric curve, also set the T,θ range and a nonzero pitch.

## Graph Y=

`Graph Y=expr`

Plot the expression as the ordinate for each X. Here the line passes through the origin with slope 1.

```basic
Graph Y=X
```

## Graph Y>

`Graph Y>expr`

Shade above the line Y=X. Points on the boundary do not satisfy the strict inequality.

```basic
Graph Y>X
```

## Graph Y<

`Graph Y<expr`

Shade below the line Y=X, excluding the line itself.

```basic
Graph Y<X
```

## Graph Y≥

`Graph Y≥expr`

Shade above Y=X including the boundary. For example, (1,1) satisfies the condition.

```basic
Graph Y≥X
```

## Graph Y≤

`Graph Y≤expr`

Shade below Y=X including the boundary. The origin belongs to the solution set.

```basic
Graph Y≤X
```

## Graph X=

`Graph X=expr`

Specify a constant abscissa. This gives a vertical line through (2,0).

```basic
Graph X=2
```

## Graph X>

`Graph X>expr`

Shade the region to the right of X=2 excluding the boundary.

```basic
Graph X>2
```

## Graph X<

`Graph X<expr`

Shade to the left of X=2. This includes the origin and excludes (2,0).

```basic
Graph X<2
```

## Graph X≥

`Graph X≥expr`

Shade the vertical line X=2 and the region to its right. The solution includes (2,0).

```basic
Graph X≥2
```

## Graph X≤

`Graph X≤expr`

Shade the vertical line X=2 and the region to its left.

```basic
Graph X≤2
```

## Graph r=

`Graph r=expr`

Sample at successive angles θ. The expression supplies the radius. This example sets radians and draws a circle of radius 2.

```basic
Rad:ViewWindow -4,4,1,-4,4,1,0,2π,0.05:Graph r=2
```

## Graph(X,Y)=(

`Graph(X,Y)=(xexpr,yexpr)`

The two expressions use the same parameter T and supply x and y in that order. The example samples a parabola from left to right.

```basic
ViewWindow -4,4,1,-4,4,1,-2,2,0.1:Graph(X,Y)=(T,T²)
```

## Graph ∫

`Graph ∫expr,lower,upper`

Plot the integrand, shade the interval and display the definite integral, here 8/3. Check for singularities before using this numerical operation.

```basic
Graph ∫X²,0,2
```

## Plot

`Plot x,y`

Specify a point in graph coordinates, x first. Line connects the two most recently plotted points.

```basic
Plot 0,0:Plot 1,2:Line
```

## Y=Type

Select a Cartesian function for subsequent registration. This setting alone draws nothing.

```basic
Y=Type
```

## r=Type

Select a polar function for subsequent registration. This setting alone draws nothing.

```basic
r=Type
```

## ParamType

Select a pair of parametric expressions Xt and Yt for subsequent registration. This setting alone draws nothing.

```basic
ParamType
```

## X=Type

Select a vertical line for subsequent registration. This setting alone draws nothing.

```basic
X=Type
```

## Y>Type

Select an inequality of the form Y>expr for subsequent registration. This setting alone draws nothing.

```basic
Y>Type
```

## Y<Type

Select an inequality of the form Y<expr for subsequent registration. This setting alone draws nothing.

```basic
Y<Type
```

## Y≥Type

Select an inequality of the form Y≥expr for subsequent registration. This setting alone draws nothing.

```basic
Y≥Type
```

## Y≤Type

Select an inequality of the form Y≤expr for subsequent registration. This setting alone draws nothing.

```basic
Y≤Type
```

## X>Type

Select an inequality of the form X>expr for subsequent registration. This setting alone draws nothing.

```basic
X>Type
```

## X<Type

Select an inequality of the form X<expr for subsequent registration. This setting alone draws nothing.

```basic
X<Type
```

## X≥Type

Select an inequality of the form X≥expr for subsequent registration. This setting alone draws nothing.

```basic
X≥Type
```

## X≤Type

Select an inequality of the form X≤expr for subsequent registration. This setting alone draws nothing.

```basic
X≤Type
```

## G SelOn

`G SelOn number`

Include the specified GRAPH area. Numbers begin at 1. Here area 1 already contains a formula. Selection leaves its contents intact.

```basic
G SelOn 1
```

## G SelOff

`G SelOff number`

Exclude the specified GRAPH area. Numbers begin at 1. Here area 1 already contains a formula. Selection leaves its contents intact.

```basic
G SelOff 1
```

## T SelOn

`T SelOn number`

Include the specified TABLE area. Numbers begin at 1. Here area 1 already contains a formula. Selection leaves its contents intact.

```basic
T SelOn 1
```

## T SelOff

`T SelOff number`

Exclude the specified TABLE area. Numbers begin at 1. Here area 1 already contains a formula. Selection leaves its contents intact.

```basic
T SelOff 1
```

## D SelOn

`D SelOn number`

Include the specified DYNA area. Numbers begin at 1. Here area 1 already contains a formula. Selection leaves its contents intact.

```basic
D SelOn 1
```

## D SelOff

`D SelOff number`

Exclude the specified DYNA area. Numbers begin at 1. Here area 1 already contains a formula. Selection leaves its contents intact.

```basic
D SelOff 1
```

## G-Connect

Join consecutive samples. Coarse sampling can bridge a discontinuity.

```basic
G-Connect:Graph Y=X²
```

## G-Plot

Draw only sample points to inspect sampling density.

```basic
G-Plot:Graph Y=X²
```

## IneqTypeAnd

Shade the intersection. Select Y>X and Y<2 in GRAPH first. Every shaded point must satisfy both.

```basic
IneqTypeAnd:DrawGraph
```

## IneqTypeOr

Shade the union. With Y>X and Y<2 selected, either condition suffices.

```basic
IneqTypeOr:DrawGraph
```

## FuncOn

Show formulas during drawing and trace.

```basic
FuncOn
```

## FuncOff

Hide formulas without hiding curves.

```basic
FuncOff
```

## SimulOn

Draw selected curves together.

```basic
SimulOn
```

## SimulOff

Draw in area number order.

```basic
SimulOff
```

## DerivOn

Include derivatives in trace and function tables.

```basic
DerivOn
```

## DerivOff

Suppress derivative display.

```basic
DerivOff
```

## S-L-Normal

Set the sketch style to normal lines. This also affects subsequent segments.

```basic
S-L-Normal:F-Line 0,0,3,2
```

## S-L-Thick

Set the sketch style to thick lines. This also affects subsequent segments.

```basic
S-L-Thick:F-Line 0,0,3,2
```

## S-L-Broken

Set the sketch style to broken lines. This also affects subsequent segments.

```basic
S-L-Broken:F-Line 0,0,3,2
```

## S-L-Dot

Set the sketch style to dotted lines. This also affects subsequent segments.

```basic
S-L-Dot:F-Line 0,0,3,2
```

## Y1

`Yk`

Use the GRPH entry in VARS for a Cartesian or inequality function. Areas run from 1 to 20. This example replaces the first. Define an area before reading it. An ordinary letter followed by a digit does not form a graph reference.

```basic
Y=Type:"X²"->\Y 1
```

## r1

`rk`

Use the GRPH entry in VARS for a polar function. Areas run from 1 to 20. This example replaces the first. Define an area before reading it. An ordinary letter followed by a digit does not form a graph reference.

```basic
r=Type:"2"->𝐫1
```

## X1

`Xk`

Use the GRPH entry in VARS for a vertical line. Areas run from 1 to 20. This example replaces the first. Define an area before reading it. An ordinary letter followed by a digit does not form a graph reference.

```basic
X=Type:"2"->\X 1
```

## Xt1

`Xtk`

Use the GRPH entry in VARS for a x component of a parametric curve. Areas run from 1 to 20. This example replaces the first. Define an area before reading it. An ordinary letter followed by a digit does not form a graph reference.

```basic
ParamType:"T"->\Xt 1:"T²"->\Yt 1
```

## Yt1

`Ytk`

Use the GRPH entry in VARS for a y component of a parametric curve. Areas run from 1 to 20. This example replaces the first. Define an area before reading it. An ordinary letter followed by a digit does not form a graph reference.

```basic
ParamType:"T"->\Xt 1:"T²"->\Yt 1
```
