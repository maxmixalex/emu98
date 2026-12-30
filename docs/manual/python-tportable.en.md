# 14. Sharing programs between a computer and a calculator

MicroPython on a calculator and Python on a computer can use the same source files. When porting a program, first check the syntax that both interpreters accept, then the built-in objects and library modules that it uses. Operations involving files, the keyboard or the display can usually be isolated in a few functions.

<a id="section-1"></a>

## 14.1. Computation and display

Consider a bar chart of non-negative integers. The longest bar fills a line and the others are scaled proportionally. The function `widths` takes a non-empty sequence and a maximum length, and returns the number of units each bar occupies. A unit may be a character or a pixel.

```python
def widths(values, limit):
    largest = max(values)
    if largest == 0:
        return [0] * len(values)
    return [x * limit // largest for x in values]

for width in widths([3, 7, 2, 4], 14):
    print("*" * width)
```

```text
******
**************
****
********
```

The expression `x * limit // largest` scales the value before discarding the fractional part. Reversing the operations changes the result. For instance, `3 // 7 * 14` gives 0, while `3 * 14 // 7` gives 6. When all the values are zero, no scale can be computed and the function returns the corresponding number of zeros.

On a monochrome display, compute the pixel widths with `widths(values, 128)` and draw the columns in `range(width)` for each bar. Recompute from the original data whenever the width changes. Using the character counts as input would lose the fractions discarded during scaling.

<a id="section-2"></a>

## 14.2. Syntax and optional modules

The interpreter parses the entire file before executing its first statement. Even expressions in branches that never run must have valid syntax. For instance, the calculator does not accept formatted string literals. Putting `f"{value:.2f}"` in the body of `if False:` still produces a `SyntaxError`. Both environments accept `"{:.2f}".format(value)`.

Modules are loaded when an `import` statement executes. The following function prints a point's coordinates if the graphics module is unavailable.

```python
def mark(x, y):
    try:
        import casioplot as cp
    except ImportError:
        print("Point", x, y)
    else:
        cp.clear_screen()
        cp.set_pixel(x, y)
        cp.show_screen()

mark(64, 32)
```

Only the import belongs in the `try` clause. If it succeeds, the `else` clause runs and any exceptions raised there propagate to the caller. Errors during drawing are therefore kept separate from a missing module.

<a id="section-3"></a>

## 14.3. Program entry points

When `fibo.py` is executed directly on a computer, the interpreter sets `__name__` to `"__main__"`. This lets statements guarded by `if __name__ == "__main__":` run when the file is used as a script and be skipped when it is imported.

Running `fibo.py` from the calculator's file list loads it under the module name `"fibo"`, so that condition is false. The [entry script in Chapter 7](python-tmodules.en.md#section-4) puts the calls in a separate file that runs in both environments. A computer application that reads data from disk can provide its own entry script while importing the same `fibo` module.

<a id="section-4"></a>

## 14.4. Organizing source files

Lines may be broken inside parentheses, brackets or braces. Long expressions can break before operators, and calls can have one argument per line. Four spaces per indentation level avoid differences in tab widths between editors. See [Source files](python-files.en.md) for the filenames and line lengths accepted by the calculator's editor.

In the Emu98 program editor, open the entry file and press `F5` to send the project and start debugging. A matching `.pyi` file can supply type information to the editor. The runtime imports the `.py` file. See [Module stubs](python-16-types.en.md#section-4) and [Sending a project](python-transfer.en.md#section-3).
