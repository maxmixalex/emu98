# 4. Control flow

Use `if` to select a group of statements, `for` to traverse an iterable and `while` to repeat a group while a condition holds. The header of each clause ends in a colon. A suite beginning on the next line must be indented.

<a id="section-1"></a>

## 4.1. The if statement

This program selects a branch according to the integer entered. Python evaluates the conditions in order. After the first true condition it executes the corresponding suite and skips the remaining tests.

```python
x = int(input("Integer: "))
if x < 0:
    x = 0
    print("Negative changed to zero")
elif x == 0:
    print("Zero")
elif x == 1:
    print("Single")
else:
    print("More")
```

There can be zero or more `elif` clauses and an optional `else`. The keyword `elif` abbreviates “else if” and avoids excessive nesting. For a negative input the first branch changes `x` to zero. Replacing the following `elif` with a separate `if` would test that new value and print `Zero` as well.

<a id="section-2"></a>

## 4.2. The for statement and range

The `for` statement visits the items of a sequence, such as a string or a list, in the order in which they occur.

```python
words = ["cat", "window", "defenestrate"]
for w in words:
    print(w, len(w))
```

```text
cat 3
window 6
defenestrate 12
```

The built-in `range()` function generates arithmetic progressions. The stop value is excluded. The ten values in `range(10)` are precisely the nonnegative indices of a sequence of length ten. The start defaults to zero and the step to one. The step can also be negative.

```pycon
>>> list(range(5, 10))
[5, 6, 7, 8, 9]
>>> list(range(0, 10, 3))
[0, 3, 6, 9]
>>> list(range(-10, -100, -30))
[-10, -40, -70]
```

A `range` yields values as they are requested during iteration, without allocating a list of all of them. The examples use `list` to display the values. Both `for` and `sum` can work with the range directly.

```pycon
>>> sum(range(4))
6
```

To traverse a sequence by index, combine `range()` with `len()`. If items need to be removed during iteration, it is usually simpler to iterate over a copy or create a [new list](python-data.en.md#section-2).

```python
words = ["cat", "window", "defenestrate"]
for i in range(len(words)):
    print(i, words[i])
```

<a id="section-3"></a>

## 4.3. The while statement

A `while` loop tests its condition before each execution of the body. A condition that is false on the first test skips the body entirely. Zero, empty strings and empty lists are false. Nonzero numbers and nonempty sequences are true.

In Euclid's algorithm the divisor itself serves as the loop condition. For a positive `b`, the remainder `a % b` lies between 0 and `b - 1`, so successive remainders decrease until one is zero.

```python
a, b = 252, 105
while b:
    a, b = b, a % b
print(a)
```

Each iteration preserves the greatest common divisor of the pair. On exit `b` is zero and `a` is their greatest common divisor, `21`.

<a id="section-4"></a>

## 4.4. break, continue and else on loops

The `break` statement exits the innermost `for` or `while` loop. The `continue` statement skips the rest of the body and starts the next iteration. The `else` clause runs on normal completion, when a `for` loop exhausts its iterable or a `while` condition becomes false. Exiting by `break` skips the `else` clause.

```python
for n in range(2, 10):
    for x in range(2, n):
        if n % x == 0:
            print(n, "equals", x, "*", n // x)
            break
    else:
        print(n, "is a prime number")
```

```text
2 is a prime number
3 is a prime number
4 equals 2 * 2
5 is a prime number
6 equals 2 * 3
7 is a prime number
8 equals 2 * 4
9 equals 3 * 3
```

The `else` is aligned with the inner `for`. Finding a divisor terminates the search with `break`. The program reports `n` as prime only if the loop exhausts its candidates. For `n` equal to 2, `range(2, 2)` is empty and execution proceeds directly to `else`.

This loop skips missing records. The effect of `continue` is limited to the current iteration.

```python
values = [1010, None, 945, 1020, 970]
total = count = 0
for ms in values:
    if ms is None:
        continue
    total += ms
    count += 1
if count:
    print(total / count)
```

<a id="section-5"></a>

## 4.5. Conditions and short-circuit evaluation

Comparisons can be chained. The expression `950 <= ms < 1050` tests whether `ms` is at least 950 and less than 1050. It evaluates the middle expression once. Combine conditions with `and` and `or` and negate them with `not`. All three bind less tightly than comparisons, with `not` binding most tightly and `or` least tightly among them.

The Boolean operators `and` and `or` short-circuit. They evaluate operands from left to right and stop as soon as the result is known. The value returned is that of the last operand evaluated.

```pycon
>>> ms = None
>>> ms is not None and 950 <= ms < 1050
False
>>> label = ""
>>> label or "untitled"
'untitled'
```

The first test stops at `ms is not None`, avoiding a comparison between `None` and an integer. The second expression supplies a default title when `label` is empty.
