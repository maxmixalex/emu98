# Branches and loops

## if, elif and else

Test in order starting with if. Only the first true branch runs. Use any number of elif clauses and an optional final else. Put pass in a block that has no work to do.

## Iteration and early exits

| Form | Rule |
| --- | --- |
| `for x in seq:` | Consume successive items of an iterable |
| `range(stop)` | Start at 0 and stop before the bound |
| `range(start, stop, step)` | Exclude stop. Step defaults to 1 and may be negative but never zero. |
| `while test:` | Test before each iteration, exit on false |
| `break` or `continue` | Leave the inner loop or skip to the next iteration |

```python
total = 0
for i in range(1, 11):
    if i % 2 == 0:
        continue
    total += i
print(total)  # 25
```

A loop's else clause runs on normal completion. Breaking out skips the clause.

## List comprehensions

`[expr for x in seq if test]` computes expr for each matching x. The filter is optional. This example yields 1, 9 and 25. Process one item at a time in a loop to save memory.

```python
print([i*i for i in range(6) if i % 2])
```

[Contents](python.en.md)　[‹ Sequences and mappings](python-04-collections.en.md)　[Functions and calls ›](python-06-functions.en.md)
