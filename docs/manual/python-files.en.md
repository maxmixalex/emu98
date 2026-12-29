# Creating and running a script

[CASIO Python](python.en.md) » [Using the calculator and Emu98](python-using.en.md) » Creating and running a script  |  [Previous](python-using.en.md)  |  [Next](python-shell.en.md)

The labels below refer to the English interface on the fx-9750GIII and fx-9860GIII. Check the current labels along the bottom of the screen before using a function key.

## Create a file

Choose PYTHON from the main menu. Press F3 (NEW) in the file list, type `AREA` and press EXE. The calculator supplies the `.py` extension. An empty directory displays only NEW and SHELL.

Use one to eight ASCII letters and digits, beginning with a letter. Avoid Python keywords and built-in module names. File names are case insensitive. Identifiers inside a script are case sensitive, so `Length` and `length` can designate different objects.

## Edit and save

```python
from math import pi

r = float(input("Radius? "))
if r < 0:
    print("Negative")
else:
    print(pi * r * r)
```

Use CHAR to select characters and CATALOG for functions and imports. COM can insert a conditional or loop skeleton. Move to its placeholders and fill in the condition and body. Check for automatic indentation after a colon.

SAVE in the FILE menu overwrites the current file. Save As creates a file under a new name. Make a copy before making changes if you need the original.

## Run and locate errors

Press F2 (RUN) in the script editor and enter `2`. Expect a value near 12.566. EXIT returns to the editor. Alternatively, highlight the file in the list and press F1 (RUN). In that case, leaving the shell returns to the file list.

If an error occurs, note the file, line number and final exception type. Use OPEN on that file, select LINE under JUMP and enter the number. For a syntax error, check the preceding line for an unclosed bracket or string.
