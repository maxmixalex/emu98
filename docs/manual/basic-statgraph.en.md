# Statistical graph types, markers and data sources

On the fx-9860GII 2.11 and fx-9860GIII 3.50, `S-Gph1`, `S-Gph2` and `S-Gph3` configure one statistical graph each. The draw state, type and marker are arguments, with no independent values. Setup statements return no number. `DrawStat` draws all enabled graphs. Turn off graphs 2 and 3 in STAT before running these examples.

Here the first column records times and the second measurements. This replaces their old values. Single-variable examples use only the first column. Frequency 1 counts each row once. A frequency list must supply one count per observation. Paired lists must also have equal lengths.

```basic
{1,2,3,4,5,6}->List 1
{2,4,7,10,12,13}->List 2
S-WindAuto
S-Gph1 DrawOn,Scatter,List 1,List 2,1,Square
DrawStat
```

Substitute the settings below for the penultimate line. A regression requires enough information to determine the parameters. Too few observations, identical x values or observations outside the model domain can prevent a fit. For coefficients alone see [regression calculations](basic-regression.en.md).

## S-WindAuto

Choose a window from the data. Different samples may therefore appear at different scales.

```basic
S-WindAuto
```

## S-WindMan

Use the manually specified window. Observations outside it are invisible.

```basic
S-WindMan:ViewWindow 0,7,1,0,14,2
```

## DrawOn

Include the first plot in the next DrawStat. Supply its type and data as well.

```basic
S-Gph1 DrawOn,Hist,List 1,1
```

## DrawOff

Configure the data source but exclude it from drawing. This lets you isolate individual plots.

```basic
S-Gph1 DrawOff,Hist,List 1,1
```

## Scatter

Plot each x,y pair independently. The final argument selects the marker.

```basic
S-Gph1 DrawOn,Scatter,List 1,List 2,1,Dot
```

## xyLine

Join consecutive rows in list order. There is no preliminary sort by x.

```basic
S-Gph1 DrawOn,xyLine,List 1,List 2,1,Dot
```

## NPPlot

Draw a normal probability plot to compare sample quantiles with a normal distribution. Supply one list and a marker.

```basic
S-Gph1 DrawOn,NPPlot,List 1,Square
```

## Hist

Group observations into intervals and use frequency for height. Changing the interval width can alter the apparent shape.

```basic
S-Gph1 DrawOn,Hist,List 1,1
```

## H Start

Read the first class boundary from the statistical variables in VARS. Set the histogram classes in STAT first.

```basic
H Start◢
```

## H pitch

Read the distance between consecutive histogram boundaries. Use positive class widths.

```basic
H pitch◢
```

## Broken

Draw a frequency polygon by joining the top midpoints of the histogram bars. The abscissas are class centers.

```basic
S-Gph1 DrawOn,Broken,List 1,1
```

## N-Dist

Draw a normal curve from one-variable data. Use observations with nonzero spread. For an interval probability use DrawDistNorm.

```basic
S-Gph1 DrawOn,N-Dist,List 1,1
```

## MedBox

Draw a box plot using the median and quartiles. The penultimate argument is frequency. The last argument toggles separate outlier marks, 1 on and 0 off.

```basic
S-Gph1 DrawOn,MedBox,List 1,1,1
```

## Q1Q3TypeStd

Take the medians of the lower and upper halves as the first and third quartiles. This can change the box boundaries.

```basic
Q1Q3TypeStd
```

## Q1Q3TypeOnData

Use the observations at which cumulative relative frequency first exceeds 1/4 and 3/4. Both quartiles are observed values.

```basic
Q1Q3TypeOnData
```

## Pie

Use up to 20 rows, one sector per row. Use nonnegative values with a positive total for proportions.

```basic
S-Gph1 DrawOn,Pie,List 1,%,None
```

## %

Label sectors with percentages. The final argument can specify a destination list whose old contents will be replaced.

```basic
S-Gph1 DrawOn,Pie,List 1,%,None
```

## Data

Label sectors with the original quantities so counts can be read directly.

```basic
S-Gph1 DrawOn,Pie,List 1,Data,None
```

## None

Omit the percentage destination for a pie graph or an unused series for a bar graph.

```basic
S-Gph1 DrawOn,Pie,List 1,%,None
```

## Bar

Compare one to three equal-length lists. Unequal lengths cause Dimension ERROR. Skipping the second list while specifying the third or combining a bar graph with another graph type causes Condition ERROR.

```basic
S-Gph1 DrawOn,Bar,List 1,List 2,None,StickLength
```

## StickLength

Arrange bars in row order and use vertical height for the value.

```basic
S-Gph1 DrawOn,Bar,List 1,None,None,StickLength
```

## StickHoriz

Draw bars horizontally, using horizontal length for the value.

```basic
S-Gph1 DrawOn,Bar,List 1,None,None,StickHoriz
```

## Resid-List

Send subsequent regression residuals to list 1 through 26 of the current file. Choose a free column to avoid overwriting observations.

```basic
Resid-List 3
```

## Resid-None

Disable residual calculation. This setting selects no new output list.

```basic
Resid-None
```

## Square

Use a square marker in a scatter, xyLine or normal probability plot. Data values remain unchanged.

```basic
S-Gph1 DrawOn,Scatter,List 1,List 2,1,Square
```

## Dot

Use a dot marker in a scatter, xyLine or normal probability plot. Data values remain unchanged.

```basic
S-Gph1 DrawOn,Scatter,List 1,List 2,1,Dot
```

## Cross

Use a cross marker in a scatter, xyLine or normal probability plot. Data values remain unchanged.

```basic
S-Gph1 DrawOn,Scatter,List 1,List 2,1,Cross
```

## Linear

Fit and plot a straight line with fitted slope and intercept. The final argument gives the frequency.

```basic
S-Gph1 DrawOn,Linear,List 1,List 2,1
```

## Med-Med

Fit and plot a median-median line, with enough observations for three groups. The final argument gives the frequency.

```basic
S-Gph1 DrawOn,Med-Med,List 1,List 2,1
```

## Quad

Fit and plot a quadratic with at least three distinct x values. The final argument gives the frequency.

```basic
S-Gph1 DrawOn,Quad,List 1,List 2,1
```

## Cubic

Fit and plot a cubic with at least four distinct x values. The final argument gives the frequency.

```basic
S-Gph1 DrawOn,Cubic,List 1,List 2,1
```

## Quart

Fit and plot a quartic with at least five distinct x values. The final argument gives the frequency.

```basic
S-Gph1 DrawOn,Quart,List 1,List 2,1
```

## Log

Fit and plot the logarithmic model a+b ln(x) for positive x. The final argument gives the frequency.

```basic
S-Gph1 DrawOn,Log,List 1,List 2,1
```

## Exp(a∙e^bx)

Fit and plot the exponential model a exp(bx) for positive y. The final argument gives the frequency.

```basic
S-Gph1 DrawOn,Exp(a∙e^bx),List 1,List 2,1
```

## Exp(a∙b^x)

Fit and plot an exponential with base b for positive y. The final argument gives the frequency.

```basic
S-Gph1 DrawOn,Exp(a∙b^x),List 1,List 2,1
```

## Power

Fit and plot the power law a x^b for positive x and y. The final argument gives the frequency.

```basic
S-Gph1 DrawOn,Power,List 1,List 2,1
```

## Sinusoidal

Fit y=a sin(bx+c)+d to periodic data. Supply two lists only. Drawing changes the angle unit to radians. SinReg alone leaves it unchanged.

```basic
{0,1,2,3,4,5,6,7,8}->List 1
{0,2,0,-2,0,2,0,-2,0}->List 2
S-Gph1 DrawOn,Sinusoidal,List 1,List 2
DrawStat
```

## Logistic

Fit y=c/(1+a exp(-bx)) to growth approaching saturation. Supply two lists only. Without visible curvature the limiting value is hard to estimate.

```basic
S-Gph1 DrawOn,Logistic,List 1,List 2
```
