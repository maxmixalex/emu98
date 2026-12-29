"""CASIO monochrome drawing API. Drawing updates a buffer until show_screen()."""
from typing import Literal as _Literal

def show_screen() -> None:
    """Display the current graphics buffer."""
    ...
def clear_screen() -> None:
    """Clear the drawing buffer to white."""
    ...
def set_pixel(x: int, y: int, color: tuple[int, int, int] | list[int] = ...) -> None:
    """Set a pixel at (x, y), relative to the upper left corner."""
    ...
def get_pixel(x: int, y: int) -> tuple[int, int, int] | None:
    """Return the RGB triple or None outside the drawing area."""
    ...
def draw_string(x: int, y: int, text: str, color: tuple[int, int, int] | list[int] = ..., size: _Literal["small", "medium", "large"] = "medium") -> None:
    """Draw ASCII text at (x, y). The default size is medium."""
    ...
