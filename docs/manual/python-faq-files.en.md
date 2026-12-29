# Files and execution FAQ

[CASIO Python](python.en.md) » [Frequently asked questions](python-faq.en.md) » Files and execution FAQ  |  [Previous](python-faq.en.md)  |  [Next](python-faq-code.en.md)

## Why does a stored file not appear in PYTHON?

Check the directory and the actual extension. The name `demo.py.txt` ends in a text extension. The calculator list can omit files with non-ASCII names. Save a copy as `demo.py` and open its storage directory. Avoid initial digits and keywords.

## Why does RUN work when OPEN reports Invalid Data Size?

OPEN loads a script into an editor with fixed limits on lines and columns. RUN can pass it directly to the interpreter. For on-device editing, extract independent calculations into sibling modules and split long expressions inside parentheses. See [file format](python-transfer.en.md#section-1).

## Why does indentation fail after a transfer?

Check for mixed tabs and spaces. The calculator editor expands a tab to two spaces on opening the file. Convert the source to spaces and check that each `else` and `except` aligns with the matching statement.

## Why does an edited module still return the old result?

Check whether you edited a local file or its calculator copy. Save dependencies and resend from the entry script. A second import in the same shell can reuse an existing module object. Leave the shell and run the entry again to start a fresh interpreter.

## Why do function definitions produce no output?

Defining a function does not call it. Check for a call at the end of the file and print the return value explicitly. Running `demo.py` from the file list gives the module the name `demo`. A call guarded only by `if __name__ == "__main__":` will be skipped.
