# 9. Errors and exceptions

Some programs cannot start at all. Others stop only after reading several items of data. Consider what the interpreter does when given a file. It first analyses the source to determine which statements it contains. Only upon executing a statement does it learn the particular values involved in that operation.

<a id="section-1"></a>

## 9.1. Syntax errors

Suppose the colon is missing from `if n > 0:`. Even if `n` is negative the file cannot run, since the interpreter has yet to recognise the structure of the statement. It reports a `SyntaxError`. The cause and the point of detection may be several lines apart. After a missing closing parenthesis, for example, the following line may be read as a continuation of the expression.

Indentation also contributes to the syntax. Each `else` must line up with the statement it belongs to and the first statement in a function body must be indented beyond `def`. Use `pass` for a suite that is to stay empty for now. A comment by itself cannot take the place of a statement.

<a id="section-2"></a>

## 9.2. Exceptions during execution

The call `int(text)` is syntactically valid. With `text` equal to `"12"` it produces the integer 12. With `"1.2"` it raises `ValueError`. The interpreter looks along the chain of calls for code to handle that exception. If none is found, execution stops and the SHELL reports the exception type and location.

When reading a sequence of values, a single typing error need not discard the work so far. Put the conversion that can fail in a `try` and follow it with the appropriate handler.

```python
total = 0
while True:
    text = input("Points? ")
    if not text:
        break
    try:
        score = int(text)
    except ValueError:
        print("Use digits")
        continue
    total += score
print(total)
```

An empty line ends the loop before conversion. A failed conversion does not complete the assignment, so `score` could still refer to the preceding score. The `continue` at the end of the handler goes straight to the next iteration, avoiding double counting. The `except ValueError` clause also leaves an interruption from [[key:AC/ON]] alone.

<a id="section-3"></a>

## 9.3. Raising and handling exceptions

The author of a function may know which inputs make no sense without knowing what the caller would like to do about them. A `raise` statement lets the caller decide. The following function computes average speed over a course, using metres and seconds.

```python
def speed(distance, elapsed):
    if elapsed <= 0:
        raise ValueError("time must be positive")
    return distance / elapsed

for seconds in [80, 0, 64]:
    try:
        v = speed(400, seconds)
    except ValueError as err:
        print(err)
    else:
        print(v, "m/s")
```

After raising the exception, `speed` does not continue with the division. Control transfers to the `except` clause around the call. The clause `as err` gives the handler access to the exception object. A normal return runs the output in `else`. An exception in that output would be handled further out. Keeping the `try` suite small makes it clear which operation was expected to fail.

<a id="section-4"></a>

## 9.4. Cleaning up

Sometimes a program temporarily changes some state and has to restore it afterwards. To compute the mean without the final value, for instance, we might put that value aside. A `finally` suite runs on leaving the `try`, whether on a normal return or because of an exception.

```python
def prior_mean(values):
    last = values.pop()
    try:
        return sum(values) / len(values)
    finally:
        values.append(last)

scores = [10, 14, 25]
print(prior_mean(scores))
print(scores)
```

The return value of 12 has already been computed before `finally` runs. The list is restored by the time the caller gets the result. With a single score the division would raise `ZeroDivisionError` and the score would still be put back. The exception is not caught here and reaches the caller as usual. A direct slice `values[:-1]` would avoid changing the list at the cost of copying its contents.
