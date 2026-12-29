# Type annotations

<a id="section-1"></a>

## Function annotations

The firmware accepts annotations on function parameters and return values. It does not enforce them on calls. The editor sends the current buffer and neighbouring modules to Astral ty. The analyser infers the result from the reachable return expressions if the result annotation is omitted.

```python
def add(x: int, y: int):
    return x + y

value = add(2, 3)
```

Both parameters are integers, so the inferred result and the type of `value` are `int`. Under **Preferences → Editor** enable inline types to display both in the source view. Hints occupy no source positions and are excluded from the saved file.

Annotations do not convert arguments. If the caller passes two digit strings to `add`, the expression in the body concatenates them. With one string and one integer the expression raises `TypeError`. Convert inputs where they enter the program so callers and analysis agree on the type.

```python
def quotient(a: int, b: int):
    if b == 0:
        return None
    return a / b

q = quotient(7, 2)
if q is not None:
    print(q + 1)
```

There are two normal return paths. Division yields a floating-point value, even for two integers. The early exit yields `None`. The identity test excludes that second result inside the branch, while still admitting a valid quotient of zero.

<a id="section-2"></a>

## Literal

`typing.Literal[value, …]` narrows a type to a set of values. It belongs to the desktop type checker. The calculator has no `typing` module, so `import typing` raises `ImportError`. The editor can analyse a local stub containing Literal, or use its built-in declarations for `casioplot`.

For example, a call to `draw_string` accepts the size names `"small"`, `"medium"` and `"large"`. Completing the argument inserts a string into the source without importing typing.

```python
import casioplot as cp
cp.draw_string(1, 1, "A", (0, 0, 0), "medium")
cp.show_screen()
```

<a id="section-3"></a>

## Runtime boundaries

The variable annotation `count: int = 0` raises `SyntaxError` on OS 3.50 and 3.71. Use `count = 0`. The directive `from __future__ import annotations` requires a module the calculator lacks. Sending a script preserves its source, including import statements.

<a id="section-4"></a>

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

An overload describes a choice among call forms. Suppose a second function `convert_all` accepts either one measurement or a list of measurements. Put the following declarations in `scale.pyi` alongside the first declaration.

```text
from typing import overload

@overload
def convert_all(x: int) -> int: ...
@overload
def convert_all(x: list[int]) -> list[int]: ...
```

The calculator needs one implementation that selects the operation at run time. Add the function to `scale.py`. It returns a new list for list input. Changing the declaration alone would leave that behavior unchanged.

```python
def convert_all(x):
    if isinstance(x, list):
        return [2 * item for item in x]
    return 2 * x
```
