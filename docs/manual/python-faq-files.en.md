# Files and execution FAQ

<a id="section-1"></a>

## Why does a stored file not appear in PYTHON?

Check the directory and the actual extension. The name `demo.py.txt` ends in a text extension. The calculator list can omit files with non-ASCII names. Save a copy as `demo.py` and open its storage directory. Avoid initial digits and keywords.

The storage manager and PYTHON list answer different questions. The first can show the underlying file even when the current calculator directory differs from the one containing it. Start with a short, unique name such as `TST3.py` in the storage root and put `print(37)` in it. If this entry appears and runs, compare its location and suffix with the original file before changing the original contents.

<a id="section-2"></a>

## Why does RUN work when OPEN reports Invalid Data Size?

OPEN loads a script into an editor with fixed limits on lines and columns. RUN can pass it directly to the interpreter. For on-device editing, extract independent calculations into sibling modules and split long expressions inside parentheses. See [file format](python-transfer.en.md#section-1).

On the 3.50 editor, count physical lines and check the longest line independently. For example, a short program can exceed the 127-character line width through a long literal. An expression split across three physical lines is one logical line, yet occupies three of the editor's 150 lines. Pressing RUN successfully checks execution, while reopening a saved copy checks the editing limits.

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

Correct indentation prints just 10. Moving the last line inside the loop prints 2, 5 and 10. Compare output length as well as the last value when checking a transferred program.

<a id="section-4"></a>

## Why does an edited module still return the old result?

Check whether you edited a local file or its calculator copy. Save dependencies and resend from the entry script. A second import in the same shell can reuse an existing module object. Leave the shell and run the entry again to start a fresh interpreter.

If the module begins with `revision = 4`, the pair of commands `import arith` and `print(arith.revision)` tells you which definition loaded. If this prints 4 but a function still gives the earlier result, check for a second definition in the caller and for an alias that refers to an earlier function object. A fresh shell removes both kinds of leftover binding.

<a id="section-5"></a>

## Why do function definitions produce no output?

Defining a function does not call it. Check for a call at the end of the file and print the return value explicitly. Running `demo.py` from the file list gives the module the name `demo`. A call guarded only by `if __name__ == "__main__":` will be skipped.

```python
def area(width, height):
    return width * height

print(__name__)
print(area(3, 4))
```

The first line of output identifies the entry as loaded by the interpreter. The second should be 12. Removing only the outer `print` from the final line still computes the area, but a script discards that result. At a shell prompt the same expression would display the returned value.
