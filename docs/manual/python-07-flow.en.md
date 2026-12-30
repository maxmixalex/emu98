# 8. Compound statements

A compound statement consists of clauses with equally indented headers. A suite after a colon is either a sequence of simple statements on that line or an indented block beginning on the next line. Only the block form permits nested compound statements.

```text
suite      ::= simple_stmts | NEWLINE INDENT statement+ DEDENT
if_stmt    ::= "if" test ":" suite ("elif" test ":" suite)* ["else" ":" suite]
while_stmt ::= "while" test ":" suite ["else" ":" suite]
for_stmt   ::= "for" targets "in" iterable ":" suite ["else" ":" suite]
with_stmt  ::= "with" item ("," item)* ":" suite
item       ::= expression ["as" target]
```

<a id="section-1"></a>

## 8.1. if, elif and else

Test in order starting with if. Only the first true branch runs. Use any number of elif clauses and an optional final else. Put pass in a block that has no work to do.

The test of an `elif` clause is reached only if every earlier test was false. This permits a later condition to rely on a check made in an earlier clause. Separate `if` statements instead perform separate tests, including after an earlier suite has changed the data.

```python
def first(values):
    if not values:
        return "empty"
    elif values[0] < 0:
        return "negative"
    else:
        return "nonnegative"

print(first([]), first([0]))
```

There is no subscription on the empty path. Reversing the first two checks would allow an empty sequence to reach `values[0]` and raise `IndexError`.

All semicolon-separated simple statements on the same line belong to the suite. In `if ready: read(); store()` both calls are conditional on `ready`. To call `store()` unconditionally, put it on a separate line aligned with `if`.

On a single logical line all simple statements following the colon belong to the selected suite. For example, `if ready: a = 1; b = 2` performs neither assignment when `ready` is false. To execute `b = 2` unconditionally, start a new line at the indentation of `if`. A nested conditional statement also requires a new line.

<a id="section-2"></a>

## 8.2. Iteration and early exits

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

The iterable expression is evaluated once when a `for` loop begins. Each successful read assigns an item to the target before entering the suite. Reassigning the loop variable inside the suite leaves the iterator's position unchanged. A `while` loop instead evaluates its condition before each pass. A `continue` goes back to that test, so any update needed to make progress must occur before the jump.

**Loop targets**　`for` evaluates the expression after `in` once, obtains an iterator and assigns each item to the target using the [unpacking rules](python-06-statements.en.md#section-9). Rebinding the target inside the suite does not advance the iterator.

```python
rows = [(1, 1010), (2, 945)]
used = []
for number, ms in rows:
    used.append(number)
    number = -1
print(used, number)  # [1, 2] -1
```

The second iteration binds `number` to 2. Exhaustion performs no further assignment to the target, so the final value remains −1 from the last execution of the suite.

**Conditional loops**　`while` evaluates the condition before entering the suite. Changes to the values on which the condition depends do not interrupt the current iteration. Execution continues to the end of the suite or a control transfer. `continue` goes directly to the test. `break` ends the loop and skips `else`.

<a id="section-3"></a>

## 8.3. The else clause of a loop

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

This test assumes `n >= 2`. For `n == 2` the iteration range is empty and `else` runs immediately. For `n == 9` the first successful divisor is 3 and the loop exits before reaching `else`. A `continue` alone does not prevent the clause from executing. Returning from the enclosing function or propagating an exception bypasses it.

Each `else` in a nest belongs only to the loop with which it is aligned. On finding a match, the inner `break` skips its own `else` and execution reaches the outer `break`. On exhausting a row, the inner `else` uses `continue` to move to the next row.

```python
rows = [[3, 5], [], [7, 8]]
for i in range(len(rows)):
    for j in range(len(rows[i])):
        if rows[i][j] % 2 == 0:
            break
    else:
        continue
    print(i, j)  # 2 1
    break
else:
    print("No even value")
```

An empty row also counts as normal exhaustion. Only exhausting all rows, or starting with an empty `rows`, reaches the message in the outer `else`. In a search function, `return i, j` on a match can leave both loops directly.

<a id="section-4"></a>

## 8.4. The with statement

The context expression is evaluated once. Its `__enter__` result is bound to the optional target. Once entry succeeds the interpreter calls `__exit__` on leaving the suite, including on a return or exception. An exception is suppressed if the exit method returns a true value.

On an ordinary exit the three arguments after `self` in `__exit__` are all `None`. On an exceptional exit they describe the exception. Returning a false value leaves the exception pending. An exception raised by `__enter__` occurs before the protected suite begins, so that manager's exit method does not run.

```python
class Mark:
    def __enter__(self):
        print("begin")
        return 4

    def __exit__(self, kind, value, trace):
        print("end", kind is None)
        return False

with Mark() as n:
    print(n * n)
```

The output is `begin`, `16` and `end True` on successive lines. The target `n` receives 4, the return value of `__enter__`. Multiple managers enter from left to right and leave in the opposite order.

A multiple-item `with` behaves like nested uses of the managers. If entry to the second manager fails, the first has already entered and must still exit. The next example records the order.

```python
events = []
class Stage:
    def __init__(self, n):
        self.n = n
    def __enter__(self):
        events.append(self.n)
        if self.n == 2:
            raise ValueError
    def __exit__(self, kind, value, trace):
        events.append(-self.n)
        return False

try:
    with Stage(1), Stage(2):
        events.append(0)
except ValueError:
    print(events)  # [1, 2, -1]
```

There is no zero in the result because the suite never ran. There is no −2 because the second entry failed. The first exit method returns a false value, propagating the exception to the outer `except`.

<a id="section-5"></a>

## 8.5. Class definitions

```text
classdef ::= "class" identifier ["(" [bases] ")"] ":" suite
```

A class body executes in a new local namespace. When it finishes, the bindings populate a class object and the class name is bound to that object. Instances find shared methods through their class.

The base class expressions are evaluated before the class body runs. Assignments in the body create class attributes and `def` binds functions. Looking up an instance method binds the instance to the function. A saved bound method still refers to that instance after the original variable changes.

```python
class Meter:
    def __init__(self, x):
        self.x = x
    def read(self):
        return self.x

m = Meter(7)
f = m.read
m.x = 9
m = Meter(2)
print(f(), m.read())  # 9 2
```

Retrieving the method did not copy the instance. Nor did `m = Meter(2)` replace the instance held by `f`. Calling the method reads the updated attribute on the original instance.

<a id="section-6"></a>

## 8.6. Classes and instances

`class Name(Base):` optionally names a base class. An instance method receives the instance as its first argument, conventionally self. The initializer `__init__` sets attributes on a new instance.

```python
class Point:
    def __init__(self, x):
        self.x = x

print(Point(3).x)  # 3
```

**See also** [Function definitions](python-08-functions.en.md) and [The try statement](python-09-errors.en.md).

A class attribute can supply a default until an instance defines an attribute of the same name. A shared mutable attribute instead exposes the same object to every instance that retrieves it. To give each instance an independent history, create `self.history = []` inside `__init__`. Defining `history = []` in the class body creates just one list when the class is defined.

An inherited method receives the instance through which it was looked up. Even in a method defined in the base class, `self.read()` selects the implementation using the actual type of the instance. A base class can thus prescribe a sequence of calculations while a derived class supplies the individual readings.

```python
class Gauge:
    def doubled(self):
        return 2 * self.read()

class Fixed(Gauge):
    def read(self):
        return 7

g = Fixed()
print(g.doubled())  # 14
```

There is no definition of `read` in `Gauge`. The class body establishes `doubled`, and attribute lookup happens only when that method is called. A direct call to `Gauge().doubled()` raises `AttributeError` while evaluating `self.read`.
