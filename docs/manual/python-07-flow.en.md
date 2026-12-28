# 7. Compound statements

[CASIO Python](python.en.md) » 7. Compound statements　|　[previous](python-06-statements.en.md)　|　[next](python-08-functions.en.md)

A compound statement consists of clauses with equally indented headers. A suite after a colon is either a sequence of simple statements on that line or an indented block beginning on the next line. Only the block form permits nested compound statements.

```text
suite      ::= simple_stmts | NEWLINE INDENT statement+ DEDENT
if_stmt    ::= "if" test ":" suite ("elif" test ":" suite)* ["else" ":" suite]
while_stmt ::= "while" test ":" suite ["else" ":" suite]
for_stmt   ::= "for" targets "in" iterable ":" suite ["else" ":" suite]
with_stmt  ::= "with" item ("," item)* ":" suite
item       ::= expression ["as" target]
```

## 7.1. if, elif and else

Test in order starting with if. Only the first true branch runs. Use any number of elif clauses and an optional final else. Put pass in a block that has no work to do.

## 7.2. Iteration and early exits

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

## 7.3. The else clause of a loop

`else` runs when a `while` condition becomes false or a `for` iterator is exhausted, even if the body never ran. Leaving through `break` skips the clause.

```python
n = 17
for d in range(2, n):
    if n % d == 0:
        print(d)
        break
else:
    print("prime")
```

## 7.4. The with statement

The context expression is evaluated once. Its `__enter__` result is bound to the optional target. Once entry succeeds the interpreter calls `__exit__` on leaving the suite, including on a return or exception. An exception is suppressed if the exit method returns a true value.

## 7.5. Class definitions

```text
classdef ::= "class" identifier ["(" [bases] ")"] ":" suite
```

A class body executes in a new local namespace. When it finishes, the bindings populate a class object and the class name is bound to that object. Instances find shared methods through their class.

## 4.6. Classes and instances

`class Name(Base):` optionally names a base class. An instance method receives the instance as its first argument, conventionally self. The initializer `__init__` sets attributes on a new instance.

```python
class Point:
    def __init__(self, x):
        self.x = x

print(Point(3).x)  # 3
```

**See also** [Function definitions](python-08-functions.en.md) and [The try statement](python-09-errors.en.md).

[CASIO Python](python.en.md) » 7. Compound statements　|　[previous](python-06-statements.en.md)　|　[next](python-08-functions.en.md)
