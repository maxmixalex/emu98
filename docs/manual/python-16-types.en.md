# Type annotations

[CASIO Python](python.en.md) » Type annotations  |  [Previous](python-grammar.en.md)  |  [Next](python-howto.en.md)

## Function annotations

The firmware accepts annotations on function parameters and return values. It does not enforce them on calls. The editor sends the current buffer and neighbouring modules to Astral ty. The analyser infers the result from the reachable return expressions if the result annotation is omitted.

```python
def add(x: int, y: int):
    return x + y

value = add(2, 3)
```

Both parameters are integers, so the inferred result and the type of `value` are `int`. Under **Preferences → Editor** enable inline types to display both in the source view. Hints occupy no source positions and are excluded from the saved file.

## Literal

`typing.Literal[value, …]` narrows a type to a set of values. It belongs to the desktop type checker. `import typing` raises `ImportError` on all six GIII builds in chapter 1. The editor can analyse a local stub containing Literal, or use its built-in declarations for `casioplot`.

For example, a call to `draw_string` accepts the size names `"medium"` and `"large"`. Completing the argument inserts a string into the source without importing typing.

```python
import casioplot as cp
cp.draw_string(1, 1, "A", (0, 0, 0), "medium")
cp.show_screen()
```

## Runtime boundaries

The variable annotation `count: int = 0` raises `SyntaxError` on the tested interpreter. Use `count = 0`. The directive `from __future__ import annotations` requires a module the calculator lacks. Sending a script preserves its source, including import statements.

## Module stubs

Suppose a function in `scale.py` multiplies a reading by a factor. Its runtime file can contain only the implementation.

```python
def convert(reading, factor):
    return reading * factor
```

Create `scale.pyi` in the same host directory with the signature for analysis. The declaration below belongs in the stub. Keep `scale.py` as the implementation.

```text
def convert(reading: float, factor: float) -> float: ...
```

A stale declaration can mislead hover and completion when an implementation changes. Update both files when adjusting the parameters or return contract. A stub alone cannot satisfy `import scale` on the calculator.
