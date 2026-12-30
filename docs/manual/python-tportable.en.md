# 14. Sharing programs with a computer

Writing with a computer keyboard and keeping the program on a calculator is convenient. The two interpreters share a considerable part of the language, especially for calculations using numbers, strings, lists and functions. Differences often arise at the edges of a program, where it loads files, obtains input and presents a result.

<a id="section-1"></a>

## 14.1. Separating calculation from presentation

Suppose we want a bar chart. Whatever the output device, values need to be converted to lengths at a chosen scale. Have this operation return integers, leaving the caller to decide how to draw the bars.

```python
def widths(values, limit):
    largest = max(values)
    if largest == 0:
        return [0] * len(values)
    return [x * limit // largest for x in values]

for width in widths([3, 7, 2, 4], 14):
    print("*" * width)
```

The argument to `widths` is a nonempty list of nonnegative integers. The longest row occupies 14 characters. For pixels, change the limit to 128 and call `set_pixel` from `0` through `width - 1` along each row. Both displays have a natural interpretation for an input made up entirely of zeros. Every bar has length zero.

Coordinates provide another example. A table can retain its heights in centimeters throughout. Only the conversion from height to row needs the display height and the number of rows left for a title. Replacing each reading by its row number would leave only rounded pixel positions from which to recover the readings for a different plot or vertical scale.

<a id="section-2"></a>

## 14.2. Syntax and module availability

The interpreter analyses the whole file before executing its first statement. Syntax must be recognised even in a branch that is never taken. The calculator does not recognise formatted string literals, for example. Putting `f"{value:.2f}"` inside an `if False:` suite still prevents execution. The expression `"{:.2f}".format(value)` works on both systems.

Modules are loaded upon reaching an `import` statement. We can therefore wait until we want a graph before importing a graphics module, or select another display when it is unavailable.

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

Only the import is protected. On a system that has the module, an inappropriate coordinate type still produces an error at the offending statement. Keeping these operations in one function lets the rest of the code deal solely with coordinates.

<a id="section-3"></a>

## 14.3. Choosing an entry point

Running a Python file directly on a computer normally sets `__name__` to `"__main__"`. Running `map1.py` from the calculator file list sets it to the module name `"map1"`. Putting the only function call under `if __name__ == "__main__":` would therefore leave the calculator without any output.

A simple arrangement keeps definitions in a common module and uses a short file to import it and call its functions. Use that short file as the entry point on either system. If the computer version must read data from disk, give it a different entry file that imports the same calculation module.

<a id="section-4"></a>

## 14.4. Keeping the files editable

On the computer, enclose long expressions in parentheses and spread them over several lines. Four spaces per indentation level avoid relying on the way an editor displays tabs. If a file grows too long, move a group of related functions to another module. Keeping each file within the calculator editor’s line and column limits lets you make changes away from the computer.

In Emu98, F5 from the entry file sends the project and starts debugging. If a module comes with a matching `.pyi` stub the editor can read type information from it. The calculator still needs the `.py` file to run. See [module stubs](python-16-types.en.md#section-4) and [sending a project](python-transfer.en.md#section-3).
