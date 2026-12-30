# Frequently asked questions

<a id="section-1"></a>

## What does an error message tell me?

An import can execute quite a bit of code. Suppose `main.py` starts with `import table`, and one of the values in a table in `table.py` comes from `int("1.5")`. The traceback in the shell leads through two files and ends in `ValueError`. The calculator has already found `table.py`. The failure is in reading a string containing a decimal point as an integer. Changing directories or renaming the file will not help.

The same `import table` may raise `ImportError`. A last source location on the import in `main.py` suggests a missing `table` module. A location on `import units` in `table.py` points instead to a missing `units`. There is a further step in `from table import rate`. After initialization the interpreter must fetch `rate` from the module. Defining only `RATE` will cause that step to fail.

A `SyntaxError` occurs while the interpreter is still reading the program. The indicated token is often the first one that cannot follow what came before. A closing parenthesis missing from the end of one line may make an assignment on the next look like a function argument. See [syntax errors](python-terrors.en.md#section-1) and [exception propagation](python-09-errors.en.md#section-3).

<a id="section-2"></a>

## Where to start

File and execution questions cover the file list, editor and shell. Programming questions address data representation, names, return values and iteration. For a program that imports and plots on another calculator or computer but fails on this one, see the group on models and tools.

- [Files and execution FAQ](python-faq-files.en.md)
  - [Why does a stored file not appear in PYTHON?](python-faq-files.en.md#section-1)
  - [Why does RUN work when OPEN reports Invalid Data Size?](python-faq-files.en.md#section-2)
  - [Why does indentation fail after a transfer?](python-faq-files.en.md#section-3)
  - [Why does an edited module still return the old result?](python-faq-files.en.md#section-4)
  - [Why do function definitions produce no output?](python-faq-files.en.md#section-5)

- [Programming FAQ](python-faq-code.en.md)
  - [Why does adding 3 to an input of 12 fail?](python-faq-code.en.md#section-1)
  - [Why does changing one cell change an entire column?](python-faq-code.en.md#section-2)
  - [Why did sorting leave my variable equal to None?](python-faq-code.en.md#section-3)
  - [Why does a second iteration yield no values?](python-faq-code.en.md#section-4)
  - [Why do default arguments retain values between calls?](python-faq-code.en.md#section-5)
  - [Why is a decimal result slightly different from the expected value?](python-faq-code.en.md#section-6)
  - [Why do lambdas defined in a loop all return the same result?](python-faq-code.en.md#section-7)
  - [What are negative indices?](python-faq-code.en.md#section-8)
  - [Why does -22 // 10 return -3?](python-faq-code.en.md#section-9)

- [Calculator, graphics and tools FAQ](python-faq-model.en.md)
  - [Why does importing turtle or pyplot fail?](python-faq-model.en.md#section-1)
  - [Why is nothing visible after set_pixel?](python-faq-model.en.md#section-2)
  - [Why does reversal work on a list but fail on a string?](python-faq-model.en.md#section-3)
  - [Why does a type-checked program raise ImportError?](python-faq-model.en.md#section-4)
  - [Why was a breakpoint skipped?](python-faq-model.en.md#section-5)
