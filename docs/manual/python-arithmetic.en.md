# 2. Numbers and strings

<a id="section-1"></a>

## 2.1. Measure a period

Suppose you time twelve cycles in milliseconds. Divide the elapsed time by the cycle count to find the average period. True division `/` retains the fractional part. Floor division `//` drops it for this positive value.

```python
elapsed = 12150
cycles = 12
print(elapsed / cycles)
print(elapsed // cycles, elapsed % cycles)
```

The results are `1012.5` and `1012 6`. The 6 is the difference between the total and `1012 * 12`. Divide the average by `1000` to express it in seconds.

For an integer difference the choice of division matters even at a resolution of two milliseconds. Consider the signed error relative to a target. Floor division chooses the next integer toward negative infinity. Conversion with `int` discards the fractional part toward zero.

```python
for error in [-3, -2, -1, 0, 1, 2, 3]:
    q, r = divmod(error, 2)
    print(error, q, r, int(error / 2))
```

For `-3` the four columns read `-3 -2 1 -1`. Both `-3` and `-4` belong to the bin beginning at `-4`. A bin of width 2 with index `q` covers values from `2*q` up to, but excluding, `2*q + 2`. The remainder is the offset into that bin.

<a id="section-2"></a>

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

A field width sets a minimum number of characters. With `"R{:02d}".format(3)` the leading zero aligns run numbers 1 to 99. Run 100 prints as `R100` and occupies an extra column. A decimal precision controls only the generated text. Keep the numeric result if it will be used in a later calculation.

<a id="section-3"></a>

## 2.3. Exercise

Three cycles take 3,025 milliseconds. Print the integer quotient and remainder in milliseconds, then the average period in seconds. How much precision do you lose by converting units after floor division?

```python
elapsed = 3025
cycles = 3
whole, left = divmod(elapsed, cycles)
seconds = elapsed / (1000 * cycles)
print(whole, left)
print("{:.6f} s".format(seconds))
print("{:.6f} s".format(whole / 1000))
```

The quotient is 1,008 with 1 millisecond left over across three cycles. The two lines round to `1.008333 s` and `1.008000 s`. The discarded part is one third of a millisecond per cycle. Multiplying `whole` by the cycle count recovers only 3,024 ms. Adding `left` restores the recorded total.
