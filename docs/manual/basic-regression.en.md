# Descriptive statistics, fits and statistical plots

These STAT and PRGM forms follow the fx-9860GII 2.11 and fx-9860GIII 3.50 guides. The examples overwrite named lists in the current file. Paired observations and frequencies must align by row. A final frequency of 1 counts each item once. A frequency list of matching length can supply separate counts.

Regression statements update statistical result variables that a subsequent fit may overwrite. A polynomial needs enough distinct abscissas to determine its coefficients. No number of observations with the same abscissa can determine a slope. Nonlinear fits may also fail to converge.

## StdDev

`StdDev(data[,freq])`

Return the standard deviation for the data list. The optional second list holds frequencies, not a second observed quantity.

```basic
{2,4,6}->List 1:StdDev(List 1)◢
```

## Variance

`Variance(data[,freq])`

Return variance in squared data units. A sample of identical values has zero variance.

```basic
{3,3,3}->List 1:Variance(List 1)◢
```

## 1-Variable

`1-Variable data,freq`

Calculate single-variable statistics including count, mean and spread. The results update the one-variable statistics area. The mean here is 4.

```basic
{2,4,6}->List 1:1-Variable List 1,1
```

## 2-Variable

`2-Variable xs,ys,freq`

Compute summaries of paired observations, including the sum of products. Both columns must have the same length.

```basic
{1,2,3}->List 1:{3,5,7}->List 2
2-Variable List 1,List 2,1
```

## LinearReg(ax+b)

`LinearReg(ax+b) xs,ys,freq`

Fit a least-squares line with slope a and intercept b. Here a is 2 and b is 1.

```basic
{1,2,3}->List 1:{3,5,7}->List 2
LinearReg(ax+b) List 1,List 2,1
```

## LinearReg(a+bx)

`LinearReg(a+bx) xs,ys,freq`

Fit the same line with intercept a and slope b. The coefficient order is reversed, giving a equal to 1 and b equal to 2.

```basic
{1,2,3}->List 1:{3,5,7}->List 2
LinearReg(a+bx) List 1,List 2,1
```

## Med-MedLine

`Med-MedLine xs,ys,freq`

Use three groups ordered by x to fit a median-median line. Provide enough points to form the groups and distinct outer median x coordinates.

```basic
{1,2,3,4,5,6}->List 1:{2,3,5,8,9,10}->List 2
Med-MedLine List 1,List 2,1
```

## QuadReg

`QuadReg xs,ys,freq`

Fit a quadratic with at least three distinct abscissas. The example lies on the parabola y equal to x squared.

```basic
{1,2,3,4}->List 1:{1,4,9,16}->List 2
QuadReg List 1,List 2,1
```

## CubicReg

`CubicReg xs,ys,freq`

Fit a cubic with at least four distinct abscissas. The leading coefficient here is 1.

```basic
{0,1,2,3,4}->List 1:{0,1,8,27,64}->List 2
CubicReg List 1,List 2,1
```

## QuartReg

`QuartReg xs,ys,freq`

Fit a quartic with at least five distinct abscissas. Very large abscissas can degrade accuracy in higher powers.

```basic
{0,1,2,3,4,5}->List 1:{0,1,16,81,256,625}->List 2
QuartReg List 1,List 2,1
```

## LogReg

`LogReg xs,ys,freq`

Regress y against the natural logarithm of x. Every x must be positive.

```basic
{1,2,4,8}->List 1:{0,1,2,3}->List 2
LogReg List 1,List 2,1
```

## PowerReg

`PowerReg xs,ys,freq`

Fit a power law. Both coordinates must be positive for the logarithmic transformation. The exponent here is about 2.

```basic
{1,2,3,4}->List 1:{1,4,9,16}->List 2
PowerReg List 1,List 2,1
```

## ExpReg(a e^bx)

`ExpReg(a∙e^bx) xs,ys,freq`

Fit exponential growth with base e. All y values must be positive. Doubling each step gives an exponent coefficient close to ln 2.

```basic
{0,1,2,3}->List 1:{1,2,4,8}->List 2
ExpReg(a∙e^bx) List 1,List 2,1
```

## ExpReg(a b^x)

`ExpReg(a∙b^x) xs,ys,freq`

Fit an exponential with base b to positive y observations. The fitted base is about 2 here.

```basic
{0,1,2,3}->List 1:{1,2,4,8}->List 2
ExpReg(a∙b^x) List 1,List 2,1
```

## SinReg

`SinReg xs,ys`

Fit a sinusoid using two lists only. Supply observations covering enough of the cycle. A short arc may not determine the period reliably.

```basic
{0,1,2,3,4,5,6,7,8}->List 1
{0,2,0,-2,0,2,0,-2,0}->List 2
SinReg List 1,List 2
```

## LogisticReg

`LogisticReg xs,ys`

Fit a growth curve approaching saturation. Insufficient variation can prevent the iterative fit from producing stable parameters.

```basic
{1,2,3,4,5,6,7}->List 1
{2,5,12,25,38,45,48}->List 2
LogisticReg List 1,List 2
```

## S-Gph1

`S-Gph1 state,type,xs,ys,freq,mark`

Configure the first statistical graph. This form selects a scatter plot with square markers. DrawStat draws the configured graph.

```basic
{1,2,3}->List 1:{3,5,4}->List 2
S-Gph1 DrawOn,Scatter,List 1,List 2,1,Square
DrawStat
```

## S-Gph2

`S-Gph2 state,type,xs,ys,freq,mark`

Set the second plot. The xyLine form joins points in list order without sorting by x. Both lists must align.

```basic
{1,2,3}->List 1:{3,5,4}->List 2
S-Gph2 DrawOn,xyLine,List 1,List 2,1,Cross
DrawStat
```

## S-Gph3

`S-Gph3 state,type,xs,mark`

Configure the third statistical graph. A normal probability plot uses a single observation list and a marker. Do not supply the extra scatter-plot arguments.

```basic
{1,2,3,4,6}->List 1
S-Gph3 DrawOn,NPPlot,List 1,Square
DrawStat
```
