# Finding a real root by bisection

<a id="section-1"></a>

## Bracket the root

Assume `f` is continuous on a closed interval. Opposite signs at the endpoints guarantee at least one zero. For `x**3 - x - 2` the values at 1 and 2 are −2 and 4. Evaluate the midpoint and retain the half that still brackets a zero.

The sign test is meaningful only on a continuous branch. For example, `1/x` changes sign between −1 and 1, but zero is a pole and there is no root in that interval. Split the domain at a known discontinuity before looking for a bracket. If an interval contains several zeros, bisection retains one sign change and can discard other zeros.

In this example `f` increases throughout the interval because `3*x*x - 1` is positive there. The bracket therefore contains exactly one root. Each iteration replaces one endpoint and halves the width. The sign of the new left value must be updated whenever the left endpoint changes.

<a id="section-2"></a>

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

| Left | Right | Midpoint | Value at midpoint | Retained interval |
| --- | --- | --- | --- | --- |
| 1 | 2 | 1.5 | −0.125 | [1.5, 2] |
| 1.5 | 2 | 1.75 | 1.609375 | [1.5, 1.75] |
| 1.5 | 1.75 | 1.625 | 0.666015625 | [1.5, 1.625] |

The first midpoint replaces the left endpoint. Both later midpoints replace the right endpoint. The code retains `fa` because it compares every new value against the left endpoint. The right endpoint value is used only for the initial admissibility test.

<a id="section-3"></a>

## Interpret the stopping test

In exact arithmetic, starting with a width of 1, thirteen halvings reduce the half-width to `1 / 16384`, smaller than the requested tolerance. This bound concerns the horizontal error. A steep function can have a residual `abs(f(root))` larger than that tolerance.

If rounding makes the midpoint equal to an endpoint, refinement stalls and this routine reports `precision`. Equal endpoint signs do not rule out roots. For example, `x*x` has a zero between −1 and 1 even though both endpoint values are 1.

After `k` halvings of an original width `w`, the midpoint error is at most `w / 2**(k + 1)` in exact arithmetic. Halving the tolerance therefore costs one extra halving once the width determines termination. The iteration limit also bounds the number of calls to `f`. This routine evaluates both endpoints once and makes at most 60 further calls.

For `lambda x: x - 1` the left endpoint of `[1, 2]` is already a root, so the midpoint is never evaluated. On `[2, 3]` both endpoint values are positive and `bisect` raises `ValueError("sign")`. On `[3, 2]` it raises `ValueError("interval")` before evaluating the function.

The residual can also bound the error. Write `r` for the exact root and `x` for the approximation. The mean value theorem gives a point `c` between them such that `f(x) = f'(c) * (x - r)`. For this cubic the derivative lies between 2 and 11 on `[1, 2]`. A residual of 0.0003 therefore bounds the horizontal error by 0.00015, ignoring rounding in the function evaluation.

This argument needs a positive lower bound for the magnitude of the derivative. With `f(x) = x**3` a residual of just one millionth at 0.01 still leaves a distance of one hundredth from the root. When only continuity and a change of sign are known, retaining the last two endpoints gives an interval enclosing a root.
