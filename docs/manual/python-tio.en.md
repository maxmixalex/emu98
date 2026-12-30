# 8. Input and output

In interactive mode the interpreter displays expression values. Programs commonly use `print` to write several items with a separator and line ending. For control over field width, alignment or the number of decimal places, construct a string with `str.format` first.

<a id="section-1"></a>

## 8.1. str and repr

The `str()` function produces a human-readable string. The `repr()` function produces a representation of the object. For many numeric objects they give the same result. On a string, `str` returns the string itself while `repr` includes quotation marks and any necessary escapes.

```pycon
>>> s = 'Hello, world.'
>>> print(str(s))
Hello, world.
>>> print(repr(s))
'Hello, world.'
>>> str(1/7) == repr(1/7)
True
>>> print(repr("A\nB"))
'A\nB'
```

A printed list or tuple shows the representation of each element. This distinguishes the string `"42"` from the integer `42` and reveals leading and trailing spaces.

```pycon
>>> print("42", 42)
42 42
>>> print(["42", 42, " A "])
['42', 42, ' A ']
```

<a id="section-2"></a>

## 8.2. Formatting output

Braces and the characters between them form a replacement field. The `str.format` method replaces each field with the formatted value of an argument. A number inside the braces identifies a positional argument by index. With no numbers, the fields consume positional arguments from left to right.

```pycon
>>> print('{0} and {1}'.format('spam', 'eggs'))
spam and eggs
>>> print('{1} and {0}'.format('spam', 'eggs'))
eggs and spam
```

A minimum width after the colon is useful for aligning columns. This program prints integers, their squares and their cubes. The format code `d` denotes a decimal integer.

```python
for x in range(1, 11):
    print("{0:2d} {1:3d} {2:4d}".format(x, x*x, x*x*x))
```

```text
 1   1    1
 2   4    8
 3   9   27
 4  16   64
 5  25  125
 6  36  216
 7  49  343
 8  64  512
 9  81  729
10 100 1000
```

A value wider than the field is displayed in full. The specification `.3f` requests three decimal places, while `02d` requests a decimal integer with a minimum width of two and leading zeros. Outside a field, `{{` and `}}` stand for single braces. See [Format specifications](python-12-methods.en.md#section-8).

```pycon
>>> import math
>>> print("{:.3f}".format(math.pi))
3.142
>>> print("{:02d}:{:02d}".format(6, 7))
06:07
```

<a id="section-3"></a>

## 8.3. Reading keyboard input

The `input` function displays a prompt, reads a line submitted with [[key:EXE]] and returns the string without its line ending. Keeping a station identifier such as `025` as a string preserves the leading zero. Convert the height to an integer for arithmetic.

```python
station = input("Station? ")
height = int(input("Height mm? "))
print(station, "{:.3f} m".format(height / 1000))
```

A single line can contain several fields. The call `split(",")` separates fields at commas. This code expects exactly two integers, such as `14,28`. An incorrect field count or a failed integer conversion raises `ValueError`.

```python
x, y = input("x,y? ").split(",")
print(int(x) + int(y))
```

<a id="section-4"></a>

## 8.4. Reading data from a module

The calculator's `open` does not provide desktop Python's regular file stream interface. A fixed data set needed across runs can be stored as a Python module. Save the following definition as `levels.py`.

```python
sites = [("025", 780), ("026", 912), ("031", 568)]
```

Place the following program in the same directory as `levels.py`. Each iteration unpacks a record into a station identifier and a height. The second column gives the height in metres.

```python
from levels import sites

for name, height in sites:
    print(name, "{:.3f}".format(height / 1000))
```

```text
025 0.780
026 0.912
031 0.568
```

Changing `sites` at run time affects only the list in memory. To persist a change, edit and save the module source. Importing a module executes its top-level statements, so this technique is appropriate for data supplied with the program.
