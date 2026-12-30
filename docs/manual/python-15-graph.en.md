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

| Category | Entries |
| --- | --- |
| Motion and heading | [forward](python-15-graph.en.md#api-turtle.forward) · [fd](python-15-graph.en.md#api-turtle.fd) · [backward](python-15-graph.en.md#api-turtle.backward) · [back](python-15-graph.en.md#api-turtle.back) · [bk](python-15-graph.en.md#api-turtle.bk) · [goto](python-15-graph.en.md#api-turtle.goto) · [setpos](python-15-graph.en.md#api-turtle.setpos) · [setposition](python-15-graph.en.md#api-turtle.setposition) · [setx](python-15-graph.en.md#api-turtle.setx) · [sety](python-15-graph.en.md#api-turtle.sety) · [left](python-15-graph.en.md#api-turtle.left) · [lt](python-15-graph.en.md#api-turtle.lt) · [right](python-15-graph.en.md#api-turtle.right) · [rt](python-15-graph.en.md#api-turtle.rt) · [setheading](python-15-graph.en.md#api-turtle.setheading) · [seth](python-15-graph.en.md#api-turtle.seth) · [circle](python-15-graph.en.md#api-turtle.circle) · [home](python-15-graph.en.md#api-turtle.home) · [position](python-15-graph.en.md#api-turtle.position) · [pos](python-15-graph.en.md#api-turtle.pos) · [xcor](python-15-graph.en.md#api-turtle.xcor) · [ycor](python-15-graph.en.md#api-turtle.ycor) · [heading](python-15-graph.en.md#api-turtle.heading) · [distance](python-15-graph.en.md#api-turtle.distance) · [towards](python-15-graph.en.md#api-turtle.towards) |
| Pen and appearance | [penup](python-15-graph.en.md#api-turtle.penup) · [pu](python-15-graph.en.md#api-turtle.pu) · [up](python-15-graph.en.md#api-turtle.up) · [pendown](python-15-graph.en.md#api-turtle.pendown) · [pd](python-15-graph.en.md#api-turtle.pd) · [down](python-15-graph.en.md#api-turtle.down) · [isdown](python-15-graph.en.md#api-turtle.isdown) · [pensize](python-15-graph.en.md#api-turtle.pensize) · [width](python-15-graph.en.md#api-turtle.width) · [pencolor](python-15-graph.en.md#api-turtle.pencolor) · [showturtle](python-15-graph.en.md#api-turtle.showturtle) · [st](python-15-graph.en.md#api-turtle.st) · [hideturtle](python-15-graph.en.md#api-turtle.hideturtle) · [ht](python-15-graph.en.md#api-turtle.ht) · [isvisible](python-15-graph.en.md#api-turtle.isvisible) · [shape](python-15-graph.en.md#api-turtle.shape) · [speed](python-15-graph.en.md#api-turtle.speed) · [write](python-15-graph.en.md#api-turtle.write) · [clear](python-15-graph.en.md#api-turtle.clear) · [reset](python-15-graph.en.md#api-turtle.reset) |

<a id="section-1"></a>

## Motion and heading

<a id="api-turtle.forward"></a>

`turtle.forward(d)`

Move `d` units in the current direction. The distance may be fractional or negative. A negative value moves backwards. The heading is unchanged. With the pen down, draw the segment between the old and new positions.

For heading `a` in degrees, put `r = a * math.pi / 180`. Moving `d` adds `d * math.cos(r)` and `d * math.sin(r)` to the two coordinates. Two equal forward moves separated by a left turn of 180 degrees return to the starting position but leave the heading reversed.

<a id="api-turtle.fd"></a>

`turtle.fd(d)`

Alias for [turtle.forward](python-15-graph.en.md#api-turtle.forward).

<a id="api-turtle.backward"></a>

`turtle.backward(d)`

Move `d` units opposite the current direction, equivalent to `forward(-d)`. The turtle does not turn. A subsequent `forward` still travels in the original direction.

<a id="api-turtle.back"></a>

`turtle.back(d)`

Alias for [turtle.backward](python-15-graph.en.md#api-turtle.backward).

<a id="api-turtle.bk"></a>

`turtle.bk(d)`

Alias for [turtle.backward](python-15-graph.en.md#api-turtle.backward).

<a id="api-turtle.goto"></a>

`turtle.goto(x, y)`

Move in a straight line to absolute position `(x, y)`, retaining the heading. Pass the two coordinates separately. For a pair `p` use `goto(*p)` to unpack it. On OS 3.50, `goto(p)` raises `TypeError`.

<a id="api-turtle.setpos"></a>

`turtle.setpos(x, y)`

Alias for [turtle.goto](python-15-graph.en.md#api-turtle.goto).

<a id="api-turtle.setposition"></a>

`turtle.setposition(x, y)`

Alias for [turtle.goto](python-15-graph.en.md#api-turtle.goto).

<a id="api-turtle.setx"></a>

`turtle.setx(x)`

Set the horizontal coordinate to `x`. Retain the vertical coordinate and heading. Draw a horizontal line if the pen is down.

Starting at `(3, 4)`, a call to `setx(-2)` leaves the turtle at `(-2, 4)`. The horizontal displacement is −5. With the pen down this draws a horizontal segment of length 5 even when the turtle is facing straight up.

<a id="api-turtle.sety"></a>

`turtle.sety(y)`

Set the vertical coordinate to `y`. Retain the horizontal coordinate and heading. Draw a vertical line if the pen is down. Consecutive calls to `setx` and `sety` make a right-angled path. A single `goto` joins the endpoints directly.

<a id="api-turtle.left"></a>

`turtle.left(angle)`

Turn counterclockwise through `angle` degrees without moving. Fractional angles are allowed. From heading zero, `left(22.5)` gives heading 22.5.

<a id="api-turtle.lt"></a>

`turtle.lt(angle)`

Alias for [turtle.left](python-15-graph.en.md#api-turtle.left).

<a id="api-turtle.right"></a>

`turtle.right(angle)`

Turn clockwise through `angle` degrees without moving. A negative argument reverses the turn. To draw a regular polygon with `n` sides, turn right by the exterior angle `360 / n` after each edge.

<a id="api-turtle.rt"></a>

`turtle.rt(angle)`

Alias for [turtle.right](python-15-graph.en.md#api-turtle.right).

<a id="api-turtle.setheading"></a>

`turtle.setheading(angle)`

Set the absolute heading. From 30 degrees, `left(90)` gives 120 degrees while `setheading(90)` gives 90. Both preserve the position.

<a id="api-turtle.seth"></a>

`turtle.seth(angle)`

Alias for [turtle.setheading](python-15-graph.en.md#api-turtle.setheading).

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

Return the current position as a pair `(x, y)`. Save the pair in `p` and later call `goto(*p)` to return to that position. To restore the direction as well, save `heading()` separately.

<a id="api-turtle.pos"></a>

`turtle.pos()`

Alias for [turtle.position](python-15-graph.en.md#api-turtle.position).

<a id="api-turtle.xcor"></a>

`turtle.xcor()`

Return the current horizontal coordinate, equivalent to `position()[0]`.

<a id="api-turtle.ycor"></a>

`turtle.ycor()`

Return the current vertical coordinate, equivalent to `position()[1]`.

<a id="api-turtle.heading"></a>

`turtle.heading()`

Return the direction in degrees. At the initial heading, `left(90)` followed by `forward(5)` increases y by 5. This is the opposite of moving to a larger row number in the pixel buffer.

<a id="api-turtle.distance"></a>

`turtle.distance(x, y)`

Return the straight-line distance from the current position to a point. From the origin, `distance(3, 4)` returns 5. The method performs no motion.

For two known endpoints, lift the pen, use `goto` to reach the first point and call `distance` with the second point's coordinates. To continue along the segment, obtain the direction with `towards` and turn to it with `setheading`.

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

Raise the pen. Motion still changes the position and arcs can change the heading, but the path leaves no line. Use this command before moving to the start of a separate figure.

<a id="api-turtle.pu"></a>

`turtle.pu()`

Alias for [turtle.penup](python-15-graph.en.md#api-turtle.penup).

<a id="api-turtle.up"></a>

`turtle.up()`

Alias for [turtle.penup](python-15-graph.en.md#api-turtle.penup).

<a id="api-turtle.pendown"></a>

`turtle.pendown()`

Lower the pen. Subsequent moves leave a line. The pen starts down. Lowering it leaves earlier pen-up paths blank.

<a id="api-turtle.pd"></a>

`turtle.pd()`

Alias for [turtle.pendown](python-15-graph.en.md#api-turtle.pendown).

<a id="api-turtle.down"></a>

`turtle.down()`

Alias for [turtle.pendown](python-15-graph.en.md#api-turtle.pendown).

<a id="api-turtle.isdown"></a>

`turtle.isdown()`

Return `True` while the pen is down. A drawing function can save this flag, move with the pen up and restore the flag before returning.

<a id="api-turtle.pensize"></a>

`turtle.pensize([width])`

Without an argument return the pen width, initially 1. Supply `width` to change the width of subsequent strokes. OS 3.50 permits a width of zero. A negative width raises `ValueError`.

<a id="api-turtle.width"></a>

`turtle.width([width])`

Alias for [turtle.pensize](python-15-graph.en.md#api-turtle.pensize).

<a id="api-turtle.pencolor"></a>

`turtle.pencolor()`

Return the current pen color as an RGB triple. The initial value is `(0, 0, 0)`. The state preserves the color components even though the monochrome display shows their converted values.

`turtle.pencolor(color)`

Set the pen color using a color name or an RGB triple. `"white"` selects `(1, 1, 1)` and `"black"` selects `(0, 0, 0)`.

`turtle.pencolor(r, g, b)`

Pass red, green and blue separately, each in the range 0 to 1. Using `(255, 255, 255)` raises `ValueError` on OS 3.50. That triple is appropriate for the [color scale of casioplot](python-14-plot.en.md#section-1).

<a id="api-turtle.showturtle"></a>

`turtle.showturtle()`

Make the turtle visible at the current position. Leave the pen state unchanged.

<a id="api-turtle.st"></a>

`turtle.st()`

Alias for [turtle.showturtle](python-15-graph.en.md#api-turtle.showturtle).

<a id="api-turtle.hideturtle"></a>

`turtle.hideturtle()`

Hide the turtle to reveal the line endpoint. A hidden turtle can still move and draw.

<a id="api-turtle.ht"></a>

`turtle.ht()`

Alias for [turtle.hideturtle](python-15-graph.en.md#api-turtle.hideturtle).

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

Write a label at the current position. The argument may be text or a number. To control the number of decimal places, first prepare the label with `"{:.2f}".format(x)`. OS 3.50 accepts just one argument.

<a id="api-turtle.clear"></a>

`turtle.clear()`

Erase the drawing and retain the current position and heading. This permits starting a new drawing from the previous endpoint.

The operations `clear`, `home` and `reset` serve different purposes. The first preserves the turtle's position, the second preserves existing marks and the third starts both position and drawing afresh. To trace a path again from the origin, lift the pen, go home, lower the pen and repeat the movement commands.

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
