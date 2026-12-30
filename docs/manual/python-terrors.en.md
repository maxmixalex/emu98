# 9. Errors and Exceptions

Until now we have not looked closely at error messages. If you have tried the examples you have probably already seen some. There are at least two distinguishable types of errors, syntax errors and exceptions.

<a id="section-1"></a>

## 9.1. Syntax Errors

Syntax errors, also known as parsing errors, are perhaps the most common complaint while you are learning Python.

```pycon
>>> while True print('Hello world')
SyntaxError: invalid syntax
```

The place where the parser detects an error is not always the place that needs correction. In this example the error is detected at [`print`](python-11-builtins.en.md#api-print) because a colon is missing just before it.

Even if a statement or expression is syntactically correct it may cause an error when executed. Errors detected during execution are called exceptions. We will soon see how to handle them. Most exceptions go unhandled, resulting in messages like these.

```pycon
>>> 10 * (1/0)
ZeroDivisionError
>>> 4 + spam*3
NameError
>>> '2' + 2
TypeError
```

Only exception types are shown here. The last line of an error message indicates the type of exception. The rest of the line provides details about the cause.

<a id="section-2"></a>

## 9.2. Handling Exceptions

A program can handle selected exceptions. This example asks for input until the user enters a valid integer. You can interrupt it with [[key:AC/ON]], which raises [`KeyboardInterrupt`](python-12-types-exceptions.en.md#api-KeyboardInterrupt).

```python
while True:
    try:
        x = int(input("Please enter a number: "))
        break
    except ValueError:
        print("Oops!  That was no valid number.  Try again...")
```

The [`try`](python-09-errors.en.md#section-2) statement works as follows.

- First, the `try` clause between `try` and `except` is executed.
- If no exception occurs, the `except` clause is skipped.
- If an exception occurs, the rest of the `try` clause is skipped. A matching `except` clause runs and execution continues after the statement.
- If the exception does not match, control passes to an outer `try` statement. Without a matching handler the exception remains unhandled and execution stops.

A `try` statement may have several `except` clauses for different exceptions. At most one handler is executed. A handler only covers the corresponding `try` clause. It cannot handle exceptions from another handler of the same statement.

An exception matches the class in an `except` clause if it is an instance of that class or a derived class. In the following program the handlers print B, C and D.

```python
class B(Exception):
    pass

class C(B):
    pass

class D(C):
    pass

for cls in [B, C, D]:
    try:
        raise cls()
    except D:
        print("D")
    except C:
        print("C")
    except B:
        print("B")
```

Reversing the handlers so that `except B` came first would print B, B, B. The first matching handler wins.

<a id="section-3"></a>

## 9.3. Exception Arguments

An exception may have an associated value known as its argument. Its presence and type depend on the exception.

An [`except`](python-09-errors.en.md#section-2) clause can name a variable after the exception type. The variable is bound to the exception instance. Its `args` attribute usually stores the arguments. Built-in exception types have a string representation that lets you print the arguments without explicitly accessing `args`.

```python
try:
    raise Exception('spam', 'eggs')
except Exception as inst:
    print(type(inst))
    print(inst.args)
    print(inst)
    x, y = inst.args
    print('x =', x)
    print('y =', y)
```

```text
<class 'Exception'>
('spam', 'eggs')
('spam', 'eggs')
x = spam
y = eggs
```

Exception handlers also handle exceptions raised inside functions called in the `try` clause, even indirectly.

```python
def this_fails():
    x = 1/0
try:
    this_fails()
except ZeroDivisionError as err:
    print('Handling run-time error:', err)
```

```text
Handling run-time error: division by zero
```

<a id="section-4"></a>

## 9.4. Raising Exceptions

Use the [`raise`](python-09-errors.en.md#section-1) statement to force a particular exception to occur.

```pycon
>>> raise NameError('HiThere')
NameError: HiThere
```

The argument to `raise` must be an exception instance or a class derived from [`BaseException`](python-12-types-exceptions.en.md#api-BaseException). An exception class is implicitly instantiated by calling its constructor without arguments.

```text
raise ValueError
```

To determine whether an exception occurred and then let it propagate, use a bare `raise`.

```python
try:
    raise NameError('HiThere')
except NameError:
    print('An exception flew by!')
    raise
```

<a id="section-5"></a>

## 9.5. User-defined Exceptions

Programs may name their own exceptions by defining a new exception class. User exceptions should normally derive from [`Exception`](python-12-types-exceptions.en.md#api-Exception), directly or indirectly.

Exception classes can do anything other classes can do. They are usually kept simple, with attributes that let handlers obtain information about the error.

Most exception names end in “Error”, in keeping with the naming of standard exceptions.

```python
class RangeError(Exception):
    pass

def percentage(value):
    if value < 0 or value > 100:
        raise RangeError(value)
    return value / 100

try:
    print(percentage(120))
except RangeError as error:
    print("Out of range:", error.args[0])
```

<a id="section-6"></a>

## 9.6. Defining Clean-up Actions

When present, the [`finally`](python-09-errors.en.md#section-5) clause is the last task performed before the [`try`](python-09-errors.en.md#section-2) statement completes. It executes whether or not an exception occurs.

An exception that is not handled by any `except` clause is raised again after `finally` completes.

Exceptions raised during `except` or `else` clauses are also raised again after `finally`.

If the `try` statement reaches a [`break`](python-06-statements.en.md#section-7), `continue` or [`return`](python-06-statements.en.md#section-6), the `finally` clause runs before that transfer of control.

A `try` ... `except` statement may also have an `else` clause after all the handlers. It runs if the `try` clause finishes without an exception.

Using `else` avoids catching an exception raised accidentally by code that is outside the operation you intend to protect.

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
divide("2", "1")
```

```text
result is 2.0
executing finally clause
division by zero!
executing finally clause
executing finally clause
TypeError
```

In all three calls the `finally` clause executes. The `except` clause cannot handle the [`TypeError`](python-12-types-exceptions.en.md#api-TypeError) raised by dividing two strings, so that exception propagates after `finally`.
