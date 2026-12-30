# 8. Input and output

There are at least two ways to display a number. We can let the interpreter echo it at the prompt, or call `print` in a program. A table requires a few more decisions, such as the width of a column, how many decimal places to show and what to do when a number no longer fits. Input poses the reverse problem of finding numbers and units in a string of characters.

<a id="section-1"></a>

## 8.1. Two representations of a string

```text
>>> line = "east\nnorth"
>>> line
'east\nnorth'
>>> print(line)
east
north
>>> len(line)
10
```

There are ten characters in `line`. The newline in the middle is one character, written with two characters, `\n`, in the literal. The SHELL echoes the quotes and backslash so that you can see what the string contains. The `print` function writes the newline itself, putting the second word on another line.

Both representations are available in a program. Use `str(x)` for a string suitable for display, or `repr(x)` for a representation of the object. When two words look alike but compare unequal, `print(repr(word))` often reveals a stray space.

<a id="section-2"></a>

## 8.2. Arranging the output

The `print` function inserts a space between arguments and a newline at the end. The keyword arguments `sep` and `end` let us substitute other strings. To control the width and precision of numbers, use the `format` method of a string.

```python
print("n", "n*n", "1/n", sep="   ")
for n in [1, 2, 4, 8, 16]:
    print("{:2d} {:4d} {:6.3f}".format(n, n*n, 1/n))
```

Braces mark places where values are to be inserted. The `2d` in the first field requests a decimal integer in at least two positions. The second field reserves four positions for its square. The `6.3f` in the third requests at least six positions for the number, with exactly three digits after the decimal point. The point and a minus sign each take a position.

The width is a minimum. The expression `"{:2d}".format(100)` still produces all of `"100"`, shifting later columns one position to the right. If a row is too wide, move units to the heading or put a long label on a line of its own. There is no need to round the underlying value to the displayed precision.

Units in column headings are valuable on a display with room for only a few items per line. Changing a period column from seconds to milliseconds lets `1.005` appear as the integer `1005`. A conversion needed only for display can wait until the line is formatted while the stored data keep their original units.

<a id="section-3"></a>

## 8.3. Reading numbers from the keyboard

The function `input` displays a prompt, waits for [[key:EXE]] and returns a string. The three characters in `025` could be a station identifier or the number 25. It is up to the program to decide. Keep the identifier as a string to preserve its leading zero.

```python
station = input("Station? ")
height = int(input("Height mm? "))
print(station, "{:.3f} m".format(height / 1000))
```

On the fx-9860GIII 3.50, a prompt exceeding 16 characters is displayed as its first 15 characters followed by `~`. Use `print` for a longer explanation and keep just the name and units in the prompt. To read two numbers together, `"14  28".split()` treats consecutive whitespace as one separator. After unpacking the result with `x, y = text.split()`, convert each string to a number.

<a id="section-4"></a>

## 8.4. Getting data from a file

Desktop Python programs often use `open` to obtain a file object. The usual file stream interface is unavailable here. A table of constants that must survive between runs can be written as a module. This listing includes both the table and the loop that uses it.

```python
sites = [("025", 780), ("026", 912), ("031", 568)]
for name, height in sites:
    print(name, height)
```

Put the first line in `levels.py` and replace it here with `from levels import sites` to share the table between programs. Appending to the list at run time changes the object in this session only. To make a new entry available on a subsequent run, edit and save the source file.
