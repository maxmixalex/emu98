# 9. Errors and exceptions

Python reports two main kinds of errors. Syntax errors are detected while parsing source code. Exceptions arise during execution. A program can handle particular kinds of exception and let the rest propagate.

<a id="section-1"></a>

## 9.1. Syntax errors

Syntax errors are also known as parsing errors. The following `while` statement lacks a colon after its condition.

```text
while True print("Hello world")
```

The parser detects the error when it reaches `print`. Its diagnostic identifies the point at which parsing failed. The text that needs changing can occur earlier. An unclosed parenthesis on one line can cause the parser to read the next line as part of the same expression.

A syntax error in a file prevents the entire file from starting. A loop that prints a line on each iteration can be written as follows.

```python
n = 3
while n > 0:
    print("Hello world")
    n -= 1
```

<a id="section-2"></a>

## 9.2. Exceptions and their handlers

Even a syntactically correct statement or expression may cause an error at run time. Errors detected during execution are called exceptions. For example, `10 * (1 / 0)` raises `ZeroDivisionError`, `"2" + 2` raises `TypeError`, and `int("2.5")` raises `ValueError`.

An unhandled exception terminates the current program. The traceback gives the chain of calls leading to the exception, followed by the exception type and details. Inspect the failing statement in the innermost call, then follow the traceback to see how its arguments were supplied. See [Exception types](python-12-types-exceptions.en.md).

Programs can handle selected exceptions. The following loop reads input until the user supplies a valid integer. A `KeyboardInterrupt` requested with [[key:AC/ON]] can still interrupt the program.

```python
while True:
    try:
        x = int(input("Integer? "))
        break
    except ValueError:
        print("Invalid integer")
print(x)
```

The interpreter first executes the `try` clause. If no exception occurs, it skips the `except` clause. If an exception occurs, it skips the rest of the `try` clause and runs the handler whose type matches the exception. Here a failed conversion skips the `break` and the next iteration begins after the handler finishes.

<a id="section-3"></a>

## 9.3. Raising and propagating exceptions

Use `raise` to signal an exception explicitly. Its argument can be an exception instance or an exception class. This example uses `ValueError` for a time interval outside the domain of the function.

```python
def speed(distance, elapsed):
    if elapsed <= 0:
        raise ValueError("nonpositive time")
    return distance / elapsed

for seconds in [40, 0, 25]:
    try:
        value = speed(100, seconds)
    except ValueError as error:
        print(error)
    else:
        print(value)
```

A handler can also catch exceptions raised inside functions called from the `try` clause. The clause `as error` binds the exception instance to `error`. Without a matching handler the exception propagates to an enclosing `try` statement until it is handled or escapes the program.

The optional `else` follows all `except` clauses and runs only when the `try` suite finishes normally. Putting `print(value)` in `else` prevents an error during output from being mistaken for a rejected argument to `speed`.

Handlers in the same `try` statement are tried in order. At most one executes. Put derived exception types before their base classes. A bare `raise` in a handler re-raises the current exception.

<a id="section-4"></a>

## 9.4. Defining clean-up actions

The optional `finally` clause of a `try` statement defines clean-up actions. It runs on the way out of the statement whether or not an exception occurred.

```python
def divide(x, y):
    try:
        result = x / y
    except ZeroDivisionError:
        print("division by zero!")
    else:
        print("result is", result)
    finally:
        print("executing finally clause")

divide(2, 1)
divide(2, 0)
```

```text
result is 2.0
executing finally clause
division by zero!
executing finally clause
```

Calling `divide("2", "1")` would raise `TypeError`. The handler matches only `ZeroDivisionError`, so `TypeError` propagates to the caller after `finally` runs. A `return`, `break` or `continue` also executes any intervening `finally` clause before transferring control.
