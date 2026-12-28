# 7. Compound statements

```text
suite      ::= simple_stmts | NEWLINE INDENT statement+ DEDENT
if_stmt    ::= "if" test ":" suite ("elif" test ":" suite)* ["else" ":" suite]
while_stmt ::= "while" test ":" suite ["else" ":" suite]
for_stmt   ::= "for" targets "in" iterable ":" suite ["else" ":" suite]
with_stmt  ::= "with" item ("," item)* ":" suite
item       ::= expression ["as" target]
```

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

## The with statement

The context expression is evaluated once. Its `__enter__` result is bound to the optional target. Once entry succeeds the interpreter calls `__exit__` on leaving the suite, including on a return or exception. An exception is suppressed if the exit method returns a true value.

[Table of contents](python.en.md)　[‹ Simple statements](python-06-statements.en.md)　[Function definitions and calls ›](python-08-functions.en.md)
