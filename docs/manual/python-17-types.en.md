# Editor type reference

## Return types

The editor supplies the active buffer and resolvable sibling modules to Astral ty. A declared result takes precedence. Otherwise the analyser examines reachable returns. Hover over a name to inspect its signature. In a call press **Ctrl+Shift+Space** to see the active parameter in bold.

```python
def add(x: int, y: int):
    return x + y

value = add(2, 3)
```

Both operands are int, so the result is int. With `def add(x, y)` the same operator might concatenate strings or add numbers. The body alone cannot resolve the result. `Unknown` denotes missing static information. See the [debugger](python-13-debug.en.md) for actual values.

## Literal

`typing.Literal[value, …]`

Constrain the set of values allowed during analysis. `Literal["small", "large"]` accepts two strings while `str` accepts all strings. The annotation itself does not validate arguments at runtime.

```python
from typing import Literal

def choose(mode: Literal["graph", "table"]):
    return mode == "graph"

choose("table")
```

**Editor example**　Type a quote after the opening parenthesis of choose. The candidates are graph and table. Tab accepts the current value. Completing an unbound Literal also inserts its import. A single undo removes both edits.

## Running on the calculator

The desktop analyser knows typing. If the ROM lacks that module, importing it raises ImportError. Remove the import and annotations before deployment and validate values directly. This version rejects invalid input even when supplied by a variable.

```python
def choose(mode):
    if mode not in ("graph", "table"):
        raise ValueError("mode")
    return mode == "graph"

print(choose("table"))  # False
```

For [casioplot](python-11-plot.en.md) `draw_string` the bundled interface already restricts size. The script does not need to import typing.

[Language reference](python.en.md)
