# Creating and running a script

The labels below refer to the English interface on the fx-9750GIII and fx-9860GIII. Check the current labels along the bottom of the screen before using a function key.

<a id="section-1"></a>

## Create a file

Choose PYTHON from the main menu. Press [[key:F3]] (NEW) in the file list, type `AREA` and press [[key:EXE]]. The calculator supplies the `.py` extension. An empty directory displays only NEW and SHELL.

Use one to eight ASCII letters and digits, beginning with a letter. Avoid Python keywords and built-in module names. File names are case insensitive. Identifiers inside a script are case sensitive, so `Length` and `length` can designate different objects.

<a id="section-2"></a>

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

The body of each branch begins one level to the right of `if`. The keyword `else` starts in the same column as `if`. Move the cursor back to the first column to append a statement that should run after either branch. For example, add `print("Done")` at the end and run with both a positive and a negative radius. If the message appears only for positive radii and zero, that line still belongs to `else`.

<a id="section-3"></a>

## Run and locate errors

Press [[key:F2]] (RUN) in the script editor and enter `2`. Expect a value near 12.566. [[key:EXIT]] returns to the editor. Alternatively, highlight the file in the list and press [[key:F1]] (RUN). In that case, leaving the shell returns to the file list.

If an error occurs, note the file, line number and final exception type. Use OPEN on that file, select LINE under JUMP and enter the number. For a syntax error, check the preceding line for an unclosed bracket or string.

| Input | Last successful step | Result |
| --- | --- | --- |
| `2` | Multiply by the square of the radius | About `12.566` |
| `0` | Evaluate the same formula | Zero |
| `-1` | Test `r < 0` | `Negative` |
| `2 cm` | Read a line of text | `ValueError` during conversion |

Input such as `2 cm` fails before the comparison. To allow another attempt without rerunning the file, keep the conversion inside a loop. Put the unit in the prompt so the input itself consists of the number alone.

```python
from math import pi

while True:
    text = input("Radius (cm)? ")
    if text == "":
        break
    try:
        r = float(text)
    except ValueError:
        print("Number?")
        continue
    if r < 0:
        print("Negative")
        continue
    print(pi * r * r, "cm^2")
```

Save this version as `AREA2.py`. Run it from the list, enter each of the four test cases and submit an empty line. The empty line leaves the loop before conversion. [[key:EXIT]] then takes you back to the list, where the original `AREA.py` is still available.
