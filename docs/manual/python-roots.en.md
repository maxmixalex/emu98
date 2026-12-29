# Finding a real root by bisection

[CASIO Python](python.en.md) » [Topic guides](python-howto.en.md) » Finding a real root by bisection  |  [Previous](python-howto.en.md)  |  [Next](python-sample.en.md)

## Bracket the root

Assume `f` is continuous on a closed interval. Opposite signs at the endpoints guarantee at least one zero. For `x**3 - x - 2` the values at 1 and 2 are −2 and 4. Evaluate the midpoint and retain the half that still brackets a zero.

## Implementation

```python
def f(x):
    return x * x * x - x - 2

def bisect(f, a, b, tol):
    if a >= b or tol <= 0:
        raise ValueError("interval")
    fa, fb = f(a), f(b)
    if fa == 0:
        return a
    if fb == 0:
        return b
    if (fa < 0) == (fb < 0):
        raise ValueError("sign")
    for k in range(60):
        m = a + (b - a) / 2
        fm = f(m)
        if fm == 0 or (b - a) / 2 <= tol:
            return m
        if m == a or m == b:
            break
        if (fa < 0) == (fm < 0):
            a, fa = m, fm
        else:
            b = m
    raise ValueError("precision")

root = bisect(f, 1, 2, 0.0001)
print(root, f(root))
```

The root is near 1.5214. Comparing two Boolean values tests the signs without multiplying the function values, avoiding possible overflow in that product.

## Interpret the stopping test

In exact arithmetic, starting with a width of 1, thirteen halvings reduce the half-width to `1 / 16384`, smaller than the requested tolerance. This bound concerns the horizontal error. A steep function can have a residual `abs(f(root))` larger than that tolerance.

If rounding makes the midpoint equal to an endpoint, refinement stalls and this routine reports `precision`. Equal endpoint signs do not rule out roots. For example, `x*x` has a zero between −1 and 1 even though both endpoint values are 1.
