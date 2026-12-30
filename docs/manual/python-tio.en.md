# 8. Input and Output

So far we have encountered two ways of writing values, expression statements and the [`print()`](python-11-builtins.en.md#api-print) function. On the calculator, expressions are echoed in the SHELL. Use `print()` to produce output from a script.

<a id="section-1"></a>

## 8.1. str and repr

If you just need to display a variable for debugging, convert the value to a string with [`repr()`](python-11-builtins.en.md#api-repr) or [`str()`](python-11-builtins.en.md#api-str).

The `str()` function returns a human-readable representation. The `repr()` function aims for an expression readable by the interpreter. When an object has no special human-readable representation, `str()` returns the same value as `repr()`. Numbers, lists and dictionaries often look the same with either function. Strings have two distinct representations.

```pycon
>>> s = 'Hello, world.'
>>> str(s)
'Hello, world.'
>>> repr(s)
"'Hello, world.'"
>>> str(1/7) == repr(1/7)
True
>>> x = 10 * 3.25
>>> y = 200 * 200
>>> s = 'The value of x is ' + repr(x) + ', and y is ' + repr(y) + '...'
>>> print(s)
The value of x is 32.5, and y is 40000...
>>> hello = 'hello, world\n'
>>> hellos = repr(hello)
>>> print(hellos)
'hello, world\n'
>>> repr((x, y, ('spam', 'eggs')))
"(32.5, 40000, ('spam', 'eggs'))"
```

<a id="section-2"></a>

## 8.2. The String format() Method

Here is the basic usage of [`str.format()`](python-12-methods.en.md#api-str.format).

```pycon
>>> print('We are the {} who say "{}!"'.format('knights', 'Ni'))
We are the knights who say "Ni!"
```

The braces and the characters inside them, called format fields, are replaced with objects passed into `str.format()`. A number in braces refers to the position of an object in the argument list.

```pycon
>>> print('{0} and {1}'.format('spam', 'eggs'))
spam and eggs
>>> print('{1} and {0}'.format('spam', 'eggs'))
eggs and spam
```

Keyword arguments are referred to by name.

```python
print('This {food} is {adjective}.'.format(
      food='spam', adjective='absolutely horrible'))
```

```text
This spam is absolutely horrible.
```

Positional and keyword arguments can be combined.

```python
print('The story of {0}, {1}, and {other}.'.format('Bill', 'Manfred',
                                                   other='Georg'))
```

```text
The story of Bill, Manfred, and Georg.
```

An integer after the `:` specifies a minimum field width. This is useful for aligning columns.

For example, these lines produce a neatly aligned table of integers, their squares and their cubes.

```python
for x in range(1, 11):
    print('{0:2d} {1:3d} {2:4d}'.format(x, x*x, x*x*x))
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

The `d` presentation type produces decimal integers. For alignment, padding and precision see [Replacement Fields and Format Specifications](python-12-methods.en.md#section-8).

<a id="section-3"></a>

## 8.3. Reading from the Keyboard

The [`input`](python-11-builtins.en.md#api-input) function displays a prompt, reads a line submitted with [[key:EXE]] and returns the string without its line ending. Keeping a station identifier such as `025` as a string preserves the leading zero. Convert the height to an integer for arithmetic.

```python
station = input("Station? ")
height = int(input("Height mm? "))
print(station, "{:.3f} m".format(height / 1000))
```

A single line can contain several fields. The call `split(",")` separates fields at commas. This code expects exactly two integers, such as `14,28`. An incorrect field count or a failed integer conversion raises [`ValueError`](python-12-types-exceptions.en.md#api-ValueError).

```python
x, y = input("x,y? ").split(",")
print(int(x) + int(y))
```

<a id="section-4"></a>

## 8.4. Reading Data from a Module

The calculator's [`open`](python-11-builtins.en.md#api-open) does not provide desktop Python's regular file stream interface. A fixed data set needed across runs can be stored as a Python module. Save the following definition as `levels.py`.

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
