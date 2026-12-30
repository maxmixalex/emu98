# Files and execution FAQ

<a id="section-1"></a>

## Why does a stored file not appear in PYTHON?

Check the directory and the actual extension. The name `demo.py.txt` ends in a text extension. The calculator list can omit files with non-ASCII names. Save a copy as `demo.py` and open its storage directory. Avoid initial digits and keywords.

There is another distinction between a name in the file list and a name in an `import`. A file may be called `year-2.py`, but a hyphen denotes subtraction in Python source, so `import year-2` is a syntax error. Name the file `year_2.py` and use `import year_2` in a script in the same directory.

<a id="section-2"></a>

## Why does RUN work when OPEN reports Invalid Data Size?

OPEN loads a script into an editor with fixed limits on lines and columns. RUN can pass it directly to the interpreter. For on-device editing, extract independent calculations into sibling modules and split long expressions inside parentheses. See [file format](python-transfer.en.md#section-1).

In the calculator editor a line holds at most 127 characters and a file at most 150 lines. An expression spread over three physical lines occupies three editor lines even though the interpreter reads a single logical line. Here the interpreter joins adjacent string literals. The newline and indentation do not become part of the string.

```python
title = ("No.  Temp.  "
         "Pressure")
print(title)
```

<a id="section-3"></a>

## Why does indentation fail after a transfer?

Check for mixed tabs and spaces. The calculator editor expands a tab to two spaces on opening the file. Convert the source to spaces and check that each `else` and `except` aligns with the matching statement.

A missing indentation level can also produce a valid program with different output. Compare the last two lines below. The running total belongs inside the loop. The final output belongs outside it.

```python
total = 0
for n in [2, 3, 5]:
    total += n
print(total)
```

The final line aligns with `for` and prints just the total, 10. One more level of indentation would print the partial sums 2, 5 and 10 as the loop runs. The final value of `total` is the same in either case.

<a id="section-4"></a>

## Why does an edited module still return the old result?

Check whether you edited a local file or its calculator copy. Save dependencies and resend from the entry script. A second import in the same shell can reuse an existing module object. Leave the shell and run the entry again to start a fresh interpreter.

The statement `from arith import twice` binds the function itself to `twice` in the current scope. Even assigning a new value to `arith.twice` leaves this local name referring to the old function. After `import arith`, on the other hand, each call to `arith.twice(21)` looks up the attribute on the module object. See [module initialization](python-10-modules.en.md#section-2).

<a id="section-5"></a>

## Why do function definitions produce no output?

Defining a function does not call it. Check for a call at the end of the file and print the return value explicitly. Running `demo.py` from the file list gives the module the name `demo`. A call guarded only by `if __name__ == "__main__":` will be skipped.

```python
def area(width, height):
    return width * height

print(__name__)
print(area(3, 4))
```

Save the file as `demo.py` and run it from the list. The two lines of output are `demo` and `12`. A last line containing just `area(3, 4)` would still compute the area, and the script would discard the return value. Enter the same call at the shell prompt and the shell echoes its value.

<a id="section-6"></a>

## What does an error message tell me?

An import can execute quite a bit of code. Suppose `main.py` starts with `import table`, and one of the values in a table in `table.py` comes from `int("1.5")`. The traceback in the shell leads through two files and ends in `ValueError`. The calculator has already found `table.py`. The failure is in reading a string containing a decimal point as an integer. Changing directories or renaming the file will not help.

The same `import table` may raise `ImportError`. A last source location on the import in `main.py` suggests a missing `table` module. A location on `import units` in `table.py` points instead to a missing `units`. There is a further step in `from table import rate`. After initialization the interpreter must fetch `rate` from the module. Defining only `RATE` will cause that step to fail.

A `SyntaxError` occurs while the interpreter is still reading the program. The indicated token is often the first one that cannot follow what came before. A closing parenthesis missing from the end of one line may make an assignment on the next look like a function argument. See [syntax errors](python-terrors.en.md#section-1) and [exception propagation](python-09-errors.en.md#section-3).
