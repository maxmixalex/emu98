# 3. An Informal Introduction to Python

In the following examples input and output are distinguished by the presence or absence of prompts (`>>>` and `...`). To repeat an example, type everything after the prompt. Lines without a prompt are output from the interpreter.

Many of the examples in this manual, even those entered at the interactive prompt, include comments. Comments in Python start with a hash character, `#`, and extend to the end of the physical line. They can appear at the start of a line or after whitespace or code. A hash character within a string literal is just a hash character. Since comments clarify the code and are ignored by Python, they may be omitted when typing examples.

```python
  # First comment
spam = 1  # Second comment
          # Third comment
text = "# This is a string, not a comment."
```

<a id="section-1"></a>

## 3.1. Using Python as a Calculator

The interpreter acts as a simple calculator. Type an expression and it will write the value. Expression syntax is straightforward. The operators `+`, `-`, `*` and `/` perform arithmetic and parentheses group expressions. For example,

```pycon
>>> 2 + 2
4
>>> 50 - 5*6
20
>>> (50 - 5*6) / 4
5.0
>>> 8 / 5
1.6
```

Integers like `2`, `4` and `20` have type [`int`](python-11-builtins.en.md#api-int). Numbers with a fractional part like `5.0` or `1.6` have type [`float`](python-11-builtins.en.md#api-float). We will see more numeric types later in this tutorial.

Division (`/`) always returns a float. Use `//` for floor division with an integer result and `%` for the remainder.

```pycon
>>> round(17 / 3, 5)
5.66667
>>> 17 // 3
5
>>> 17 % 3
2
>>> 5 * 3 + 2
17
```

Use the `**` operator to calculate powers[^1].

```pycon
>>> 5 ** 2
25
>>> 2 ** 7
128
```

The equals sign (`=`) assigns a value to a variable. After an assignment no result is displayed before the next interactive prompt.

```pycon
>>> width = 20
>>> height = 5 * 9
>>> width * height
900
```

Trying to use a variable that has never been assigned a value gives an error.

```pycon
>>> n
NameError: name 'n' is not defined
```

Python has full support for floating point. Operators with mixed type operands convert the integer operand to floating point.

```pycon
>>> 4 * 3.75 - 1
14.0
```

Python also has built-in support for complex numbers. Use a `j` or `J` suffix to indicate the imaginary part, as in `3+5j`.

<a id="section-2"></a>

## 3.2. Text

Besides numbers, Python can also manipulate text, represented by type [`str`](python-11-builtins.en.md#api-str) and called strings. This includes characters such as `!`, words like `rabbit`, names like `Paris` and sentences like `Got your back.`. Single and double quotes have the same effect[^2].

```pycon
>>> 'spam eggs'
'spam eggs'
>>> "Paris rabbit got your back :)! Yay!"
'Paris rabbit got your back :)! Yay!'
>>> '1975'
'1975'
```

To quote a quote, escape it by preceding it with a backslash (`\`), or use a different type of quote.

```pycon
>>> 'doesn\'t'
"doesn't"
>>> "doesn't"
"doesn't"
>>> '"Yes," they said.'
'"Yes," they said.'
>>> "\"Yes,\" they said."
'"Yes," they said.'
>>> '"Isn\'t," they said.'
'"Isn\'t," they said.'
```

In the shell, a string definition and its output may look different. The [`print()`](python-11-builtins.en.md#api-print) function omits the enclosing quotes and prints escaped special characters, producing more readable output.

```pycon
>>> s = 'First line.\nSecond line.'
>>> s
'First line.\nSecond line.'
>>> print(s)
First line.
Second line.
```

If backslashes should not introduce special characters, use a raw string by adding an `r` before the opening quote.

```pycon
>>> print('C:\this\name')
C:      his
ame
>>> print(r'C:\this\name')
C:\this\name
```

A raw string cannot end in an odd number of backslashes.

String literals can span multiple lines. One way is to use triple quotes. End of line characters are automatically included, but this can be prevented by placing a `\` at the end of the line. In this example the initial newline is omitted.

```python
print("""\
Usage: thingy [OPTIONS]
     -h                        Display this usage message
     -H hostname               Hostname to connect to
""")
```

```text
Usage: thingy [OPTIONS]
     -h                        Display this usage message
     -H hostname               Hostname to connect to
```

Strings can be concatenated with `+` and repeated with `*`.

```pycon
>>> 3 * 'un' + 'ium'
'unununium'
```

Two or more string literals next to each other are automatically concatenated.

```pycon
>>> 'Py' 'thon'
'Python'
```

This is particularly useful for breaking up long strings.

```pycon
>>> text = ('Put several strings within parentheses '
...         'to have them joined together.')
>>> text
'Put several strings within parentheses to have them joined together.'
```

Only literals work this way. Variables and expressions cannot be joined by placing them side by side.

```pycon
>>> prefix = 'Py'
>>> prefix 'thon'
SyntaxError: invalid syntax
>>> ('un' * 3) 'ium'
SyntaxError: invalid syntax
```

To concatenate variables or a variable and a literal use `+`.

```pycon
>>> prefix + 'thon'
'Python'
```

Strings can be indexed, with the first character at index 0. A character is simply a string of length one.

```pycon
>>> word = 'Python'
>>> word[0]
'P'
>>> word[5]
'n'
```

Indices may also be negative numbers, starting to count from the right.

```pycon
>>> word[-1]
'n'
>>> word[-2]
'o'
>>> word[-6]
'P'
```

Since -0 is the same as 0, negative indices start at -1.

In addition to indexing, which obtains individual characters, slicing allows you to obtain a substring.

```pycon
>>> word[0:2]
'Py'
>>> word[2:5]
'tho'
```

Slice indices have useful defaults. An omitted first index defaults to zero. An omitted second index defaults to the size of the string.

```pycon
>>> word[:2]
'Py'
>>> word[4:]
'on'
>>> word[-2:]
'on'
```

The start is always included and the end always excluded. Consequently `s[:i] + s[i:]` always equals `s`.

```pycon
>>> word[:2] + word[2:]
'Python'
>>> word[:4] + word[4:]
'Python'
```

For non-negative indices within bounds, the length of a slice is the difference of the indices. For instance, `word[1:3]` has length 2.

An index out of range gives an error.

```pycon
>>> word[42]
IndexError: string index out of range
```

Out of range slice indices are handled gracefully.

```pycon
>>> word[4:42]
'on'
>>> word[42:]
''
```

Python strings cannot be changed. Assigning to an indexed position in a string gives an error.

```pycon
>>> word[0] = 'J'
TypeError: 'str' object does not support item assignment
>>> word[2:] = 'py'
TypeError: 'str' object does not support item assignment
```

If you need a different string, create a new one.

```pycon
>>> 'J' + word[1:]
'Jython'
>>> word[:2] + 'py'
'Pypy'
```

The built-in function [`len()`](python-11-builtins.en.md#api-len) returns the length of a string.

```pycon
>>> s = 'supercalifragilisticexpialidocious'
>>> len(s)
34
```

<a id="section-3"></a>

## 3.3. Lists

Python knows a number of compound data types for grouping other values. The most versatile is the list, written as comma-separated values between square brackets. Lists may contain items of different types, although usually the items all have the same type.

```pycon
>>> squares = [1, 4, 9, 16, 25]
>>> squares
[1, 4, 9, 16, 25]
```

Like strings and other sequence types, lists can be indexed and sliced.

```pycon
>>> squares[0]
1
>>> squares[-1]
25
>>> squares[-3:]
[9, 16, 25]
```

Lists also support concatenation.

```pycon
>>> squares + [36, 49, 64, 81, 100]
[1, 4, 9, 16, 25, 36, 49, 64, 81, 100]
```

Strings are immutable. Lists are mutable, so their contents can be changed.

```pycon
>>> cubes = [1, 8, 27, 65, 125]
>>> 4 ** 3
64
>>> cubes[3] = 64
>>> cubes
[1, 8, 27, 64, 125]
```

The [`list.append()`](python-12-methods.en.md#api-list.append) method adds an item to the end of the list.

```pycon
>>> cubes.append(216)
>>> cubes.append(7 ** 3)
>>> cubes
[1, 8, 27, 64, 125, 216, 343]
```

Simple assignment in Python never copies data. When you assign a list to a variable, the variable refers to the existing list. Any changes made to that list through one variable are visible through all the others that refer to it.

```pycon
>>> rgb = ["Red", "Green", "Blue"]
>>> rgba = rgb
>>> id(rgb) == id(rgba)
True
>>> rgba.append("Alph")
>>> rgb
['Red', 'Green', 'Blue', 'Alph']
```

All slice operations return a new list containing the requested elements. The following slice returns a shallow copy of the list.

```pycon
>>> correct_rgba = rgba[:]
>>> correct_rgba[-1] = "Alpha"
>>> correct_rgba
['Red', 'Green', 'Blue', 'Alpha']
>>> rgba
['Red', 'Green', 'Blue', 'Alph']
```

Assignment to slices can change the size of a list or clear it entirely.

```pycon
>>> letters = ['a', 'b', 'c', 'd', 'e', 'f', 'g']
>>> letters
['a', 'b', 'c', 'd', 'e', 'f', 'g']
>>> letters[2:5] = ['C', 'D', 'E']
>>> letters
['a', 'b', 'C', 'D', 'E', 'f', 'g']
>>> letters[2:5] = []
>>> letters
['a', 'b', 'f', 'g']
>>> letters[:] = []
>>> letters
[]
```

The built-in function [`len()`](python-11-builtins.en.md#api-len) also applies to lists.

```pycon
>>> letters = ['a', 'b', 'c', 'd']
>>> len(letters)
4
```

Lists can be nested, for example by placing lists inside a list.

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

## 3.4. First Steps Towards Programming

Of course, we can use Python for tasks more complicated than adding two and two. For instance, here is an initial subsequence of the Fibonacci series.

```python
a, b = 0, 1
while a < 10:
    print(a)
    a, b = b, a+b
```

```text
0
1
1
2
3
5
8
```

This example introduces several new features.

The first line contains a multiple assignment. The variables `a` and `b` simultaneously get the new values 0 and 1. The last line uses it again. All the expressions on the right are evaluated from left to right before any of the assignments takes place.

The [`while`](python-07-flow.en.md#section-2) loop runs as long as the condition, here `a < 10`, remains true. Any non-zero integer is true, and zero is false. A sequence such as a string or list is true if it has non-zero length. The comparison operators are `<` (less than), `>` (greater than), `==` (equal to), `<=` (less than or equal to), `>=` (greater than or equal to) and `!=` (not equal to).

The body of the loop is indented. Indentation groups statements in Python. Each line in a block must be indented by the same amount.

The [`print()`](python-11-builtins.en.md#api-print) function writes the values of its arguments. It handles multiple arguments including floating point numbers and strings. Strings are printed without quotes and a space is inserted between items.

```pycon
>>> i = 256*256
>>> print('The value of i is', i)
The value of i is 65536
```

The keyword argument `end` prevents the newline after the output, or ends the output with a different string.

```python
a, b = 0, 1
while a < 1000:
    print(a, end=',')
    a, b = b, a+b
```

```text
0,1,1,2,3,5,8,13,21,34,55,89,144,233,377,610,987,
```

**Footnotes**

[^1]: Since `**` binds more tightly than a unary `-` on its left, `-3**2` is interpreted as `-(3**2)`, which gives `-9`. Use `(-3)**2` to get `9`.

[^2]: Special characters such as `\n` have the same meaning in both forms. Inside single quotes a double quote needs no escaping, but a single quote must be written as `\'`, and conversely for double quotes.
