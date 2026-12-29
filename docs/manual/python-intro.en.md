# 1. Your first session

<a id="section-1"></a>

## 1.1. Calculate an interval

Press [[key:F4]] (SHELL) in the PYTHON file list. Enter `367 // 60` after `>>>` and press [[key:EXE]]. The result is `6`. Try `367 % 60` to obtain `7`. A recording of 367 seconds contains six whole minutes and seven seconds.

The shell displays expression results. A script evaluates expressions too, but you must request output. Press [[key:EXIT]] to return to the file list, create `clock.py` and enter the following.

```python
seconds = 367
minutes = seconds // 60
remaining = seconds % 60
print(minutes, "min", remaining, "s")
```

Press [[key:F2]] (RUN) in the calculator editor. The output is `6 min 7 s`. The equals sign binds the result on its right to the name on its left. `print` renders the arguments as text, separating them with spaces and appending a newline.

When you need both results, [divmod](python-11-builtins.en.md#api-divmod) returns them as a pair. Give each result a name in one assignment. Use `:02d` in the second replacement field to show the seconds with two digits.

```python
for seconds in [59, 60, 367]:
    minutes, rest = divmod(seconds, 60)
    print("{}:{:02d}".format(minutes, rest))
```

The three output lines correspond to the three intervals in the input.

```text
0:59
1:00
6:07
```

The first remainder is 59. Adding one second advances the minute from 0 to 1 and resets the seconds to 0. The third remainder is still the integer `7`. The leading zero comes from [format](python-12-methods.en.md#api-str.format).

<a id="section-2"></a>

## 1.2. Vary the input

Replace the constant with a prompt. `input` returns a string. `int` converts a string of decimal digits to an integer.

```python
seconds = int(input("Seconds? "))
print(seconds // 60, seconds % 60)
```

Enter `60` and expect `1 0`. Entering `1.5` raises `ValueError` because the decimal point is not valid in an integer string. See [validating input](python-decisions.en.md#section-2).

Writing `seconds = seconds + 1` reads the current value, adds one, then replaces the binding. Any earlier result computed from `seconds` retains its value. Try these commands in one shell session. Omit the `>>>` prompt when typing.

```text
>>> seconds = 59
>>> minutes = seconds // 60
>>> seconds = seconds + 1
>>> minutes
0
>>> seconds // 60
1
```

An assignment produces no output in the shell. The last two expressions ask different questions. The first retrieves the saved quotient. The second performs the division again. Put all calculations that depend on the new input below the call to `input` in a script.

<a id="section-3"></a>

## 1.3. Exercise

Convert 3,671 seconds to hours, minutes and seconds. Split the remainder after division by 3,600 into minutes and seconds. Expect `1 1 11`. Check an exact number of hours too.

```python
for seconds in [0, 59, 60, 3599, 3600, 3671]:
    hours, rest = divmod(seconds, 3600)
    minutes, rest = divmod(rest, 60)
    print(hours, minutes, rest)
    assert seconds == hours * 3600 + minutes * 60 + rest
    assert 0 <= minutes < 60 and 0 <= rest < 60
```

[divmod](python-11-builtins.en.md#api-divmod) returns a quotient and a remainder together. The comma on the left unpacks them. In the second assignment the call uses the old remainder in seconds before replacing it. For 3,599 seconds it yields 59 minutes and 59 seconds. One second later both fields roll over to zero.

The assertions check two separate properties. Reconstructing the total detects a lost remainder. Checking the field limits rejects `0 60 0` even though it represents exactly one hour. These checks assume nonnegative input. For a negative duration, split its absolute value and print the sign separately.
