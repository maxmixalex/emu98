# 3. Conditions, loops and input validation

[CASIO Python](python.en.md) » [The Python tutorial](python-tutorial.en.md) » 3. Conditions, loops and input validation  |  [Previous](python-arithmetic.en.md)  |  [Next](python-data.en.md)

## 3.1. Filter readings

Accept readings from 950 through 1,050 milliseconds, including both endpoints. The `for` loop visits the values in order. The `if` statement determines whether to update the accumulators.

```python
total = 0
count = 0
for value in [1010, 945, 1020, 970]:
    if 950 <= value <= 1050:
        total += value
        count += 1
if count:
    print(total / count)
else:
    print("No readings")
```

Only 945 fails the test. The average is 1,000. The final `if` aligns with `for`, so it runs after the loop. If all readings fail, `count` is zero and the `else` branch avoids division by zero.

## 3.2. Validate input

Protect the conversion with `try`. The anticipated failure is malformed input, so catch only `ValueError`. An empty line ends the loop before conversion.

```python
while True:
    text = input("ms? ")
    if text == "":
        break
    try:
        value = int(text)
    except ValueError:
        print("Use digits")
        continue
    if 950 <= value <= 1050:
        print("OK")
    else:
        print("Check")
```

The `continue` statement starts a new iteration. Without it, a failed conversion might leave the subsequent comparison using the previous reading. If no conversion has succeeded, `value` is unbound.

## 3.3. Exercise

Combine the programs. Count malformed and out-of-range entries separately. After `970`, `x`, `1100` and `1030`, stop input. Expect a mean of 1,000, one malformed entry and one out-of-range entry.
