"""Plotting functions on the calculator."""
from typing import Sequence as _Sequence

def axis(*args):
    """Return or set [xmin, xmax, ymin, ymax]. Use on or off to show or hide the axes."""
    ...

def plot(*args, **kwargs) -> None:
    """Plot y against x. With only y, use its indices as x coordinates."""
    ...

def show() -> None:
    """Display the current plot with all its data series."""
    ...

def bar(val: _Sequence[float], eff: _Sequence[float], width: float = 0.8) -> None:
    """Draw bars at positions val with heights eff and the given width."""
    ...

def scatter(xlist: _Sequence[float], ylist: _Sequence[float]) -> None:
    """Plot the points formed by corresponding values in xlist and ylist."""
    ...

def hist(x: _Sequence[float], bins: int = 10, **kwargs):
    """Group the values in x into bins and draw their frequency histogram."""
    ...

def boxplot(values: _Sequence[float], **kwargs) -> None:
    """Draw a box plot of the distribution of values."""
    ...

def arrow(x: float, y: float, dx: float, dy: float, **kwargs) -> None:
    """Draw an arrow from (x, y) to (x + dx, y + dy)."""
    ...

def grid(*args, **kwargs) -> None:
    """Show or hide grid lines on the current axes."""
    ...

def text(x: float, y: float, txt: str) -> None:
    """Place the label txt at the data coordinates (x, y)."""
    ...
