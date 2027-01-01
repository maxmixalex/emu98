# turtle - Turtle graphics

Turtle can draw intricate shapes using programs that repeat simple moves.

Imagine a robotic turtle starting at (0, 0) in the x-y plane. After an `import turtle`, give it the command `turtle.forward(15)`, and it moves 15 pixels in the direction it is facing, drawing a line as it moves. Give it the command `turtle.right(25)`, and it rotates in-place 25 degrees clockwise.

Turtle graphics is an implementation of the drawing tools introduced in Logo in 1967. It was created as an educational tool, and its instant, visible feedback makes it an effective way for learners to encounter programming concepts.

`turtle` is an [optional module](python-versions.en.md). For direct access to individual pixels see [casioplot](python-14-plot.en.md).

<a id="section-1"></a>

## Tutorial

In the Python shell, import all the objects of the `turtle` module. Send the turtle forward 24 steps.

```pycon
>>> from turtle import *
>>> reset()
>>> forward(24)
```

You should see a line drawn by the turtle, heading East. Change the direction of the turtle so that it turns 120 degrees left (anti-clockwise).

```pycon
>>> left(120)
```

Continue by drawing a triangle.

```pycon
>>> forward(24)
>>> left(120)
>>> forward(24)
```

Notice how the turtle points in different directions as you steer it. Experiment with those commands, and also with `backward()` and `right()`. Many commands have shorter names too, such as [fd()](python-15-graph.en.md#api-turtle.fd) for [forward()](python-15-graph.en.md#api-turtle.forward).

A loop expresses repeated moves more concisely. The following program turns through 90 degrees each time to draw a square. The remaining examples use `import turtle as t`.

```python
import turtle as t

t.reset()
for side in range(4):
    t.forward(20)
    t.left(90)
print(t.position(), t.heading())
```

A square has four equal sides and four exterior angles of 90 degrees. After the fourth turn the turtle has completed one revolution. Its position and heading again match the starting state. Each short command name below operates on the same turtle as the long form.

<a id="section-2"></a>

## Motion and heading

<a id="api-turtle.forward"></a>

`turtle.forward(d)`

Move the turtle forward by the distance `d` in the direction it is heading. The heading stays fixed. The distance may be fractional. A negative distance moves the turtle backward. With the pen down the turtle draws a line from the initial position to the final one.

For heading `a` in degrees, put `r = a * math.pi / 180`. Moving `d` adds `d * math.cos(r)` and `d * math.sin(r)` to the two coordinates. Two equal forward moves separated by a left turn of 180 degrees return to the starting position but leave the heading reversed.

<a id="api-turtle.fd"></a>

`turtle.fd(d)`

Alias for [turtle.forward](python-15-graph.en.md#api-turtle.forward).

<a id="api-turtle.backward"></a>

`turtle.backward(d)`

Move the turtle backward by `d` units, opposite to the direction it is heading. Its heading stays fixed. Equivalent to `forward(-d)`.

<a id="api-turtle.back"></a>

`turtle.back(d)`

Alias for [turtle.backward](python-15-graph.en.md#api-turtle.backward).

<a id="api-turtle.bk"></a>

`turtle.bk(d)`

Alias for [turtle.backward](python-15-graph.en.md#api-turtle.backward).

<a id="api-turtle.goto"></a>

`turtle.goto(x, y)`

Move in a straight line to absolute position `(x, y)`, retaining the heading. Pass the two coordinates separately. For a pair `p` use `goto(*p)` to unpack it. `goto(p)` raises `TypeError`.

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

Set the turtle’s heading to `angle` degrees without changing position. Starting at 30 degrees, `left(90)` turns the turtle to 120 degrees, while `setheading(90)` points it straight up.

| Angle | Direction |
| --- | --- |
| 0° | Right |
| 90° | Up |
| 180° | Left |
| 270° | Down |

<a id="api-turtle.seth"></a>

`turtle.seth(angle)`

Alias for [turtle.setheading](python-15-graph.en.md#api-turtle.setheading).

<a id="api-turtle.circle"></a>

`turtle.circle(radius[, extent])`

Draw a circle of radius `radius`. Its center lies `radius` units to the turtle’s left. The optional argument `extent` is the central angle in degrees. Omit it for a full circle or supply it for an arc starting at the current position. The turtle’s heading follows the tangent. Starting at the origin facing right, a quarter circle of radius 5 ends at `(5, 5)` facing up.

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

Move the turtle to the origin `(0, 0)` and restore its initial heading of 0 degrees. Lift the pen first to avoid drawing the return path. Use `reset` to erase the drawing as well.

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

<a id="section-3"></a>

## Pen and appearance

<a id="api-turtle.penup"></a>

`turtle.penup()`

Pull the pen up. Motion leaves no trace. The turtle can still change position and heading, for example to move to the start of another drawing.

<a id="api-turtle.pu"></a>

`turtle.pu()`

Alias for [turtle.penup](python-15-graph.en.md#api-turtle.penup).

<a id="api-turtle.up"></a>

`turtle.up()`

Alias for [turtle.penup](python-15-graph.en.md#api-turtle.penup).

<a id="api-turtle.pendown"></a>

`turtle.pendown()`

Put the pen down. The turtle draws a line when it moves. The pen starts down. Lowering it does not draw earlier movements.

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

Without an argument return the pen width, initially 1. Supply `width` to change the width of subsequent strokes. The module permits a width of zero. A negative width raises `ValueError`.

<a id="api-turtle.width"></a>

`turtle.width([width])`

Alias for [turtle.pensize](python-15-graph.en.md#api-turtle.pensize).

<a id="api-turtle.pencolor"></a>

`turtle.pencolor()`

Return the current pen color as an RGB triple. The initial value is `(0, 0, 0)`. The state preserves the color components even though the monochrome display shows their converted values.

`turtle.pencolor(color)`

Set the pen color using a color name or an RGB triple. `"white"` selects `(1, 1, 1)` and `"black"` selects `(0, 0, 0)`.

`turtle.pencolor(r, g, b)`

Pass red, green and blue separately, each in the range 0 to 1. Using `(255, 255, 255)` raises `ValueError`. That triple is appropriate for the [color scale of casioplot](python-14-plot.en.md#section-1).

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

Return the current shape or select a new one. The default is `"classic"`. Use `"turtle"` to select the turtle symbol. Names such as `"arrow"`, `"square"` and `"circle"` raise `ValueError`.

<a id="api-turtle.speed"></a>

`turtle.speed([speed])`

Return the current speed or set the speed for subsequent commands. The initial value is 5. Use `speed(0)` for a drawing that should appear without intermediate motion. A setting of 11 or −1 gives a subsequent speed of 0.

<a id="api-turtle.write"></a>

`turtle.write(text)`

Write a label at the current position. The argument may be text or a number. To control the number of decimal places, first prepare the label with `"{:.2f}".format(x)`. This function accepts just one argument.

<a id="api-turtle.clear"></a>

`turtle.clear()`

Erase the turtle’s drawing from the screen. Its position and heading are unaffected.

<a id="api-turtle.reset"></a>

`turtle.reset()`

Delete the drawing, re-center the turtle and restore its default settings.

| Operation | Existing drawing | Position and heading |
| --- | --- | --- |
| `clear()` | Erased | Unchanged |
| `home()` | Preserved, with a return line if the pen is down | Origin, facing right |
| `reset()` | Erased | Origin, facing right |

<a id="section-4"></a>

## Example - Drawing separate paths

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
