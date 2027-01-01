# Type annotations

<a id="section-1"></a>

## Function annotations

The Python runtime does not enforce function type annotations. Type checkers and editors use annotations to detect call errors and provide code completion. Emu98 uses Astral ty to analyze the current buffer and neighboring modules. When the return annotation is omitted, the analyzer infers the result type from reachable return expressions.

```python
def add(x: int, y: int):
    return x + y

value = add(2, 3)
```

Both parameters are integers, so the inferred result and the type of `value` are `int`. Under **Preferences -> Editor** enable inline types to display both in the source view. Hints occupy no source positions and are excluded from the saved file.

Annotations do not convert arguments. A static checker flags `add("2", "3")` for incompatible argument types. Executing the call on the calculator concatenates the strings and returns `"23"`. Calling `add("2", 3)` instead gives `+` two incompatible operands and raises `TypeError` at runtime.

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

`typing.Literal[value, …]` is a special annotation form for defining literal types. It tells a type checker that an object must have one of the specified literal values. The calculator does not supply the `typing` module. The editor understands `Literal` in local stubs and includes such declarations for `casioplot`.

For example, a call to `draw_string` accepts the size names `"small"`, `"medium"` and `"large"`. Completing the argument inserts a string into the source without importing typing.

```python
import casioplot as cp
cp.draw_string(1, 1, "A", (0, 0, 0), "medium")
cp.show_screen()
```

A `Literal` describes particular acceptable values. Both `"large"` and `"Large"` are strings, but only the former matches this parameter. When the size comes from `input`, the program must classify the value it reads. This example maps digit keys to known names and retains the medium size for any other input.

```python
import casioplot as cp
choice = input("Size 1-3? ")
if choice == "1":
    size = "small"
elif choice == "3":
    size = "large"
else:
    size = "medium"
cp.clear_screen()
cp.draw_string(2, 2, "A", (0, 0, 0), size)
cp.show_screen()
```

The size argument follows the color. The tuple `(0, 0, 0)` is one argument and `size` is the fifth. See [draw_string](python-14-plot.en.md#api-casioplot.draw_string).

<a id="section-3"></a>

## Runtime boundaries

The calculator does not support variable annotations. Writing `count: int = 0` raises `SyntaxError`. Write `count = 0` in the program and declare `count: int` in a stub if necessary. The `__future__` module is unavailable.

A function definition may include parameter and return annotations. The interpreter neither evaluates annotation expressions nor creates an `__annotations__` attribute on the function. In `def distance(x: float) -> float:` the two occurrences of `float` supply information to static analysis tools. Converting the string `"3.5"` to a floating-point number still requires an explicit call to `float`.

The statement `from typing import Literal` executes at runtime and raises `ImportError` on the calculator. Put imports and declarations needed solely for checking types in a stub.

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

The overloads describe a correspondence between input and output. Combining them into “takes an integer or a list and returns an integer or a list” loses the fact that one integer yields one integer. The editor can select an overload using the argument, while the implementation chooses the actual path with `isinstance` at runtime.
