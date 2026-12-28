# 15. Graph 35+E II graphics modules

**Availability**　Graph 35+E II, OS 3.50 and 3.71. The corresponding international fx-9750GIII and fx-9860GIII builds provide `casioplot` for direct drawing.

## turtle

`import turtle as t`

A turtle has a position, heading and pen state. Moving with the pen down draws along the path. Turning only changes the heading. Coordinates belong to the turtle's drawing space.

| Operation | Functions |
| --- | --- |
| Motion | `forward(d)`, `backward(d)`, `goto(x, y)`, `setx(x)`, `sety(y)`, `home()`, `circle(r)` |
| Heading | `left(a)`, `right(a)`, `setheading(a)`, `heading()`, `towards(x, y)` |
| Coordinates | `position()`, `xcor()`, `ycor()`, `distance(x, y)` |
| Pen and visibility | `penup()`, `pendown()`, `isdown()`, `pensize`, `pencolor`, `showturtle()`, `hideturtle()`, `isvisible()` |

```python
import turtle as t
for side in range(4):
    t.forward(20)
    t.left(90)
```

## pyplot

`from matplotlib import pyplot as plt`

This module implements a small plotting interface. `plot` connects samples, `scatter` plots points, `bar` draws bars, `hist` groups observations and `boxplot` summarises a distribution. Use `axis` and `grid` to configure the axes, `text` and `arrow` for annotations, and `show()` to display the plot.

```python
from matplotlib import pyplot as plt
plt.plot([0, 1, 2], [0, 1, 4])
plt.show()
```

[Table of contents](python.en.md)　[‹ casioplot](python-14-plot.en.md)　[Annotations and static analysis ›](python-16-types.en.md)
