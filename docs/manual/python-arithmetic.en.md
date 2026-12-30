# 3. Numbers, strings and lists

The interactive interpreter is a convenient desk calculator. Its notation differs slightly from algebra. Write `*` for every multiplication, including the ones often left implicit on paper, and `**` for a power. Parentheses can change the order of evaluation or simply make the parts of a long expression easier to see.

<a id="section-1"></a>

## 3.1. Integers and floating-point numbers

```text
>>> 8 + 3 * 4
20
>>> (8 + 3) * 4
44
>>> -3 ** 2
-9
>>> (-3) ** 2
9
>>> 2 ** 3 ** 2
512
```

Multiplication takes precedence over addition. Exponentiation binds more tightly than a minus sign on its left. The last expression groups from the right, giving `2 ** 9`. Adding, subtracting and multiplying integers gives another integer. A decimal point, as in `2.0`, introduces a floating-point number. Dividing two integers with `/` also gives a floating-point result even when they divide evenly.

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

**Keeping track of units**　Both expressions below produce a period in seconds. The first calculates a period in milliseconds first. The second converts the total elapsed time to seconds first. Try each at the shell prompt.

```text
>>> 12150 / 12 / 1000
1.0125
>>> 12150 / (12 * 1000)
1.0125
>>> 12150 // 12 / 1000
1.012
```

The floor division in the third expression discards half a millisecond per period. Scale the result back to total milliseconds to find the total loss. `12150 - (12150 // 12) * 12` gives 6, the same remainder as in the first calculation.

True division produces a floating-point result. Some decimal fractions have no exact finite binary representation. For example, `0.1 + 0.2 == 0.3` gives `False` on the fx-9860GIII with OS 3.50. When measurements are in whole milliseconds, keep integer milliseconds through filtering and accumulation and convert to seconds for display.

<a id="section-2"></a>

## 3.2. Representing data as text

Single and double quotes both delimit strings. The choice often depends on what is inside. The apostrophe in `"It's late"` is an ordinary character. With single quotes the same text is written `'It\'s late'`. A backslash can also introduce a newline, written `\n`.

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

Consider the fields of a combined label. The `0` before the colon selects the first argument. After the colon, `02d` requests at least two decimal digits with zero padding. The second argument gives the duration to one decimal place.

```text
>>> label = "R{0:02d} {1:.1f}ms".format(3, 1012.5)
>>> label
'R03 1012.5ms'
>>> label[:3]
'R03'
>>> label[-2:]
'ms'
```

`label[:3]` stops just before position 3. `label[-2:]` starts two characters from the end. For identifiers of varying length split at the first space with `label.split(" ", 1)` to avoid assuming a fixed width.

<a id="section-3"></a>

## 3.3. Sequences you can change

Put a few readings inside square brackets to make a list. Strings and lists share many operations, such as taking a length, indexing, slicing and concatenating with `+`. Both number their elements from zero. Negative indices count from the right, with `-1` denoting the last element.

```text
>>> levels = [12, 17, 31, 24]
>>> levels[1:3]
[17, 31]
>>> levels[:2] + levels[2:]
[12, 17, 31, 24]
>>> levels[2] = 21
>>> levels
[12, 17, 21, 24]
```

The slice `[1:3]` includes indices 1 and 2 and stops just before 3. This lets us split a sequence anywhere and join the parts again without losing or duplicating elements. Correcting a mistyped reading takes a single assignment to a list position. Strings do not permit this assignment. To change the last character of `"R03"`, for instance, use `"R03"[:2] + "4"` to build a new string.

<a id="section-4"></a>

## 3.4. Two names for one list

```python
a = [12, 17, 21]
b = a
c = a[:]
b.append(24)
print(a)
print(c)
```

The names `a` and `b` refer to the same list. After `b.append(24)` the change is visible when printing `a`. Omitting both slice bounds in `a[:]` produces a new list containing all the original elements. That leaves `c` with only three items. For lists containing other lists see [containers and references](python-03-collections.en.md#section-3).
