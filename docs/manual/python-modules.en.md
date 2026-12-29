# Global module index

<a id="section-1"></a>

## On-device modules

The table is ordered by import name. “All three” means the fx-9750GIII, fx-9860GIII and Graph 35+E II. See [versions and compatibility](python-versions.en.md) for release scope.

| Module | Example | Availability |
| --- | --- | --- |
| [builtins](python-11-builtins.en.md) | `len(values)` | All three |
| [casioplot](python-14-plot.en.md) | `import casioplot as cp` | All three |
| [math](python-13-math.en.md) | `from math import pi, sqrt` | All three |
| [matplotlib.pyplot](python-15-pyplot.en.md) | `from matplotlib import pyplot as plt` | Graph 35+E II |
| [random](python-13-random.en.md) | `import random` | All three |
| [turtle](python-15-graph.en.md) | `import turtle as t` | Graph 35+E II |

The module name in a reference entry identifies where the object is defined. The expression in a program depends on the import statement. These imports all obtain the same square-root function. Each binds a different local name.

```python
import math
import math as m
from math import sqrt

print(math.sqrt(9), m.sqrt(9), sqrt(9))
print("sqrt" in dir(m))
```

The three calls yield 3.0 and the membership test yields `True`. If a name does not appear under an expected alias, check the binding created by the import before testing the arguments. Importing only a function with `from math import sqrt` does not itself bind the name `math`.

<a id="section-2"></a>

## Project modules

When importing `arith`, a sibling `arith.py` can provide the implementation. It belongs to that project alone. Choose names that do not collide with built-in modules. See [the import system](python-10-modules.en.md#section-3) for a complete two-file example.

An import can fail in three places. The interpreter must find the requested file, finish executing its top-level statements and obtain any separately requested member. Given `from arith import twice`, a missing `arith.py` and a missing dependency inside `arith.py` can both produce `ImportError`. An exception on a line within `arith.py` shows that loading reached the second stage.

A project can include a file named `units.py` containing `scale = 1000`. A sibling entry uses `import units` and reads `units.scale`. To make a desktop type declaration for it, keep `units.pyi` beside the source. The implementation needed by PYTHON remains `units.py`.
