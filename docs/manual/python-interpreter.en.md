# 2. Using the interpreter

The Python interpreter can execute a command as you type it or read an entire program from a file. On the calculator both routes lead to the SHELL. This is a convenient place to get acquainted with a function, inspect the parts of an expression or run a program you have saved.

<a id="section-1"></a>

## 2.1. Entering commands at the prompt

Choose PYTHON from the main menu and press [[key:F4]] (SHELL) in the file list. When the interpreter is ready for a command the cursor flashes after `>>>`. Type a line there and press [[key:EXE]]. An expression can refer to names defined on earlier lines.

```text
>>> radius = 5
>>> import math
>>> int(math.pi * radius ** 2)
78
>>> print("r =", radius)
r = 5
```

The operator `**` denotes exponentiation. The statement `import math` makes the constants and functions of the mathematics module accessible through `math.`. The first two lines do some work without producing a line of output. The third is an expression and the interpreter displays its value. On the last line `print` chooses the characters to display. Here `int` takes the integer part of the area.

Use [[key:UP]] or [[key:DOWN]] to select an earlier line. Press [[key:EXE]] once to bring its text to the input position, where you may edit it, then again to execute it. Recall the formula after changing the radius to 8 and the interpreter uses the new radius. Recall the previous numerical answer instead and all you enter is a constant.

<a id="section-2"></a>

## 2.2. Reading a program from a file

To repeat several commands or to enter an indented loop, press [[key:EXIT]] to return to the file list and use [[key:F3]] (NEW) to create `AREA.py`. Enter this program in the editor. A `#` outside a string introduces a comment that runs to the end of the line. Use ASCII characters for comments in the calculator editor.

```python
import math

for d in [4, 6, 8]:
    r = d / 2  # diameter to radius
    area = math.pi * r ** 2
    print(d, "{:.2f}".format(area))
```

Press [[key:F2]] (RUN) in the editor. For a saved file you can also select it in the list and press [[key:F1]] (RUN). Each line shows a diameter followed by an area with two decimal places. Moving the `print` line back to the left margin would display only the final circle.

```text
4 12.57
6 28.27
8 50.27
```

<a id="section-3"></a>

## 2.3. After a program finishes

At the end of the file the prompt reappears, with the results still on the screen. If you return to the file list and reopen the SHELL, the old text may still be visible even though the interpreter has been initialised again. Names have to be defined and modules imported anew. This explains the `import math` in the file even though we had already typed the command at the prompt.

Press [[key:AC/ON]] to interrupt a running program. This is useful if, for instance, you left out the statement that changes the condition in a `while` loop. The message `KeyboardInterrupt` identifies an interruption from the keyboard. Return to the editor, add the missing statement, save the file and start again.

<a id="section-4"></a>

## 2.4. How source files are stored

The calculator editor saves text. Both editors can read the same characters when a file from a computer uses UTF-8 and contains only ASCII characters. Indent the source with spaces throughout. Opening a file on the calculator converts a tab to two spaces, so mixing spaces and tabs can alter the structure of the program.

The calculator editor and the running interpreter have separate limits. A file might run from the list yet be too long to open for editing. See [file transfer](python-transfer.en.md) and [creating files](python-files.en.md) for line and naming conventions.
