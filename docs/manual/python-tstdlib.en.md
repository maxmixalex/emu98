# 12. Brief Tour of the Standard Library

The interpreter provides a number of [built-in functions](python-11-builtins.en.md) that can be called directly. Other functions are supplied by modules. Two standard modules on the calculator provide mathematical operations and random selections.

<a id="section-1"></a>

## 12.1. Mathematics

The [`math`](python-13-math.en.md) module gives access to the underlying C library functions for floating point mathematics.

```pycon
>>> import math
>>> print("{:.6f}".format(math.cos(math.pi / 4)))
0.707107
>>> math.log(1024, 2)
10.0
```

The trigonometric functions of [`math`](python-13-math.en.md) take radians, and the inverse trigonometric functions return radians. Angle settings in other calculator modes have no effect. When calculating a direction from two components, `atan2` uses both signs to determine the quadrant.

```python
import math

east, north = 3, 4
distance = math.sqrt(east**2 + north**2)
bearing = math.atan2(east, north) * 180 / math.pi
print(distance)
print("{:.1f}".format(bearing % 360))
```

Normally `atan2(y, x)` measures an angle anticlockwise from the positive `x` axis. Using north as the second argument and east as the first gives a bearing measured eastward from north. The expression `% 360` maps the result into the interval from 0 inclusive to 360 exclusive. A displacement of 3 km east and 4 km north gives a distance of 5 km and a bearing of about 36.9 degrees. When both components are zero the direction is undefined. See [Mathematical functions](python-13-math.en.md).

<a id="section-2"></a>

## 12.2. Random Choices

The [`random`](python-13-random.en.md) module provides tools for making random selections.

```pycon
>>> import random
>>> random.choice(['apple', 'pear', 'banana'])
'apple'
>>> random.randrange(6)
4
```

Results vary from one run to another. The call `random.randrange(6)` selects an integer from 0 through 5. The endpoints of `random.randint(1, 6)` are both included, which makes it useful for simulating dice.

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

Two dice have 36 equally likely ordered outcomes. Six give a total of 7 and only one gives 2. In 360 trials the corresponding expected counts are 60 and 10. Calling `random.randint(2, 12)` directly would assign equal probability to all the totals, producing a different distribution. See [Pseudorandom numbers](python-13-random.en.md).

<a id="section-3"></a>

## 12.3. Complex Numbers

The built-in complex type exposes its real and imaginary parts through the attributes `real` and `imag`. For a complex number representing a vector in the plane, multiplication by `1j` rotates the vector 90 degrees anticlockwise about the origin.

```python
z = 3 + 4j
for i in range(4):
    print(int(z.real), int(z.imag))
    z *= 1j
print(abs(z))
```

The points are `(3, 4)`, `(-4, 3)`, `(-3, -4)` and `(4, -3)`. Four rotations return to the starting point. The built-in [`abs`](python-11-builtins.en.md#api-abs) accepts a complex number and returns its magnitude, here `5.0`. Real functions such as [`math.sqrt`](python-13-math.en.md#api-math.sqrt) require real arguments.

<a id="section-4"></a>

## 12.4. The dir() Function

The built-in function [`dir`](python-11-builtins.en.md#api-dir) lists names defined by a module. This generator expression selects names in [`math`](python-13-math.en.md) beginning with `si` and the call to [`sorted`](python-11-builtins.en.md#api-sorted) displays them alphabetically.

```pycon
>>> import math
>>> sorted(name for name in dir(math) if name.startswith("si"))
['sin', 'sinh']
```

The list of names does not give function signatures. Consult the [Python Standard Library](python-library.en.md) for arguments, return values and exceptions. For the graphics modules available on each calculator, see [Graphics and display](python-graphics.en.md).
