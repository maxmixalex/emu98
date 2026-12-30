# Creating and running a script

The labels below refer to the English interface on the fx-9750GIII and fx-9860GIII. Check the current labels along the bottom of the screen before using a function key.

<a id="section-1"></a>

## Create a file

Choose PYTHON from the main menu. Press [[key:F3]] (NEW) in the file list, type `AREA` and press [[key:EXE]]. The calculator supplies the `.py` extension. An empty directory displays only NEW and SHELL.

Use one to eight ASCII letters and digits, beginning with a letter. Avoid Python keywords and built-in module names. File names are case insensitive. Identifiers inside a script are case sensitive, so `Length` and `length` can designate different objects.

While entering a name, [[key:F5]] (A↔a) switches letter case. The storage manager handles names on disk, and imports also follow Python naming rules. A name beginning with a digit or a reserved word prevents the script from running correctly. To avoid a name shared with a built-in module, choose a descriptive name such as `angles.py`.

In the file list, press [[key:F6]] (SRC), enter part of a file name and press [[key:EXE]]. File search ignores case. To find a statement, open the file first and use the script editor's text search.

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

In the script editor [[key:F4]] (CHAR) opens the letter, symbol and operator menu. The catalog also supplies functions and imports. For the conditional here, press [[key:F6]], [[key:F1]] (COM), then [[key:F2]] (ifelse). The cursor is placed at the condition of `if`. The two branch bodies are each indented automatically by two spaces.

SAVE in the FILE menu overwrites the current file. SV·AS saves under a different name. To keep the original area formula, save a separate file with SV·AS before editing the conversion.

Both branch bodies begin one level to the right of `if` and `else` lines up with `if`. To execute `print("Done")` after either branch, start it in the first column. Aligning it with `print(pi * r * r)` puts it in the `else` suite and displays the message only for a nonnegative radius.

<a id="section-3"></a>

## Run and locate errors

Press [[key:F2]] (RUN) in the script editor. If prompted to save, press [[key:F1]] (Yes) to save and run. Enter `2` at `Radius?` and press [[key:EXE]]. The area of a circle of radius 2 appears as approximately 12.566. Press [[key:EXIT]] to return to the editor. You can also select the file in the list and press [[key:F1]] (RUN) or [[key:EXE]]. In that case leaving the shell returns to the file list.

An exception report gives a file name and line number. In the file list select the named file and press [[key:F2]] (OPEN). In the editor press [[key:F6]], [[key:F3]] (JUMP), then [[key:F3]] (LINE). Enter the line number and press [[key:EXE]]. For syntax errors an unclosed bracket or quote can precede the indicated position.

To find a known name, press [[key:F6]], [[key:F4]] (SRC), enter the text and press [[key:EXE]]. The editor searches from the start of the file and moves to the first match. While SRC remains visible at the bottom, press [[key:F1]] (SRC) to continue the search.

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

Save this version as `AREA2.py`. Entering `2 cm` fails conversion, prints `Number?` and prompts for another radius. Entering `0` produces a zero area. Pressing [[key:EXE]] alone supplies an empty line and `break` ends the loop before conversion. Press [[key:EXIT]] to return to the screen from which the script was started.
