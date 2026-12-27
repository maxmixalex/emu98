# Modules and dependencies

## import and from

Omit `.py` from a module name. The first import runs the module's top-level code. Later imports can reuse cached definitions. Avoid filenames that shadow built-ins such as math.

| Statement | Call |
| --- | --- |
| `import arith` | `arith.twice(3)` |
| `import arith as a` | `a.twice(3)` |
| `from arith import twice` | `twice(3)` |
| `from arith import twice as f` | `f(3)` |

## Two-file project

Keep these files in the same folder. Save **arith.py** first.

```python
def twice(x):
    return 2 * x
```

Start **main.py** with F5. The script prints 42.

```python
from arith import twice
print(twice(21))
```

## How F5 collects dependencies

**Search path**　A local script uses regular .py files in the same directory, excluding symbolic links. A script opened on the calculator uses modules from the storage root. File matching ignores case.

**Traversal**　Follow explicit import and from statements recursively, including those in functions and conditional branches. Each file is sent once. Collection terminates on cycles, though circular imports can still fail at run time. Review existing files before replacement.

**Limits**　Discovery does not execute the program. Dynamic names, package directories and desktop packages are outside the transfer set. The ROM resolves names with no matching file.

[Contents](python.en.md)　[‹ Scope and objects](python-07-scope.en.md)　[Input and exceptions ›](python-09-errors.en.md)
