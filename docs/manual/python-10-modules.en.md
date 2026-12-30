# 5. The import system

```text
import_stmt ::= "import" module ["as" name] ("," module ["as" name])*
              | "from" module "import" ("*" | names | "(" names [","] ")")
names       ::= name ["as" name] ("," name ["as" name])*
```

<a id="section-1"></a>

## 5.1. import and from

Code in one module gains access to objects in another by importing it. An `import` statement performs two operations. It searches for the named module, then binds a name in the current scope. Loading a source module for the first time executes its top-level statements. Subsequent imports can reuse the loaded module.

Use the module name without the `.py` suffix. Avoid source names that conflict with built-in modules.

| Statement | Call |
| --- | --- |
| `import arith` | `arith.twice(3)` |
| `import arith as a` | `a.twice(3)` |
| `from arith import twice` | `twice(3)` |
| `from arith import twice as f` | `f(3)` |

An import first locates the module and initializes it if necessary. It then binds names in the block containing the statement. An `as` clause changes the local name. After `import arith as a`, use `a.twice`. Referring to `arith` itself raises [`NameError`](python-12-types-exceptions.en.md#api-NameError) unless another binding provides it.

Importing a member makes that name directly available in the current block. Both forms below refer to the same function in `math`. A later assignment to `root` leaves `m.sqrt` unchanged.

```python
import math as m
from math import sqrt as root

print(root(9) == m.sqrt(9))  # True
root = 12
print(root, int(m.sqrt(9)))  # 12 3
```

`from m import *` can replace existing bindings in the importing module. If two modules both define `draw`, importing `grid` and `curve` by name lets you call both `grid.draw()` and `curve.draw()`.

**Dotted module names**　Where the plotting extension is available, `from matplotlib import pyplot as plt` binds the submodule to `plt`. The expression `plt.plot` accesses its attribute. The import does not bind the name `plot` in the importing module.

An import may occur inside a function. Module lookup and name binding then take place when the call reaches that statement. With `import math as m`, the name `m` is normally local to the function. A second function cannot use `m` in its own scope merely because the first function has executed the import. Imports can share a module object while their bindings follow the scope rules of their respective blocks.

<a id="section-2"></a>

## 5.2. Module initialization

Selecting a script in the calculator file list executes it under its module name. Running `main.py` sets `__name__` to `"main"`. A function definition creates a function, while a call enters its body. An entry point guarded only by `__name__ == "__main__"` does not run in this environment.

`from m import x` creates a binding in the importing module. Reassigning `m.x` later does not update that binding. A circular import can access another module before its initialization has finished.

Keep input, drawing and output under the control of the entry script. A top-level [`input()`](python-11-builtins.en.md#api-input) in a shared module waits for input on the first import, even if the caller only needs a calculation function. Default parameter expressions also run when the [function definition](python-08-functions.en.md#section-1) executes.

Definition order matters in a circular import. Suppose `a.py` imports `plot` from `b` before defining `scale`. If `b.py` starts with `from a import scale`, module `a` has not reached that definition yet. Move `scale` to a separate `units.py` and import it from both modules to remove the cycle.

To see the difference between a shared object and a copied binding, use the following content in **state.py**.

```python
values = [1]

def replace():
    global values
    values = [4]
```

Run this **main.py** in the same directory.

```python
import state
from state import values

state.values.append(2)
print(values)                   # [1, 2]
state.replace()
print(values, state.values)     # [1, 2] [4]
print(values is state.values)   # False
```

Both modules initially refer to the same list. The append is visible from both. The assignment in `replace` changes only the binding in `state`. Code that needs the module's current list after every replacement can look it up as `state.values` each time.

**Module attributes**　`__name__` gives the module name and `__file__` the source file name. Running `DEMO.py` from the file list sets them to `"DEMO"` and `"DEMO.py"` respectively. Functions resolve these names in the module that defines them.

<a id="section-3"></a>

## 5.3. Two-file project

Keep these files in the same folder. Save **arith.py** first.

```python
def twice(x):
    return 2 * x
```

Start **main.py** with F5. If the debugger stops on the first executable line, press F5 again to continue. The script prints 42.

```python
from arith import twice
print(twice(21))
```

To observe initialization order, replace the contents of the two files with the following code. Save **arith.py** first.

```python
print("load")
factor = 2

def scale(x):
    return factor * x
```

Then save **main.py**. Leave any open SHELL session and run the entry script afresh.

```python
import arith
from arith import factor

print(arith.scale(3))
factor = 5
print(factor, arith.factor)
print(arith.scale(3))
```

When the second import reuses the loaded `arith` module, the output is as follows.

```text
load
6
5 2
6
```

The assignment in `main` changes only its own `factor`. The function `scale` looks up global names in the module where it was defined, so the second call still multiplies by 2. If callers need different factors, make the factor a parameter and supply it at each call.

<a id="section-4"></a>

## 5.4. Dependency collection in the editor

When debugging starts with F5, Emu98 follows `import` and `from` statements recursively from the entry file, including imports inside functions and conditional branches. It sends each file only once and matches names without regard to case.

**Limits**　Discovery does not execute the program. Dynamic names, package directories and desktop packages are outside the transfer set. The ROM resolves names with no matching file.

**See also** [Debugger](python-18-debug.en.md) for stepping between the two modules.

Suppose the local directory contains `main.py` and `arith.py`, while the storage root contains another `arith.py` and a file named `units.py`. The entry imports `arith`, and the local `arith.py` imports `units`. The editor selects the local `arith.py` first and finds `units.py` on the calculator. Check the replacement prompt if the two versions of `arith.py` differ.

| Source of an import | Search order during collection |
| --- | --- |
| A local file | Saved `.py` files in the same directory, then the calculator storage root. |
| A file on the calculator | Only the storage root, even if the entry script is local. |
| No matching file in either location | Collection continues. The interpreter needs to resolve the name only when execution reaches the statement. |

The collector skips built-in modules such as `math`, `random` and `casioplot`. A `.pyi` file supplies type declarations only and cannot stand in for a source module. Files with unchanged contents are not rewritten.

If a local directory contains both `util.py` and `Util.py`, both match `import util`. The calculator can store only one under that name. Choose the version to send first. Then review the source, size and status of the entry point and its dependencies. Each file is classified as new, replacing an existing file or unchanged. Canceling either step leaves the files intact. A single new file can be sent directly.

<a id="section-5"></a>

## 5.5. Diagnosing import problems

In a fresh SHELL session, run `import arith` by itself. If that succeeds, inspect `arith.twice`. These two steps separate module lookup from attribute lookup. The following checks assume the first version of `arith.py` in section 5.3.

| Symptom | What to check |
| --- | --- |
| `import arith` raises `ImportError` | Check the current directory and actual filename. If the error originates inside `arith.py`, check its own imports. |
| `arith.twice` raises `AttributeError` | Check the spelling and case of the name and that the transferred version defines `twice`. |
| `twice(3)` raises `NameError` | Check whether the current block bound `arith`, `twice` or an alias. |
| The result has not changed after editing | Save the dependency, leave the old SHELL, check the destination and run the entry script again. |

An [`ImportError`](python-12-types-exceptions.en.md#api-ImportError) may also arise in a deeper import from a module body. Suppose `main` imports `curve` and `curve` imports `units`. A missing `units.py` prevents the entry file's import from completing even when `curve.py` is in storage memory. The line in `curve.py` named by the traceback identifies the missing dependency. See [reading an error message](python-faq-files.en.md#section-6).
