# Versions and compatibility

CASIO Python is based on MicroPython. The calculator operating system supplies the interpreter and built-in modules. Code completion and type checking run on the host computer and can recognize syntax and libraries unavailable on the calculator.

<a id="section-1"></a>

## Available modules

All models listed here provide `casioplot`. Support for `turtle` and `matplotlib.pyplot` depends on the calculator.

| Model | Common modules | Additional graphics |
| --- | --- | --- |
| [[model:fx-9750GIII]] | `builtins`, `math`, `random`, `casioplot` | None |
| [[model:fx-9860GIII]] | `builtins`, `math`, `random`, `casioplot` | None |
| [[model:Graph 35+E II]] | `builtins`, `math`, `random`, `casioplot` | `turtle`, `matplotlib.pyplot` |

A script for all three models can use `casioplot` for point graphics. Keep an optional plotting import inside the function that needs it. This allows the rest of the module to load on a calculator without that library.

```python
def plot(x, y):
    try:
        from matplotlib import pyplot as plt
    except ImportError:
        for pair in zip(x, y):
            print(pair)
        return
    plt.plot(x, y)
    plt.show()

plot([0, 1, 2], [0, 1, 4])
```

Here the caller supplies equally long sequences. A missing library selects tabular output. A failure in `plot` or `show` propagates to the caller, since neither operation belongs to the import handler.

<a id="section-2"></a>

## Porting from desktop Python

| Desktop code | Calculator result | Alternative |
| --- | --- | --- |
| `f"x={x}"` | `SyntaxError` | `"x={}".format(x)` |
| `n: int = 0` | `SyntaxError` | `n = 0` |
| `import typing` | `ImportError` | Use it in a local `.pyi` file |
| `"abc"[::-1]` | `NotImplementedError` | `"".join(list("abc")[::-1])` |
| `pow(2, 5, 7)` | `NotImplementedError` | For small powers use `(2 ** 5) % 7` |

Check which operations an import supplies. For example, if a program uses `statistics` only for a mean, `sum(values) / len(values)` covers nonempty sequences. Keep the original handling of empty data as a separate branch.

A conditional branch can defer an import, but it cannot hide unsupported syntax. The parser reads both suites of an `if` before the condition is evaluated. Replace f-strings throughout a source file, including assignments in branches that will never run on a calculator. Move desktop-only annotations into a [stub](python-16-types.en.md#section-4).

For a sequence of measurements, replace `enumerate(values)` with `for i in range(len(values)):` and access `values[i]`. For a one-pass iterator, maintain an explicit counter and advance it once per item, including rejected readings if the number identifies the original position.

Some porting differences appear only at runtime. In particular, `sorted(values, key=abs)` may exchange items whose keys compare equal, and `round(1.25, 1)` and `"{:.1f}".format(1.25)` may choose different sides of a midpoint. To preserve the input order of tied records, include the position in the [sort key](python-11-builtins.en.md#api-sorted). For later calculations based on the displayed result, [round the value](python-11-builtins.en.md#api-round) to the required number of places before converting it to text.

<a id="section-3"></a>

## Choosing an entry point

The calculator runs `main.py` as a module named `main`. Put the call at the top level of the entry script and reusable definitions in a separate file. A call guarded only by `__name__ == "__main__"` will not run here. See [module initialization](python-10-modules.en.md#section-2).

<a id="section-4"></a>

## Documentation sources

The tutorial, language and library references, topic guides, programming FAQ and glossary incorporate selections from the Python Software Foundation’s Python 3.15.3 documentation and its Simplified Chinese translation. The material has been abridged, translated and adapted for the syntax and APIs implemented on the calculator, with new sections on calculator operation, graphics and debugging in Emu98. The version number identifies the source documentation.

For copyright notices, the PSF license and the license for code examples, see `Python documentation` under **Help → About Emu98 → Details**.
