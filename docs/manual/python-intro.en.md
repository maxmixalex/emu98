# 1. A first encounter

A lap timer has a useful property. Pressing a key records the time since the start of the race without stopping the clock. Suppose the first three readings were 63, 127 and 188 seconds. Which lap was the fastest?

Two subtractions suffice. Now consider a race of twenty laps. You want every lap time, and you want to use the same calculation for other runners. Copying the readings by hand is already becoming a nuisance. Let us begin with a smaller question about time, see how Python expresses a calculation and then apply it to a whole race.

<a id="section-1"></a>

## 1.1. Minutes and seconds

Press [[key:F4]] (SHELL) in the PYTHON file list. Enter `367 // 60` after `>>>` and press [[key:EXE]]. The result is `6`. Try `367 % 60` to obtain `7`. A recording of 367 seconds contains six whole minutes and seven seconds.

The shell displays expression results. A script evaluates expressions too, but you must request output. Press [[key:EXIT]] to return to the file list, then [[key:F3]] (NEW). Type `clock` and press [[key:EXE]]. The calculator supplies the `.py` extension. Enter the following in the editor.

```python
seconds = 367
minutes = seconds // 60
remaining = seconds % 60
print(minutes, "min", remaining, "s")
```

Press [[key:F2]] (RUN) in the editor. If prompted to save, press [[key:F1]] (Yes). The output is `6 min 7 s`. An assignment with `=` binds the name on the left to the result on the right. The function `print` converts the items to text, separates them with spaces and writes a newline at the end.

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

## 1.2. Names and assignment

Opening the file to change `seconds = 367` every time is more trouble than doing the division in the shell. We can ask the program to wait for a number. The call to `input` displays a prompt and passes the line it reads to `int` as a string. The latter converts a string of decimal digits to a number.

```python
seconds = int(input("Seconds? "))
print(seconds // 60, seconds % 60)
```

With `60` as input the quotient is 1 and the remainder is 0, so the program prints `1 0`. Entering `1.5` raises `ValueError` because the decimal point is not valid in an integer string. See [validating input](python-terrors.en.md#section-2).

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

## 1.3. Working through a sequence

Back to our lap timer. Square brackets group several values, separated by commas, into a list. We could put the list directly in a `for` statement. Giving it the name `splits` makes it easy to see which numbers to change for another race.

```python
splits = [63, 127, 188]
previous = 0
for current in splits:
    seconds = current - previous
    print(seconds)
    previous = current
```

Each time round the loop, `for` takes a reading, calls it `current` and executes the three indented lines. The first reading is 63. The clock started at zero, so this reading is also the time for the first lap. Next, `current` becomes 127 while `previous` still holds 63. The second lap took 64 seconds. The last subtraction gives 188 minus 127, or 61, making the third lap the fastest.

Two small details matter here. The assignment `previous = 0` runs only once. Inside the loop it would forget the preceding reading every time. The assignment `previous = current` must come after the subtraction or the two numbers would always agree. Python uses indentation to say which statements belong together and are to be repeated. The spaces at the beginning of a line are part of the program.

<a id="section-4"></a>

## 1.4. Keeping the results

Our program displays each lap time as it goes. To report the best time separately at the end we should keep the results at hand. An empty list is written `[]`. Lists have a method called `append`. Calling `laps.append(x)` adds `x` to the end of `laps`.

```python
splits = [63, 127, 188]
previous = 0
laps = []
for current in splits:
    laps.append(current - previous)
    previous = current

print(laps)
print("Best:", min(laps))
```

The last two lines return to the left margin. By this point the list contains every lap time and `min` selects the smallest. Another line, `print(sum(laps))`, would display the total time. We can apply different operations to the same readings without changing the loop.

```text
[63, 64, 61]
Best: 61
```
