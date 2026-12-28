# turtle — Turtle graphics

[CASIO Python](python.en.md) » turtle — Turtle graphics　|　[previous](python-14-plot.en.md)　|　[next](python-15-pyplot.en.md)

**Availability.** Graph 35+E II, OS 3.50 and 3.71. See [casioplot](python-14-plot.en.md) on the corresponding fx-9750GIII and fx-9860GIII releases.

Position and heading determine the next path. Moving with the pen down leaves a line along that path. Angles are measured in degrees.

```python
import turtle as t
for side in range(4):
    t.forward(20)
    t.left(90)
```

## Motion and heading

`turtle.forward(d)`

`turtle.backward(d)`

Move d forward or backward without changing heading. Aliases are `fd` and `bk`. `back` also moves backward.

`turtle.goto(x, y)`

Move to absolute coordinates (x, y). Aliases are `setpos` and `setposition`.

`turtle.setx(x)`

`turtle.sety(y)`

Change only the horizontal or vertical coordinate.

`turtle.left(angle)`

`turtle.right(angle)`

Turn left or right by the given angle. Aliases are `lt` and `rt`.

`turtle.setheading(angle)`

Set the absolute heading. Alias `seth`.

`turtle.circle(radius[, extent])`

Draw a circle of the given radius, or an arc spanning extent degrees.

`turtle.home()`

Return to the origin and restore the initial heading.

`turtle.position()`

`turtle.xcor()`

`turtle.ycor()`

`turtle.heading()`

Return the coordinate pair, x-coordinate, y-coordinate or heading respectively. `pos` abbreviates `position`.

`turtle.distance(x, y)`

`turtle.towards(x, y)`

Return the distance or direction angle to the given point.

## Pen and appearance

`turtle.penup()`

`turtle.pendown()`

`turtle.isdown()`

Lift, lower or test the pen. `pu` and `up` lift the pen. `pd` and `down` lower it.

`turtle.pensize([width])`

`turtle.pencolor([color])`

Query or set line width or pen color. `width` aliases `pensize`.

`turtle.showturtle()`

`turtle.hideturtle()`

`turtle.isvisible()`

Show, hide or test the visibility of the turtle. The first two have aliases `st` and `ht`.

`turtle.shape([name])`

`turtle.speed([speed])`

Query or set the shape or speed.

`turtle.write(text)`

Write text at the current position.

`turtle.clear()`

`turtle.reset()`

Clear the drawing. `reset` also restores turtle state.

[CASIO Python](python.en.md) » turtle — Turtle graphics　|　[previous](python-14-plot.en.md)　|　[next](python-15-pyplot.en.md)
