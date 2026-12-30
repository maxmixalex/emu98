# 1. An introduction to Python

Python is an interpreted language. In the SHELL you can evaluate expressions and call functions interactively. You can also save a sequence of statements in a file and run them as a program. The same calculation illustrates both modes.

<a id="section-1"></a>

## 1.1. Interactive calculations

Select PYTHON in the main menu and press [[key:F4]] (SHELL) in the file list. Enter an expression at the primary prompt `>>>` and press [[key:EXE]] to evaluate it. Use `+`, `-`, `*` and `/` for arithmetic and parentheses for grouping.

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

Whole numbers such as `2`, `4` and `20` have type `int`. Numbers with a decimal point such as `5.0` and `1.6` have type `float`. Dividing two integers with `/` also produces a float. Use `//` for the floor of the quotient and `%` for the remainder.

```pycon
>>> 17 // 3
5
>>> 17 % 3
2
>>> 5 * 3 + 2
17
```

The built-in function [divmod](python-11-builtins.en.md#api-divmod) returns both values. For example, convert 367 seconds into minutes and seconds.

```pycon
>>> divmod(367, 60)
(6, 7)
```

<a id="section-2"></a>

## 1.2. Assignment

Use the equals sign (`=`) to assign a value to a variable. An assignment produces no output before the next prompt. Subsequent expressions can refer to the variable by name.

```pycon
>>> width = 20
>>> height = 5 * 9
>>> width * height
900
```

Python evaluates the expression on the right before assigning the result to the variable on the left. Thus `width = width + 1` increases `width` by one. Referring to an undefined name raises `NameError`.

One statement can assign to several variables. Assigning the two results of `divmod` to `minutes` and `seconds` makes each value available separately.

```pycon
>>> minutes, seconds = divmod(367, 60)
>>> minutes * 60 + seconds
367
>>> print(minutes, "min", seconds, "s")
6 min 7 s
```

The `print` function writes the values of its arguments. It omits quotation marks around strings, inserts a space between arguments and ends the line by default.

<a id="section-3"></a>

## 1.3. Saving statements in a program

Press [[key:EXIT]] to return to the file list. Press [[key:F3]] (NEW), enter `clock` and press [[key:EXE]] to create `clock.py`. Enter this program.

```python
total = int(input("Seconds? "))
minutes, seconds = divmod(total, 60)
print(minutes, "min", seconds, "s")
```

Press [[key:F2]] (RUN) in the editor and confirm with [[key:F1]] (Yes) if prompted to save. `input` displays the prompt, reads a line and returns a string. `int` converts that string to an integer. Entering `367` produces `6 min 7 s`.

In the SHELL, entering `divmod(total, 60)` displays its return value. In a file, Python evaluates the expression silently. Use `print` to display the result.

<a id="section-4"></a>

## 1.4. A first loop

This program prints the terms of the Fibonacci series below 10. Starting with 0 and 1, each new term is the sum of the previous two.

```python
a, b = 0, 1
while a < 10:
    print(a)
    a, b = b, a + b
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

While `a < 10` is true, the `while` loop executes the two indented statements. Python uses indentation to group statements into a block. Statements at the same level must have the same indentation.

The last line is another multiple assignment. Python evaluates the expressions on the right from left to right before assigning any values. For `a` equal to 3 and `b` equal to 5, these values are 5 and 8. Splitting the line into `a = b` followed by `b = a + b` would give the second statement the new value of `a`, 5.
