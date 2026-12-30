# 16. Appendix

<a id="section-1"></a>

## 16.1. Interactive Mode

The calculator’s interactive interpreter runs in the SHELL. Press [[key:F4]] (SHELL) at the file list. Use [[key:UP]] and [[key:DOWN]] to select a line from the history, then [[key:EXE]] to copy it to the input line. Edit the line or press [[key:EXE]] again to execute it.

The history stores text. Recalling and executing an expression evaluates names using their current bindings.

```pycon
>>> price = 100
>>> price * 5 // 100
5
>>> price = 180
>>> price * 5 // 100
9
```

The recalled expression yields `9`. Recalling the earlier output `5` would evaluate only the literal `5`. For history limits and the effect of leaving the SHELL, see [Using the SHELL](python-shell.en.md).

<a id="section-2"></a>

## 16.2. Error Handling

When an error occurs, the interpreter prints an error message and a stack traceback. Interactive mode returns to the primary prompt. An unhandled exception in a script stops execution of that script.

Pressing [[key:AC/ON]] during execution raises [`KeyboardInterrupt`](python-12-types-exceptions.en.md#api-KeyboardInterrupt), which can be handled by a [`try`](python-09-errors.en.md#section-2) statement. If interrupted between readings, this program reports how many integers have been read.

```python
values = []
try:
    while True:
        values.append(int(input("n? ")))
except KeyboardInterrupt:
    print(len(values))
```

The `except KeyboardInterrupt` clause handles user interruptions only. Text that cannot be converted to an integer still raises [`ValueError`](python-12-types-exceptions.en.md#api-ValueError). For retrying after invalid input, see [Handling Exceptions](python-terrors.en.md#section-2).

<a id="section-3"></a>

## 16.3. Coding Style

When writing longer, more complex pieces of Python code, it is a good time to discuss coding style.

Most Python projects follow the style guide in PEP 8. It promotes a highly readable and attractive style. Some of the most important points follow.

- Use four spaces per indentation level, and no tabs.
- Wrap lines so they do not exceed 79 characters.
- Use blank lines to separate functions, classes and larger blocks within functions.
- Put comments on a line of their own when possible.
- Use docstrings.
- Use spaces around operators and after commas, with no spaces just inside brackets, as in `a = f(1, 2) + g(3, 4)`.
- Name classes and functions consistently. Use `UpperCamelCase` for classes, `lowercase_with_underscores` for functions and methods, and `self` as the name of the first argument of an instance method.

For files shared with the calculator, keep source characters within ASCII. Group a long expression in parentheses and split it across several lines. Indent continued lines to keep the structure visible on the small display.

```python
def distance(x1, y1, x2, y2):
    """Return the distance between two points."""
    return ((x2 - x1)**2
            + (y2 - y1)**2)**0.5

print(distance(1, 2, 4, 6))
```
