# 8.8. Exceptions

```text
raise_stmt ::= "raise" [expression ["from" expression]]
try_stmt   ::= "try" ":" suite (handler+ ["else" ":" suite] ["finally" ":" suite]
             | "finally" ":" suite)
handler    ::= "except" [expression ["as" name]] ":" suite
```

<a id="section-1"></a>

## 8.8.1. Raising exceptions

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

The three output lines are `4`, `0` and `No data`. In the third call, `raise` ends the function before it calculates the maximum. The outer [`print`](python-11-builtins.en.md#api-print) call never starts.

An exception handler can translate a low-level failure into an exception meaningful to the caller. Outer handlers match the new type. `raise ... from ...` allows an explicit source exception. Here a missing field becomes a [`ValueError`](python-12-types-exceptions.en.md#api-ValueError) identifying the field.

```python
def period(record):
    try:
        return record["ms"]
    except KeyError as err:
        raise ValueError("missing ms") from err

try:
    period({})
except ValueError as err:
    print(err.args[0])  # missing ms
```

The arguments to the new exception supply the message. To log a failure while retaining the original exception type, use a bare `raise` as in [Exception propagation](python-09-errors.en.md#section-3).

The form `raise ... from ...` can translate one exception to another. The new exception’s `args` contains its constructor arguments. Exceptions on the calculator do not expose `__cause__` or `__context__`. A field name needed by the caller can be passed to the new exception. A bare `raise` with no active exception raises [`RuntimeError`](python-12-types-exceptions.en.md#api-RuntimeError).

<a id="section-2"></a>

## 8.8.2. try statement

A `try` statement requires at least one `except` clause or a `finally` clause. The optional `else` follows all handlers and requires at least one handler. An exception in the protected suite skips its remaining statements. Execution enters the first matching handler, if any.

```python
try:
    n = int(input("n? "))
    print(10 / n)
except ValueError:
    print("Integer required")
except ZeroDivisionError:
    print("Zero")
```

Entering `2` displays the quotient. With `0`, conversion succeeds but division raises [`ZeroDivisionError`](python-12-types-exceptions.en.md#api-ZeroDivisionError). With `2.5`, [`int`](python-11-builtins.en.md#api-int) cannot interpret the string as an integer. The first handler runs before any division takes place.

Control normally resumes after the entire `try` statement. To retry, put the prompt and conversion inside a loop. Protect only the conversion so that a [`ValueError`](python-12-types-exceptions.en.md#api-ValueError) in later calculations will not be reported as bad input.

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

<a id="section-3"></a>

## 8.8.3. Propagation

If no handler matches in the current call, the exception leaves the function and appears at the call site. A partially evaluated expression produces no result. Operations already completed, such as printing a line or appending an item to a list, retain their effects.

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

<a id="section-4"></a>

## 8.8.4. Selecting a handler

If the `try` suite raises an exception, the interpreter examines the `except` clauses in order until one matches the exception class or a base class. An `except` clause without an expression must come last and matches any exception.

The optional `else` suite runs if control leaves the `try` suite normally, without raising an exception or executing [`return`](python-06-statements.en.md#section-6), [`continue`](python-06-statements.en.md#section-7) or `break`. Exceptions raised in `else` or in a handler are not caught by the handlers of the same `try` statement.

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

To handle several exceptions alike, supply a tuple of classes, as in `except (ValueError, IndexError):`. To inspect the exception object, use `except ValueError as err:` and refer to `err` in the handler. A bare `except:` must come last and may also intercept a user's [`KeyboardInterrupt`](python-12-types-exceptions.en.md#api-KeyboardInterrupt).

| Where the exception occurs | Where the search continues |
| --- | --- |
| In the `try` suite | Start with its first `except` clause. |
| In a selected handler | Look outside the statement, skipping sibling handlers. |
| In `else` | Look outside. The adjacent handlers protect only the `try` suite. |
| In `finally` | Propagate the new exception outwards. A pending return value is lost. |

When `try`, `except`, `else` and `finally` occur together, the handlers protect only the suite directly governed by `try`. This table assumes that handlers and cleanup finish normally.

| Exit from the protected suite | `except` | `else` | After `finally` |
| --- | --- | --- | --- |
| Reaches end | Skipped | Runs | Continue with the following statement |
| Raises a matching exception | First match runs | Skipped | Continue with the following statement |
| Raises another exception | Skipped | Skipped | Propagate the exception |
| `return` | Skipped | Skipped | Return the saved value |
| `break` or `continue` | Skipped | Skipped | Finish transferring control in the loop |

A name bound by `except ... as err` belongs to the current handling of the exception. At normal completion of the handler the interpreter deletes the binding. If subsequent statements need the data, assign `err.args` to another name inside the handler. If the handler never runs, that assignment never establishes the name.

<a id="section-5"></a>

## 8.8.5. Cleanup and control flow

A `finally` clause specifies cleanup code. An unhandled exception from `try`, `except` or `else` is saved temporarily. Normal completion of `finally` re-raises the saved exception. If `finally` raises a new exception, that exception propagates.

A [`return`](python-06-statements.en.md#section-6) in `try` evaluates its expression, executes `finally` and then passes the saved value to the caller. An exception during cleanup prevents the original return.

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

If the saved result refers to a mutable object, the caller sees changes that cleanup made to it. Rebinding the local name in `finally` leaves the saved reference unchanged. Compare these two operations in one function.

```python
def finish():
    data = [1]
    try:
        return data
    finally:
        data.append(2)
        data = [3]

print(finish())  # [1, 2]
```

The reference saved by `return` points to the list created at entry. Appending changes that list. The new list containing 3 is bound only to the local name and never returned.

<a id="section-6"></a>

## 8.8.6. Reading an exception report

Start at the exception type on the last line. [`TypeError`](python-12-types-exceptions.en.md#api-TypeError) often indicates unsuitable operand types or a wrong argument count. [`ValueError`](python-12-types-exceptions.en.md#api-ValueError) signals an unacceptable value of a suitable type. Find the file and line that performed the operation. If its inputs came from a caller, follow the stack back to the argument’s origin.

| Expression | Exception | Diagnosis |
| --- | --- | --- |
| `next(iter([]), 0)` | `TypeError` | Only one argument is accepted. Supply a default in a `StopIteration` handler. |
| `next(iter([]))` | `StopIteration` | The call is valid. There are no items left. |
| `"abc"[::-1]` | `NotImplementedError` | Use `"".join(list("abc")[::-1])` to perform the reverse slice on a list. |
| `int("2.5")` | `ValueError` | Inspect the original input. Use `float` only if fractional values are allowed. |
