# 12. A tour of the standard library

Some functions, such as `abs`, `sum` and `len`, are always at hand. Other facilities are collected in modules by purpose and brought into use by importing them. The calculator includes a small selection of modules, so a few examples give a fair idea of the tools available.

<a id="section-1"></a>

## 12.1. Mathematical functions

Starting at a point, walk three kilometres east and then four north. Pythagoras gives the straight-line distance from the starting point. The direction takes a little more thought, as we have to know on which side of the origin we are.

```python
import math

east, north = 3, 4
distance = math.sqrt(east**2 + north**2)
bearing = math.atan2(east, north) * 180 / math.pi
print(distance)
print("{:.1f}".format(bearing % 360))
```

The distance is 5 kilometres and the bearing about 36.9 degrees. Ordinarily `atan2(y, x)` gives an angle measured anticlockwise from the positive x axis. Supplying north as the second component and east as the first gives an angle measured from north towards east. The operation `% 360` replaces a negative angle with the equivalent nonnegative one. There is no bearing when the two points coincide.

Trigonometric functions in `math` take radians regardless of the angle setting used in other calculator modes. Inverse trigonometric functions return radians as well. See [mathematical functions](python-13-math.en.md) for the complete list and argument ranges.

<a id="section-2"></a>

## 12.2. Random choices

The module `random` can choose an item from a nonempty sequence or draw a number in a specified interval. Consider a pair of dice. Each die has six possible faces, from 1 through 6. Choosing directly from 2 through 12 would make all totals equally likely, although there are clearly more ways of rolling 7 than of rolling 2.

```python
import random

counts = [0] * 13
for i in range(360):
    a = random.randint(1, 6)
    b = random.randint(1, 6)
    counts[a + b] += 1
for total in range(2, 13):
    print(total, counts[total])
```

The first two slots in the list are deliberately unused so that indices agree with totals. Each ordered pair has probability 1/36. Six pairs total 7, so we expect 60 such throws in 360 trials, with some variation in any one run. For the endpoints used in drawing integers, see [pseudo-random numbers](python-13-random.en.md).

<a id="section-3"></a>

## 12.3. Complex numbers

Complex numbers belong to the language’s numeric types. For a vector in the plane, multiplication by the imaginary unit `1j` is a compact way to rotate it anticlockwise through a right angle.

```python
z = 3 + 4j
for i in range(4):
    print(int(z.real), int(z.imag))
    z *= 1j
print(abs(z))
```

The points begin at `(3, 4)` and continue through `(-4, 3)`, `(-3, -4)` and `(4, -3)`. Four rotations take us back to the starting point with length still 5. The built-in function `abs` takes the modulus of a complex number. The real functions in `math` expect real values, so you cannot pass a complex number directly to `math.sqrt`.

<a id="section-4"></a>

## 12.4. Finding available modules

To learn whether a module has the function you need, import it in the SHELL and examine the names it provides. The following expression lists just the names starting with `s`.

```text
>>> import math
>>> sorted(name for name in dir(math) if name.startswith("s"))
['sin', 'sinh', 'sqrt']
```

The result of `dir` gives names. For argument order and return values consult the [library reference](python-library.en.md). The Graph 35+E II also provides `turtle` and `matplotlib.pyplot`. For graphics you can carry to either of the other models, `casioplot` provides direct access to pixels on all three.
