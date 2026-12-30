# 4. Control flow

A program normally runs from top to bottom. An `if` statement chooses a path through it, while `for` and `while` specify which statements to repeat. The introductory line of each ends with a colon. Indent the lines that follow, aligning statements at the same level.

<a id="section-1"></a>

## 4.1. The if statement

A train leaves a platform every 12 minutes. It is 29 minutes since the first departure. How long until the next train? The remainder `29 % 12` tells us that the last train left five minutes ago. Subtracting this from the interval gives seven. If the remainder is zero a train is leaving just now, so let us count the waiting time as zero.

```python
elapsed = 29
if elapsed < 0:
    wait = -elapsed
elif elapsed % 12 == 0:
    wait = 0
else:
    wait = 12 - elapsed % 12
print(wait)
```

An `elif` introduces another alternative with a condition of its own. There can be as many as needed. Our first alternative handles the time before the first train. As soon as one condition holds, its suite runs and the other alternatives are skipped. An optional `else` catches any cases left over. Equality is written with two equals signs. Compare `wait = 0` with `wait == 0`.

<a id="section-2"></a>

## 4.2. for and range

A `for` loop takes successive items from a sequence. Often all we know is a starting value, a limit and a step. The built-in function `range` represents this progression without requiring a long list of numbers.

```python
for minutes in range(0, 60, 12):
    print("08:{:02d}".format(minutes))
```

The range starts at 0, advances by 12 and stops short of 60. The last departure shown is 08:48. To include the first departure in the next hour use `divmod(minutes, 60)` to split elapsed minutes into hours and minutes. With one argument, the start is 0 and the step is 1. This makes `range(5)` supply exactly the indices of a list of length five.

A negative step is equally useful. The range `range(5, 0, -1)` counts down from five to one. If the step points away from the limit the loop body never runs. A step of zero is invalid.

<a id="section-3"></a>

## 4.3. The while statement

For some sequences the number of terms is unknown at the start. Imagine repeatedly folding a sheet of paper 0.1 millimetres thick, doubling the thickness with each fold. How many folds would make a metre? Using micrometres keeps the arithmetic integral.

```python
thickness = 100
folds = 0
while thickness < 1000000:
    thickness *= 2
    folds += 1
print(folds, thickness)
```

The condition is examined before each pass, including the first. After 13 folds the thickness is 819200 micrometres, still too little. One more fold gives 1638400 micrometres. The condition becomes false and the program prints `14 1638400`. Here `folds += 1` increments a counter and `thickness *= 2` doubles the thickness.

<a id="section-4"></a>

## 4.4. Leaving a loop early

Upon reaching the platform, we may only be interested in the first departure still running. A `break` ends the loop as soon as we find it. A `continue` simply abandons the rest of the current iteration and moves on to the next item.

```python
arrival = 17
cancelled = [24, 36]
for minute in range(0, 60, 12):
    if minute in cancelled:
        continue
    if minute >= arrival:
        print("Wait", minute - arrival)
        break
else:
    print("No train this hour")
```

The departures at 24 and 36 minutes are cancelled. The next is at 48, a wait of 31 minutes. The `else` aligns with `for` and belongs to the loop. The message about having no train appears only if the sequence runs out without a `break`, as it would for an arrival at 49. Searching entries or looking for the smallest factor of a number often takes this form.

<a id="section-5"></a>

## 4.5. Combining conditions

Zero, an empty string, an empty list and `None` all count as false in a condition. The operators `and` and `or` work from left to right and stop as soon as the result is known. To select readings close to one second we can put both limits into a single comparison.

```python
readings = [1010, 945, 1020, 970]
total = count = 0
for ms in readings:
    if 950 <= ms <= 1050:
        total += ms
        count += 1
if count and total / count >= 1000:
    print("At least a second")
```

The three readings in the average add up to 3000 milliseconds. If no readings qualify, `count` is zero. As the left operand of `and` is already false, the division is never performed. Order matters here. Interchanging the two conditions would leave the logical formula unchanged but could cause division by zero.
