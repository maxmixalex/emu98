# Versions and compatibility

[CASIO Python](python.en.md) » Versions and compatibility  |  [Previous](python.en.md)  |  [Next](python-tutorial.en.md)

A model determines which optional libraries are available. The OS version identifies the interpreter and APIs in a particular firmware release. The Emu98 version is independent of both.

## Scope

Chapter 14 of the CASIO software guide for the fx-9750GIII and fx-9860GIII, version 3.50, identifies the interpreter as a port of MicroPython 1.9.4. It also describes the calculator editor and shell. This table summarizes results from OS versions 3.50 and 3.71 run under Emu98 for all three models.

| Model | Modules common to 3.50 and 3.71 | Additional graphics |
| --- | --- | --- |
| fx-9750GIII | `builtins`, `math`, `random`, `casioplot` | None |
| fx-9860GIII | `builtins`, `math`, `random`, `casioplot` | None |
| Graph 35+E II | `builtins`, `math`, `random`, `casioplot` | `turtle`, `matplotlib.pyplot` |

**Version note** The listed interfaces have the same availability on the two releases. This comparison does not establish identical precision, allocation behavior or error handling.

## Porting from desktop Python

| Desktop code | On these OS versions | Alternative |
| --- | --- | --- |
| `f"x={x}"` | `SyntaxError` | `"x={}".format(x)` |
| `n: int = 0` | `SyntaxError` | `n = 0` |
| `import typing` | `ImportError` | Use it in a local `.pyi` file |
| `"abc"[::-1]` | `NotImplementedError` | `"".join(list("abc")[::-1])` |
| `pow(2, 5, 7)` | `NotImplementedError` | For small powers use `(2 ** 5) % 7` |

Check which operations an import supplies. For example, if a program uses `statistics` only for a mean, `sum(values) / len(values)` covers nonempty sequences. Keep the original handling of empty data as a separate branch.

## Choosing an entry point

The calculator runs `main.py` as a module named `main`. Put the call at the top level of the entry script and reusable definitions in a separate file. A call guarded only by `__name__ == "__main__"` will not run here. See [module initialization](python-10-modules.en.md#section-2).
