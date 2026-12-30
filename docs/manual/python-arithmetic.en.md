# 3. Numbers, strings and lists

The examples so far have used integers, floating-point numbers and strings. The meaning of an operator depends on the types of its operands. For example, `+` can add two numbers, join two strings or concatenate two lists.

<a id="section-1"></a>

## 3.1. Arithmetic

The operator `**` raises a number to a power. Exponentiation binds more tightly than a unary minus on its left, so `-3**2` means `-(3**2)`. Put parentheses around a negative base to square it.

```pycon
>>> 5 ** 2
25
>>> 2 ** 7
128
```

```pycon
>>> -3**2
-9
>>> (-3)**2
9
>>> 4 * 3.75 - 1
14.0
```

In mixed arithmetic with integers and floats the integer is converted to a float. Many decimal fractions have no exact representation as binary floating-point numbers. See [Floating-point arithmetic](python-tfloats.en.md) for the consequences when comparing values.

Floor division rounds towards negative infinity. For integers `a` and `b` with `b` nonzero, `a == (a // b) * b + a % b` always holds. A nonzero remainder has the sign of the divisor.

```pycon
>>> divmod(-17, 3)
(-6, 1)
>>> divmod(17, -3)
(-6, -1)
```

Python also has a built-in complex type. The suffix `j` or `J` denotes an imaginary number. For example, `abs(3 + 4j)` gives the magnitude `5.0`.

<a id="section-2"></a>

## 3.2. Strings

Text is represented by strings of type `str`. A string literal can use single or double quotes. To include the delimiting quote in the string, escape it with a backslash or use the other kind of quote as the delimiter.

```pycon
>>> print('doesn\'t')
doesn't
>>> print("doesn't")
doesn't
```

The representation of a string in the SHELL can differ from its printed form. The `print()` function omits the enclosing quotes and writes special characters represented by escape sequences.

```pycon
>>> s = 'First line.\nSecond line.'
>>> s
'First line.\nSecond line.'
>>> print(s)
First line.
Second line.
```

Use `+` for concatenation and `*` for repetition. Adjacent string literals in source code are joined automatically. This rule applies only to literals. To combine a variable with a literal, use `+`.

```pycon
>>> 3 * 'un' + 'ium'
'unununium'
>>> 'Py' 'thon'
'Python'
```

Strings support indexing, starting at zero. A single character is a string of length one. Negative indices count from the right, with `-1` referring to the last character.

```pycon
>>> word = 'Python'
>>> word[0]
'P'
>>> word[5]
'n'
>>> word[-1]
'n'
>>> word[-2]
'o'
>>> word[-6]
'P'
```

The slice `s[i:j]` selects the substring from position `i` up to but excluding `j`. An omitted start defaults to the beginning, and an omitted end to the end of the string. The half-open interval ensures that `s[:i] + s[i:]` always equals `s`.

```pycon
>>> word[0:2]
'Py'
>>> word[2:5]
'tho'
>>> word[:2]
'Py'
>>> word[4:]
'on'
>>> word[-2:]
'on'
>>> word[:2] + word[2:]
'Python'
>>> word[:4] + word[4:]
'Python'
```

An out-of-range index raises `IndexError`. Slice boundaries are clipped to the string. Strings are immutable. Assigning to `word[0]` raises `TypeError`. To replace a character, construct a new string.

```pycon
>>> word[4:42]
'on'
>>> word[42:]
''
>>> 'J' + word[1:]
'Jython'
>>> word[:2] + 'py'
'Pypy'
```

<a id="section-3"></a>

## 3.3. Lists

Compound data types group several values together. The most common is the list, written as comma-separated values between square brackets. The items can have different types. Lists support indexing, slicing and concatenation just as strings do.

```pycon
>>> squares = [1, 4, 9, 16, 25]
>>> squares
[1, 4, 9, 16, 25]
>>> squares[0]
1
>>> squares[-1]
25
>>> squares[-3:]
[9, 16, 25]
>>> squares + [36, 49, 64, 81, 100]
[1, 4, 9, 16, 25, 36, 49, 64, 81, 100]
```

Lists are mutable. The fourth item below should be the cube of 4. An assignment corrects this item in place. The `append` method adds a new item at the end.

```pycon
>>> cubes = [1, 8, 27, 65, 125]
>>> 4 ** 3
64
>>> cubes[3] = 64
>>> cubes
[1, 8, 27, 64, 125]
>>> cubes.append(216)
>>> cubes.append(7 ** 3)
>>> cubes
[1, 8, 27, 64, 125, 216, 343]
```

The built-in function `len` returns the number of items. Since an item can itself be a list, successive indices can select elements in a nested list.

```pycon
>>> a = ['a', 'b', 'c']
>>> n = [1, 2, 3]
>>> x = [a, n]
>>> x
[['a', 'b', 'c'], [1, 2, 3]]
>>> x[0]
['a', 'b', 'c']
>>> x[0][1]
'b'
```

<a id="section-4"></a>

## 3.4. Assignment and shallow copies

Simple assignment in Python does not copy data. Assigning a list to another variable gives that variable a reference to the existing list. Changes through one variable are visible through all references to the list. The `is` operator tests object identity.

```pycon
>>> rgb = ["Red", "Green", "Blue"]
>>> rgba = rgb
>>> rgb is rgba
True
>>> rgba.append("Alph")
>>> rgb
['Red', 'Green', 'Blue', 'Alph']
```

A slice returns a new list containing the selected items. The slice `rgba[:]` makes a shallow copy of the entire list. Replacing the last item in the copy leaves the original list unchanged.

```pycon
>>> correct_rgba = rgba[:]
>>> correct_rgba[-1] = "Alpha"
>>> correct_rgba
['Red', 'Green', 'Blue', 'Alpha']
>>> rgba
['Red', 'Green', 'Blue', 'Alph']
```

A shallow copy duplicates only the outer list. An item that is itself a list still refers to the same object in the original and the copy. For independent copies of matrix rows, see [Nested lists](python-data.en.md#section-5).
