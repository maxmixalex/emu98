# 9. Exceptions

[CASIO Python](python.en.md) » [Language reference](python-language.en.md) » 9. Exceptions  |  [Previous](python-08-functions.en.md)  |  [Next](python-10-modules.en.md)

```text
raise_stmt ::= "raise" [expression]
try_stmt   ::= "try" ":" suite (handler+ ["else" ":" suite] ["finally" ":" suite]
             | "finally" ":" suite)
handler    ::= "except" [expression ["as" name]] ":" suite
```

## 9.1. Raising exceptions

`raise` takes an exception instance or exception class. Omitting the expression re-raises the exception being handled. A syntax error prevents compilation of a block before any of its handlers can execute.

An exception can report that a function has no result for the given input. The span of a sample is its greatest value minus its least. A single reading has span zero. An empty sample has no span. Returning zero in both cases would hide that distinction.

```python
def span(values):
    if not values:
        raise ValueError("empty sample")
    return max(values) - min(values)

for sample in ([9, 5, 8], [4], []):
    try:
        print(span(sample))
    except ValueError:
        print("No data")
```

The three output lines are `4`, `0` and `No data`. In the third call, `raise` ends the function before it calculates the maximum. The outer `print` call never starts.

## 9.2. try statement

Put fallible operations in try. The first matching except handles an error. The optional else runs on success. finally runs when leaving the protected block. Use `raise ValueError("range")` to signal an error explicitly.

```python
try:
    n = int(input("n? "))
    print(10 / n)
except ValueError:
    print("Integer required")
except ZeroDivisionError:
    print("Zero")
```

Entering `2` displays the quotient. With `0`, conversion succeeds but division raises `ZeroDivisionError`. With `2.5`, `int` cannot interpret the string as an integer. The first handler runs before any division takes place.

Control normally resumes after the entire `try` statement. To retry, put the prompt and conversion inside a loop. Protect only the conversion so that a `ValueError` in later calculations will not be reported as bad input.

```python
while True:
    text = input("n? ")
    try:
        n = int(text)
    except ValueError:
        print("Try again")
        continue
    break
print(n * n)
```

Enter `?` and then `6`. The first attempt prints `Try again` and repeats the prompt. The second leaves the loop and prints `36`.

## 9.3. Propagation

Handlers are tried in order. A matching class also catches its subclasses. An unhandled exception unwinds the current call. A bare `raise` in a handler re-raises the active exception. The `else` suite runs on normal completion of the protected suite. `finally` runs when control leaves the statement.

A function that knows which input failed can report it and let its caller decide whether to continue. The bare `raise` below preserves the exception type for the outer handler.

```python
def reading(text):
    try:
        return int(text)
    except ValueError:
        print("Bad:", text)
        raise

total = 0
for text in ("3", "?", "8"):
    try:
        total += reading(text)
    except ValueError:
        continue
print(total)
```

The output is `Bad: ?` followed by `11`. In the second iteration the call on the right fails, so `total` stays at 3. Moving the outer `try` around the entire loop would terminate iteration on the error and skip the final `8`.

## 9.4. Selecting a handler

The interpreter tests `except` clauses in order. The first matching the exception class or one of its bases handles the exception. An exception raised in a handler is considered by enclosing handlers. `else` runs only on normal completion of the protected suite.

```python
def read_number(text):
    try:
        x = int(text)
    except ValueError:
        return None
    else:
        return x * x

print(read_number("7"), read_number("?"))  # 49 None
```

**See also** [Built-in exceptions](python-12-types-exceptions.en.md) for the conditions that raise each exception.

To handle several exceptions alike, supply a tuple of classes, as in `except (ValueError, IndexError):`. To inspect the exception object, use `except ValueError as err:` and refer to `err` in the handler. A bare `except:` must come last and may also intercept a user's `KeyboardInterrupt`.

| Where the exception occurs | Where the search continues |
| --- | --- |
| In the `try` suite | Start with its first `except` clause. |
| In a selected handler | Look outside the statement, skipping sibling handlers. |
| In `else` | Look outside. The adjacent handlers protect only the `try` suite. |
| In `finally` | Propagate the new exception outwards. A pending return value is lost. |

## 9.5. Cleanup and control flow

A `return` inside `try` evaluates its expression, runs `finally` and then hands the saved result to the caller. A new exception raised in the cleanup clause prevents that return.

```python
def result(log):
    try:
        log.append("work")
        return len(log)
    finally:
        log.append("end")

events = []
print(result(events))  # 1
print(events)          # ['work', 'end']
```

A `finally` clause can also restore a temporary change to an object. The function below adds one value for a calculation and restores the list afterwards, even if `int(text)` raises an exception.

```python
def trial(values, text):
    values.append(0)
    try:
        values[-1] = int(text)
        return sum(values)
    finally:
        values.pop()

a = [3, 5]
print(trial(a, "2"))  # 10
try:
    trial(a, "?")
except ValueError:
    print(a)          # [3, 5]
```

Placing `append` before `try` ensures that removal is attempted only after a successful insertion. Avoid `return` in a cleanup clause. It overrides an earlier return and can suppress a pending exception.

## 9.6. Reading an exception report

Start at the exception type on the last line. `TypeError` often indicates unsuitable operand types or a wrong argument count. `ValueError` signals an unacceptable value of a suitable type. Find the file and line that performed the operation. If its inputs came from a caller, follow the stack back to the argument’s origin.

When porting a desktop script, distinguish a missing interface from an unsupported argument form or operation. These examples apply to the models and OS versions listed under [Versions and compatibility](python-versions.en.md).

| Expression | Exception | Diagnosis |
| --- | --- | --- |
| `next(iter([]), 0)` | `TypeError` | Only one argument is accepted. Supply a default in a `StopIteration` handler. |
| `next(iter([]))` | `StopIteration` | The call is valid. There are no items left. |
| `"abc"[::-1]` | `NotImplementedError` | Use `"".join(list("abc")[::-1])` to perform the reverse slice on a list. |
| `int("2.5")` | `ValueError` | Inspect the original input. Use `float` only if fractional values are allowed. |
