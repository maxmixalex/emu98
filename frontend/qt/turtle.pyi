"""Turtle graphics on the calculator."""

def forward(d: float) -> None:
    """Move forward by d units. Draw a line if the pen is down."""
    ...

def fd(d: float) -> None:
    """Move forward by d units. Draw a line if the pen is down."""
    ...

def back(n: float) -> None:
    """Move backward by n units without changing the heading."""
    ...

def backward(n: float) -> None:
    """Move backward by n units without changing the heading."""
    ...

def bk(n: float) -> None:
    """Move backward by n units without changing the heading."""
    ...

def circle(radius: float, extent: float = 360) -> None:
    """Draw a circle or an arc. The center is radius units to the left and extent is in degrees."""
    ...

def down() -> None:
    """Lower the pen so subsequent moves draw lines."""
    ...

def pd() -> None:
    """Lower the pen so subsequent moves draw lines."""
    ...

def pendown() -> None:
    """Lower the pen so subsequent moves draw lines."""
    ...

def up() -> None:
    """Lift the pen so subsequent moves leave no trace."""
    ...

def pu() -> None:
    """Lift the pen so subsequent moves leave no trace."""
    ...

def penup() -> None:
    """Lift the pen so subsequent moves leave no trace."""
    ...

def showturtle() -> None:
    """Show the turtle at its current position."""
    ...

def st() -> None:
    """Show the turtle at its current position."""
    ...

def hideturtle() -> None:
    """Hide the turtle. It can still move and draw."""
    ...

def ht() -> None:
    """Hide the turtle. It can still move and draw."""
    ...

def home() -> None:
    """Move to (0, 0) and face right. The pen keeps its current state."""
    ...

def clear() -> None:
    """Erase the drawing without moving or turning the turtle."""
    ...

def reset() -> None:
    """Erase the drawing and restore the initial position, heading and pen settings."""
    ...

def goto(x: float, y: float) -> None:
    """Move to the point (x, y) without changing the heading."""
    ...

def setpos(x: float, y: float) -> None:
    """Move to the point (x, y) without changing the heading."""
    ...

def setposition(x: float, y: float) -> None:
    """Move to the point (x, y) without changing the heading."""
    ...

def left(a: float) -> None:
    """Turn counterclockwise by a degrees."""
    ...

def lt(a: float) -> None:
    """Turn counterclockwise by a degrees."""
    ...

def right(a: float) -> None:
    """Turn clockwise by a degrees."""
    ...

def rt(a: float) -> None:
    """Turn clockwise by a degrees."""
    ...

def setheading(a: float) -> None:
    """Set the heading in degrees. Zero points right and 90 points up."""
    ...

def seth(a: float) -> None:
    """Set the heading in degrees. Zero points right and 90 points up."""
    ...

def distance(x: float, y: float) -> float:
    """Return the distance from the current position to (x, y)."""
    ...

def towards(x: float, y: float) -> float:
    """Return the heading in degrees from the current position toward (x, y)."""
    ...

def pos() -> tuple[float, float]:
    """Return the current position as the pair (x, y)."""
    ...

def position() -> tuple[float, float]:
    """Return the current position as the pair (x, y)."""
    ...

def xcor() -> float:
    """Return the current x coordinate."""
    ...

def ycor() -> float:
    """Return the current y coordinate."""
    ...

def heading() -> float:
    """Return the current heading in degrees."""
    ...

def setx(x: float) -> None:
    """Move to x while keeping the y coordinate fixed."""
    ...

def sety(y: float) -> None:
    """Move to y while keeping the x coordinate fixed."""
    ...

def isvisible() -> bool:
    """Return True if the turtle is visible."""
    ...

def isdown() -> bool:
    """Return True if the pen is down."""
    ...

def pencolor(*c):
    """Return the current pen color or set it with a name or RGB components from 0 to 1."""
    ...

def pensize(n: int | None = ...):
    """Return the pen width or set the width of subsequent strokes to n."""
    ...

def width(n: int | None = ...):
    """Return the pen width or set the width of subsequent strokes to n."""
    ...

def shape(name: str | None = ...):
    """Return the current shape or choose classic or turtle."""
    ...

def speed(speed: int | None = ...):
    """Return the drawing speed or set it. Use 0 to draw without animation."""
    ...

def write(text: str) -> None:
    """Write a label at the current position."""
    ...
