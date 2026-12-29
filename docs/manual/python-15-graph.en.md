# Turtle graphics (turtle)

**Availability** Graph 35+E II, OS 3.50 and 3.71. Import with `import turtle as t`. For pixel graphics on all three models, see [casioplot](python-14-plot.en.md).

The module maintains one turtle. A command changes its position, its heading, the state of its pen or the drawing. The initial position is `(0, 0)`. Heading 0 points to the right and heading 90 points up. Angles are in degrees. Movement draws a line while the pen is down. Lifting the pen permits movement without drawing. A motion or turning command returns `None`. Query functions read the resulting state.

```python
import turtle as t

t.reset()
for side in range(4):
    t.forward(20)
    t.left(90)
print(t.position(), t.heading())
```

A square has four equal sides and four exterior angles of 90 degrees. After the fourth turn the turtle has completed one revolution. Its position and heading again match the starting state. Each short command name below operates on the same turtle as the long form.

<a id="section-1"></a>

## Motion and heading

<a id="api-turtle.forward"></a>

`turtle.forward(d)`

<a id="api-turtle.fd"></a>

`turtle.fd(d)`

Move a distance `d` in the current direction. For a heading of 0, advancing 5 units increases the x coordinate by 5 and leaves y unchanged. A negative distance reverses the direction of travel while preserving the heading.

<a id="api-turtle.backward"></a>

`turtle.backward(d)`

<a id="api-turtle.back"></a>

`turtle.back(d)`

<a id="api-turtle.bk"></a>

`turtle.bk(d)`

Move in the direction opposite to the current heading. Calling `backward(d)` immediately after `forward(d)` retraces the segment. Any line already drawn stays on the screen.

<a id="api-turtle.goto"></a>

`turtle.goto(x, y)`

<a id="api-turtle.setpos"></a>

`turtle.setpos(x, y)`

<a id="api-turtle.setposition"></a>

`turtle.setposition(x, y)`

Move to the absolute point `(x, y)` without turning. With the pen down this joins the old and new points. To start a separate path, lift the pen before moving and lower it at the destination.

<a id="api-turtle.setx"></a>

`turtle.setx(x)`

<a id="api-turtle.sety"></a>

`turtle.sety(y)`

Replace one coordinate, retaining the other and the heading. With the pen down, `setx` draws horizontally and `sety` vertically. In sequence, they draw two perpendicular segments instead of the single direct segment from `goto`.

<a id="api-turtle.left"></a>

`turtle.left(angle)`

<a id="api-turtle.lt"></a>

`turtle.lt(angle)`

<a id="api-turtle.right"></a>

`turtle.right(angle)`

<a id="api-turtle.rt"></a>

`turtle.rt(angle)`

Turn in place. A positive left turn is counterclockwise. A positive right turn is clockwise. To traverse a regular polygon with `n` sides, turn through the exterior angle `360 / n` after every edge.

<a id="api-turtle.setheading"></a>

`turtle.setheading(angle)`

<a id="api-turtle.seth"></a>

`turtle.seth(angle)`

Set an absolute direction, independent of the previous turn. At heading 30, `left(90)` gives 120 and `setheading(90)` gives 90. Both leave the position unchanged.

<a id="api-turtle.circle"></a>

`turtle.circle(radius[, extent])`

Draw a circle or an arc. The current position lies on the circle. With positive radius, the center is that distance to the turtle's left. Omitting `extent` requests a complete revolution. A quarter circle of radius 5 starting at the origin and facing right ends at `(5, 5)`, facing up.

```python
import turtle as t

t.reset()
t.speed(0)
t.circle(5, 90)
print(t.position())  # (5, 5)
print(t.heading())   # 90
```

<a id="api-turtle.home"></a>

`turtle.home()`

Return to the origin and restore heading zero. Lift the pen first if the return path should remain blank. To erase the drawing as well, use `reset`.

<a id="api-turtle.position"></a>

`turtle.position()`

<a id="api-turtle.pos"></a>

`turtle.pos()`

Return the current coordinate pair `(x, y)`. A saved pair can later be passed as `goto(*p)` to return to that position. Save `heading()` separately if the direction must also be restored.

<a id="api-turtle.xcor"></a>

`turtle.xcor()`

<a id="api-turtle.ycor"></a>

`turtle.ycor()`

Return just the horizontal or vertical coordinate. Neither command moves the turtle.

<a id="api-turtle.heading"></a>

`turtle.heading()`

Return the direction in degrees. At the initial heading, `left(90)` followed by `forward(5)` increases y by 5. This is the opposite of moving to a larger row number in the pixel buffer.

<a id="api-turtle.distance"></a>

`turtle.distance(x, y)`

Return the straight-line distance from the current position to a point. From the origin, `distance(3, 4)` returns 5. The method performs no motion.

<a id="api-turtle.towards"></a>

`turtle.towards(x, y)`

Return the angle pointing to the specified point. Use the result with `setheading` to turn toward the point. If the distance is zero there is no unique direction, so check the distance first.

```python
import turtle as t

t.reset()
t.penup()
t.goto(3, 4)
d = t.distance(3, 9)
if d:
    t.setheading(t.towards(3, 9))
    t.pendown()
    t.forward(d)
print(t.position(), t.heading())  # (3, 9) 90
```

<a id="section-2"></a>

## Pen and appearance

<a id="api-turtle.penup"></a>

`turtle.penup()`

<a id="api-turtle.pu"></a>

`turtle.pu()`

<a id="api-turtle.up"></a>

`turtle.up()`

Lift the pen. Motions continue to change the position and arcs can change the heading. No connecting line is drawn.

<a id="api-turtle.pendown"></a>

`turtle.pendown()`

<a id="api-turtle.pd"></a>

`turtle.pd()`

<a id="api-turtle.down"></a>

`turtle.down()`

Lower the pen for subsequent motions. This is the initial state. Lowering it leaves earlier gaps intact.

<a id="api-turtle.isdown"></a>

`turtle.isdown()`

Return `True` while the pen is down. A drawing function can save this flag, move with the pen up and restore the flag before returning.

<a id="api-turtle.pensize"></a>

`turtle.pensize([width])`

<a id="api-turtle.width"></a>

`turtle.width([width])`

With no argument, return the line width. The initial width is 1. Supply a width to change subsequent strokes. On OS 3.50 a negative width raises `ValueError`. A width of zero is accepted and a subsequent query returns zero.

<a id="api-turtle.pencolor"></a>

`turtle.pencolor()`

`turtle.pencolor(color)`

`turtle.pencolor(r, g, b)`

Query or set the pen color. The initial RGB components are `(0, 0, 0)`. Components are normalized between 0 and 1. Pass three components, a triple or a color name such as `"red"`. The query returns the stored components. A stored RGB color is rendered on a monochrome display.

On OS 3.50 `pencolor((1, 1, 1))` selects white, while `pencolor((255, 255, 255))` raises `ValueError`. The latter triple belongs to the [casioplot color scale](python-14-plot.en.md#section-1).

<a id="api-turtle.showturtle"></a>

`turtle.showturtle()`

<a id="api-turtle.st"></a>

`turtle.st()`

<a id="api-turtle.hideturtle"></a>

`turtle.hideturtle()`

<a id="api-turtle.ht"></a>

`turtle.ht()`

Show or hide the turtle symbol. Hiding the symbol allows the end of a line to be seen. The pen can still draw while the symbol is hidden.

<a id="api-turtle.isvisible"></a>

`turtle.isvisible()`

Return `True` if the symbol is visible. The turtle starts visible. Visibility and pen contact are independent flags.

<a id="api-turtle.shape"></a>

`turtle.shape([name])`

Return the current shape or select a new one. The default is `"classic"`. Use `"turtle"` to select the turtle symbol. On OS 3.50 names such as `"arrow"`, `"square"` and `"circle"` raise `ValueError`.

<a id="api-turtle.speed"></a>

`turtle.speed([speed])`

Return the current speed or set the speed for subsequent commands. The initial value is 5. Use `speed(0)` for a drawing that should appear without intermediate motion. On OS 3.50 a setting of 11 or −1 gives a subsequent speed of 0.

<a id="api-turtle.write"></a>

`turtle.write(text)`

Write a text label at the current position. Convert a number to a string before passing it. Lift the pen before moving to a label if the label needs a gap from the drawing.

<a id="api-turtle.clear"></a>

`turtle.clear()`

Erase the drawing and retain the current position and heading. This permits starting a new drawing from the previous endpoint.

<a id="api-turtle.reset"></a>

`turtle.reset()`

Erase the drawing and restore the initial state. Use this command before repeating an example that assumes the origin, heading zero and a lowered pen.

<a id="section-3"></a>

## Drawing separate paths

A function that draws a shape can preserve the caller's position, heading and pen state. The code below returns to the saved point with the pen raised. Moving first and lifting the pen afterwards would add an unwanted closing line.

```python
import turtle as t

def triangle(x, y):
    p = t.pos()
    heading = t.heading()
    down = t.isdown()
    t.penup()
    t.goto(x, y)
    t.seth(0)
    t.pendown()
    for i in range(3):
        t.fd(12)
        t.lt(120)
    t.penup()
    t.goto(*p)
    t.seth(heading)
    if down:
        t.pendown()

t.reset()
t.speed(0)
triangle(-20, -6)
triangle(6, -6)
```

The two triangles have a clear gap. Each call starts its first edge horizontally. Restoring the original heading is necessary even when the three ideal turns add to 360 degrees, since the function explicitly changed the heading before drawing.
