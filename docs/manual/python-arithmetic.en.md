# 2. Numbers and strings

[CASIO Python](python.en.md) » [The Python tutorial](python-tutorial.en.md) » 2. Numbers and strings  |  [Previous](python-intro.en.md)  |  [Next](python-decisions.en.md)

## 2.1. Measure a period

Suppose you time twelve cycles in milliseconds. Divide the elapsed time by the cycle count to find the average period. True division `/` retains the fractional part. Floor division `//` drops it for this positive value.

```python
elapsed = 12150
cycles = 12
print(elapsed / cycles)
print(elapsed // cycles, elapsed % cycles)
```

The results are `1012.5` and `1012 6`. The 6 is the difference between the total and `1012 * 12`. Divide the average by `1000` to express it in seconds.

## 2.2. Construct a label

Digits in quotes are characters. The `+` operator joins two strings. It cannot concatenate a string and an integer. Convert the number to text or use a format field.

```python
run = 3
label = "run" + str(run)
print(label)
print("{}: {} ms".format(label, 1012.5))
print(label[0], label[1:], len(label))
```

The last line prints `r un3 4`. Index 0 selects the first character. The slice `[1:]` returns a new string from index 1 to the end. The original `label` is unchanged.

## 2.3. Exercise

Three cycles take 3,025 milliseconds. Print the integer quotient and remainder in milliseconds, then the average period in seconds. How much precision do you lose by converting units after floor division?
