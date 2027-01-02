# Probability distributions

The PRGM distribution functions below are available on the fx-9860GII 2.11 and the fx-9860GIII and fx-9750GIII 3.50. This DIST group is unavailable on the fx-7400GII and fx-7400GIII. A normal distribution defaults to standard deviation 1 and mean 0. The default inverse normal tail is left. Standard deviations and degrees of freedom must be positive.

For a continuous distribution PD is a density. Probability is the area under that curve over an interval. For a discrete law PD gives the probability of a particular count, and CD includes its upper bound. Counts must be integers. Express probabilities as fractions of one, using values strictly between zero and one for finite continuous quantiles.

Forward calculations update statistical variable p and answer memory. Most inverse calculations update xInv, with separate destinations for inverse normal results. Supplying a list for x, for bounds or for the inverse probability argument produces a column of results in ListAns. Paired lists must align by row. Each example runs independently.

## NormPD

`NormPD(x[,sd,mean])`

Evaluate a normal density at x. The standard normal density at zero is about 0.398942. Supply standard deviation before mean.

```basic
NormPD(0)◢
```

## NormCD

`NormCD(low,high[,sd,mean])`

Return the probability between the bounds and store their standardized values in zLow and zUp. About 0.682689 lies within one standard deviation of the mean.

```basic
NormCD(-1,1)◢
```

## InvNormCD

`InvNormCD([tail,]p[,sd,mean])`

L gives the upper limit of the left tail and R the lower limit of the right tail. C stores central limits in x1InvN and x2InvN and returns the lower in Ans. Here the limits are about -1.96 and 1.96.

```basic
InvNormCD("C",0.95)◢
```

## tPD

`tPD(x,df)`

Evaluate the Student t density with df degrees of freedom. Opposite arguments give equal densities by symmetry.

```basic
tPD(1,10)◢
```

## tCD

`tCD(low,high,df)`

Return the t probability on the interval and set tLow and tUp. The interval here is symmetric about zero.

```basic
tCD(-2,2,10)◢
```

## InvTCD

`InvTCD(p,df)`

Return the t quantile for left cumulative probability p. Symmetry puts the median at zero.

```basic
InvTCD(0.5,10)◢
```

## ChiPD

`ChiPD(x,df)`

Compute a chi-square density at a nonnegative value. Behaviour near zero depends on the degrees of freedom.

```basic
ChiPD(2,4)◢
```

## ChiCD

`ChiCD(low,high,df)`

Calculate chi-square probability. The support is nonnegative, so use zero as the lower bound for a left-tail probability.

```basic
ChiCD(0,4,4)◢
```

## InvChiCD

`InvChiCD(p,df)`

Find the chi-square position with cumulative probability p. The example requests a point with 95 percent of the area to its left.

```basic
InvChiCD(0.95,4)◢
```

## FPD

`FPD(x,df1,df2)`

Compute an F density for nonnegative x. Supply numerator then denominator degrees of freedom. Interchanging them changes the distribution in general.

```basic
FPD(1,5,8)◢
```

## FCD

`FCD(low,high,df1,df2)`

Return F probability between two limits. For equal degrees of freedom, half the probability lies below one.

```basic
FCD(0,1,8,8)◢
```

## InvFCD

`InvFCD(p,df1,df2)`

Return an F quantile. The order of the two degrees of freedom is the same as for FCD.

```basic
InvFCD(0.5,8,8)◢
```

## BinomialPD

`BinomialPD([x,]n,P)`

Probability of exactly x successes in n independent trials with success probability P. The range is 0 through n. Omit x to tabulate the distribution. The example gives 0.375.

```basic
BinomialPD(2,4,0.5)◢
```

## BinomialCD

`BinomialCD([x,]n,P)`

Return the probability of at most x successes. Omit x for the cumulative table. Including zero, one and two successes gives 0.6875 here.

```basic
BinomialCD(2,4,0.5)◢
```

## InvBinomialCD

`InvBinomialCD(p,n,P)`

Find a binomial count at cumulative probability p. The last P is the individual success probability. A discrete cumulative function typically steps past the target.

```basic
InvBinomialCD(0.6,4,0.5)◢
```

## PoissonPD

`PoissonPD(x,mean)`

For a positive mean count, find the probability of x events. The count is a nonnegative integer and can be zero.

```basic
PoissonPD(0,2)◢
```

## PoissonCD

`PoissonCD(x,mean)`

Accumulate from zero through x events. Use the same observation period for mean and limit. The example includes counts up to three.

```basic
PoissonCD(3,2)◢
```

## InvPoissonCD

`InvPoissonCD(p,mean)`

Return a Poisson quantile for the target probability and positive mean. Here the count should cover at least 90 percent.

```basic
InvPoissonCD(0.9,2)◢
```

## GeoPD

`GeoPD(x,P)`

Probability that the first success occurs on trial x, counting from 1 with positive P. Two failures and one success give 0.125 here.

```basic
GeoPD(3,0.5)◢
```

## GeoCD

`GeoCD(x,P)`

Probability of a first success by trial x. The chance of at least one success in three fair trials is 0.875.

```basic
GeoCD(3,0.5)◢
```

## InvGeoCD

`InvGeoCD(p,P)`

Find the trial count corresponding to cumulative probability p. Three fair trials suffice for a target of 0.8.

```basic
InvGeoCD(0.8,0.5)◢
```

## HypergeoPD

`HypergeoPD(x,n,M,N)`

Sample n without replacement from N items including M targets. Return the probability of exactly x targets. Neither n nor M can exceed N. Exactly one target has probability 0.6 here.

```basic
HypergeoPD(1,2,2,5)◢
```

## HypergeoCD

`HypergeoCD(x,n,M,N)`

Return the probability of at most x targets. Possible counts run from max(0,n+M-N) to min(n,M). The result is 0.9 here.

```basic
HypergeoCD(1,2,2,5)◢
```

## InvHypergeoCD

`InvHypergeoCD(p,n,M,N)`

Find the target count quantile for sampling without replacement. Supply total target count and population size in that order.

```basic
InvHypergeoCD(0.8,2,2,5)◢
```

## DrawDistNorm

`DrawDistNorm low,high[,sd,mean]`

Draw the normal density, shade the interval and store its area in p and Ans. Bounds follow NormCD order.

```basic
DrawDistNorm -1,1
```

## DrawDistT

`DrawDistT low,high,df`

Draw a t density with positive degrees of freedom. Shade the interval and store the probability in p and Ans.

```basic
DrawDistT -2,2,10
```

## DrawDistChi

`DrawDistChi low,high,df`

Draw the chi-square density and shade between the limits. The probability goes to p and Ans. Start at zero for a left tail.

```basic
DrawDistChi 0,4,4
```

## DrawDistF

`DrawDistF low,high,df1,df2`

Draw an F density and mark the interval. Store the area in p and Ans. Both degrees of freedom must be positive.

```basic
DrawDistF 0,1,8,8
```
