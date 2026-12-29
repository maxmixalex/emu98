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

## 9.3. Propagation

Handlers are tried in order. A matching class also catches its subclasses. An unhandled exception unwinds the current call. A bare `raise` in a handler re-raises the active exception. The `else` suite runs on normal completion of the protected suite. `finally` runs when control leaves the statement.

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

## 9.6. Reading an exception report

Start at the exception type on the last line. `TypeError` often indicates unsuitable operand types or a wrong argument count. `ValueError` signals an unacceptable value of a suitable type. Find the file and line that performed the operation. If its inputs came from a caller, follow the stack back to the argument’s origin.
