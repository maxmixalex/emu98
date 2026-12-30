# 2. Using the Python interpreter

PYTHON mode provides two ways to run Python code. In the SHELL the interpreter reads and executes commands interactively. Running a program from the file list or editor executes the statements in the file and displays the output in the SHELL.

<a id="section-1"></a>

## 2.1. Interactive mode

Press [[key:F4]] (SHELL) in the file list. The interpreter displays its primary prompt `>>>` when ready for the next command. Press [[key:EXE]] to submit the line. Names defined earlier in the session remain available.

```pycon
>>> radius = 5
>>> import math
>>> int(math.pi * radius ** 2)
78
>>> print("r =", radius)
r = 5
```

After `import math`, the prefix `math.` gives access to the module's constants and functions. The operator `**` denotes a power. Here `int` takes the integer part of the area. In interactive mode the interpreter displays the representation of an expression's value unless that value is `None`. The `print` function writes its own output and returns `None`.

Select a history line with [[key:UP]] or [[key:DOWN]], press [[key:EXE]] to copy it to the prompt, edit it and press [[key:EXE]] again to execute it. The history includes both input and output. Recalling the formula evaluates it with the current radius. Recalling `78` gives just that integer.

<a id="section-2"></a>

## 2.2. Reading commands from a file

Use a program file for statements spanning several lines. Return to the file list with [[key:EXIT]] and press [[key:F3]] (NEW) to create `area.py`. The program computes areas from diameters.

```python
import math

for d in [4, 6, 8]:
    r = d / 2  # diameter to radius
    area = math.pi * r ** 2
    print(d, "{:.2f}".format(area))
```

A Python comment starts with `#` and runs to the end of the physical line. It can occupy a whole line or follow code. A `#` inside a string is an ordinary character. The interpreter ignores comments.

Press [[key:F2]] (RUN) in the editor, or select the saved program in the file list and press [[key:F1]] (RUN). The format specification `.2f` displays two digits after the decimal point.

```text
4 12.57
6 28.27
8 50.27
```

<a id="section-3"></a>

## 2.3. Interrupts and session state

The interpreter returns to the prompt when a program finishes. Pressing [[key:AC/ON]] during execution requests an interrupt, which raises `KeyboardInterrupt`. If the program leaves it unhandled, the interpreter displays the exception and returns to the prompt.

Leaving the SHELL clears the objects and name bindings of the session. History lines may remain visible after reopening it, but modules must be imported and variables defined again. Include the necessary imports in each program file. See [Interactive SHELL](python-shell.en.md).

<a id="section-4"></a>

## 2.4. Source encoding and indentation

For a source file shared between a computer and the calculator, use UTF-8 with ASCII characters. The calculator editor converts a tab to two spaces. Indent with spaces consistently to preserve the grouping of statements across editors.

The calculator editor has limits on line count and length independent of the memory available to the interpreter. Some files can be run from the list but cannot be edited on the calculator. See [Transferring files](python-transfer.en.md) and [Creating files](python-files.en.md).
