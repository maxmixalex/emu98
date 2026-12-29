# Global module index

[CASIO Python](python.en.md) » Global module index  |  [Previous](python-faq-model.en.md)  |  [Next](python-index.en.md)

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

## Project modules

When importing `arith`, a sibling `arith.py` can provide the implementation. It belongs to that project alone. Choose names that do not collide with built-in modules. See [the import system](python-10-modules.en.md#section-3) for a complete two-file example.
