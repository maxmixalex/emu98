# 1. Your first session

[CASIO Python](python.en.md) » [The Python tutorial](python-tutorial.en.md) » 1. Your first session  |  [Previous](python-tutorial.en.md)  |  [Next](python-arithmetic.en.md)

## 1.1. Calculate an interval

Press F4 (SHELL) in the PYTHON file list. Enter `367 // 60` after `>>>` and press EXE. The result is `6`. Try `367 % 60` to obtain `7`. A recording of 367 seconds contains six whole minutes and seven seconds.

The shell displays expression results. A script evaluates expressions too, but you must request output. Press EXIT to return to the file list, create `clock.py` and enter the following.

```python
seconds = 367
minutes = seconds // 60
remaining = seconds % 60
print(minutes, "min", remaining, "s")
```

Press F2 (RUN) in the calculator editor. The output is `6 min 7 s`. The equals sign binds the result on its right to the name on its left. `print` renders the arguments as text, separating them with spaces and appending a newline.

## 1.2. Vary the input

Replace the constant with a prompt. `input` returns a string. `int` converts a string of decimal digits to an integer.

```python
seconds = int(input("Seconds? "))
print(seconds // 60, seconds % 60)
```

Enter `60` and expect `1 0`. Entering `1.5` raises `ValueError` because the decimal point is not valid in an integer string. See [validating input](python-decisions.en.md#section-2).

## 1.3. Exercise

Convert 3,671 seconds to hours, minutes and seconds. Split the remainder after division by 3,600 into minutes and seconds. Expect `1 1 11`. Check an exact number of hours too.
