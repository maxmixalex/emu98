# Numerical solutions, calculus and summation

In PRGM on the fx-9860GII 2.11 and fx-9860GIII 3.50 these functions accept expressions directly. X is the independent variable except for an explicit summation index. Other variables supply their current stored values. Nesting of solvers, second derivatives, sums and extrema is restricted. Evaluate independent subexpressions first when separating a calculation into stages.

Numerical methods sample finitely many points. A numerical result alone cannot establish that a function is defined throughout an interval. For example, check the existence of an integral with a vanishing denominator before computing it. Use radians in calculus involving trigonometric functions.

## Solve

`Solve(f(X),guess,a,b)`

Find a zero between lower bound a and upper bound b starting at guess. Only the positive root 2 lies in this interval. A different starting point can lead to another root. Failure to converge can produce Time Out. Substitute the result into the original expression to check the residual.

```basic
Solve(X²-4,1,0,3)◢
```

## d/dx

`d/dx(f(X),a[,tol])`

Estimate the first derivative at a from nearby samples, optionally specifying a tolerance. The slope at 3 here is 6. A one-sided domain or cusp can defeat symmetric sampling or produce a misleading value.

```basic
d/dx(X²,3)◢
```

## d²/dx²

`d²/dx²(f(X),a[,tol])`

Estimate the second derivative, 6 at 1 in this example. Differences of nearby values can magnify loss of significant digits, so a very tight tolerance may be unattainable.

```basic
d²/dx²(X^3,1)◢
```

## ∫

`∫(f(X),a,b[,tol])`

Approximate the definite integral from a to b. The example gives 4. Positive and negative areas cancel. Split rapidly oscillating functions at zeros and add the integrals. A tolerance the calculator cannot meet can result in a timeout.

```basic
∫(2×X,0,2)◢
```

## Σ

`Σ(expr,V,start,end[,step])`

Sum successive values of the expression for index V. Here the index takes 1, 3 and 5 and the squares sum to 35. Use a positive step advancing toward the upper bound. An undefined intermediate term invalidates the sum.

```basic
Σ(K²,K,1,5,2)◢
```

## FMin

`FMin(f(X),a,b[,n])`

Search for a minimum on an interval with a below b. The optional precision n is an integer from 1 to 9. Here the value 3 occurs at X equal to 2. Subdivide discontinuous or multimodal intervals and check endpoints separately.

```basic
FMin((X-2)²+3,0,4,6)◢
```

## FMax

`FMax(f(X),a,b[,n])`

Search for a maximum using precision n from 1 to 9. The example reaches 5 at X equal to 1. A singularity inside the interval can cause the search to fail.

```basic
FMax(5-(X-1)²,0,2,6)◢
```
