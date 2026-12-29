# 3. Conditions, loops and input validation

<a id="section-1"></a>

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

At the beginning of each iteration, `count` and `total` describe exactly the accepted part of the prefix already visited. The rejected reading leaves both variables alone. Moving only the count update out of the inner block would divide the correct sum by four.

| After reading | Comparison | Count | Total (ms) |
| --- | --- | --- | --- |
| 1010 | `True` | 1 | 1010 |
| 945 | `False` | 1 | 1010 |
| 1020 | `True` | 2 | 2030 |
| 970 | `True` | 3 | 3000 |

<a id="section-2"></a>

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

Supply `970`, `x` and `1100`, pressing [[key:EXE]] after each entry. At the fourth prompt press [[key:EXE]] without entering a character. Each iteration rebinds `text`. Only a successful conversion updates `value`.

| Input | Path through the program | Output |
| --- | --- | --- |
| `970` | Conversion succeeds and the value is in range | `OK` |
| `x` | Conversion fails and the handler executes `continue` | `Use digits` |
| `1100` | Conversion succeeds but the value exceeds the upper bound | `Check` |
| Empty line | `break` runs before conversion | End of input |

Changing `continue` under `except` to `pass` would produce an extra `OK` on the second iteration. `int("x")` raises an exception before the assignment takes place, leaving 970 in `value`. Entering `x` first makes this mistake easier to detect because no previous reading exists.

<a id="section-3"></a>

## 3.3. Exercise

Combine the programs. Count malformed and out-of-range entries separately. After `970`, `x`, `1100` and `1030`, stop input. Expect a mean of 1,000, one malformed entry and one out-of-range entry.

```python
total = count = invalid = outside = 0
while True:
    text = input("ms? ")
    if text == "":
        break
    try:
        value = int(text)
    except ValueError:
        invalid += 1
        continue
    if not 950 <= value <= 1050:
        outside += 1
        continue
    total += value
    count += 1
if count:
    print(total / count)
else:
    print("No readings")
print(invalid, outside)
```

Each nonempty input increments exactly one counter. An empty line increments none. Enter `949`, `950`, `1050` and `1051` to exercise both endpoints and their immediate neighbors. The mean remains 1,000, but the counters now show `0 2`. With only `x` and an empty line, expect `No readings` and `1 0`.

A space and an empty line are distinct strings. To accept an all-space line as the terminator, call `strip()` on the string immediately after reading it. Test for the empty string before conversion so that the integer zero can still be classified as an out-of-range reading.
