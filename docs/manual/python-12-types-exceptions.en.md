# Built-in exceptions

In Python all exceptions must be instances of a class that derives from `BaseException`. An `except` clause handles the specified exception class and its subclasses. Two unrelated exception classes never match, even if they have the same name. See [exception handler selection](python-09-errors.en.md).

```python
for data in ([], {}):
    try:
        print(data[0])
    except IndexError:
        print("index")
    except LookupError:
        print("key")
```

The first access raises `IndexError` and enters the first handler. The second raises `KeyError` and reaches the second handler through its base class. Reversing the handlers would let `LookupError` handle both failures. See [propagation](python-09-errors.en.md#section-3) for the search through callers.

**Exception hierarchy**　Each indentation level denotes direct inheritance. `except Exception:` catches ordinary errors as well as the end of iteration. User interrupts, generator termination and interpreter exit occupy separate branches.

```text
BaseException
    GeneratorExit
    KeyboardInterrupt
    SystemExit
    Exception
        ArithmeticError
            OverflowError
            ZeroDivisionError
        AssertionError
        AttributeError
        EOFError
        ImportError
        LookupError
            IndexError
            KeyError
        MemoryError
        NameError
        OSError
        RuntimeError
            NotImplementedError
        StopIteration
        SyntaxError
            IndentationError
        TypeError
        ValueError
```

<a id="section-1"></a>

## Base classes and control flow

<a id="api-BaseException"></a>

`BaseException`

The base class for all built-in exceptions. User-defined exceptions normally derive directly or indirectly from [Exception](python-12-types-exceptions.en.md#api-Exception).

A handler for this class also intercepts requests to interrupt a computation or terminate execution. Use `finally` to restore temporary state when these requests must continue to propagate.

<a id="api-BaseException.args"></a>

`BaseException.args`

The tuple of arguments supplied to the exception constructor. With no arguments this is `()`. For example, `ValueError("period", -1).args` is `("period", -1)`. Bind the active instance with `except ValueError as err:` and access `err.args` inside the handler.

<a id="api-Exception"></a>

`Exception`

The base class for all built-in exceptions that do not signal system exit.

Derive a custom exception from `Exception` to let a caller handle it by type. For example, a function that requires a nonempty sample can define a distinct exception for the absence of observations.

```python
class EmptySample(Exception):
    pass

def first(values):
    if not values:
        raise EmptySample("no readings")
    return values[0]

try:
    print(first([]))
except EmptySample:
    print("empty")
```

<a id="api-StopIteration"></a>

`StopIteration`

Raised by the built-in function `next` or an iterator’s `__next__` method to signal that the iterator cannot produce another item. A `for` loop catches this exception and terminates.

A direct call to `next` exposes the exception to the caller. Protect just the read if later processing can itself raise the same exception. This keeps the end of the input distinct from exhaustion of an iterator used within the processing step.

<a id="api-GeneratorExit"></a>

`GeneratorExit`

Raised at the suspended `yield` expression when a generator is closed. See [generator.close](python-12-methods.en.md#api-generator.close).

A suspended generator may hold local state across yields. Cleanup placed in a `finally` clause can release temporary state when control leaves the generator. This exception signals a request to stop producing values.

<a id="api-KeyboardInterrupt"></a>

`KeyboardInterrupt`

The user requested interruption.

[[key:AC/ON]] requests an interrupt during script execution. `except Exception` leaves it unhandled. A bare `except:` can swallow it and make an input or calculation loop continue. Use the expected conversion error, such as `ValueError`, for a retry prompt.

<a id="api-SystemExit"></a>

`SystemExit`

The interpreter received an exit request.

This class belongs to the control-flow branch of the hierarchy. Ordinary input and calculation errors belong under `Exception`. A normal function result should be delivered with `return` so the caller can continue its computation.

<a id="section-2"></a>

## Errors

<a id="api-ArithmeticError"></a>

`ArithmeticError`

Base of arithmetic errors.

This includes `ZeroDivisionError` and `OverflowError`. A calculation outside a real function's domain can instead raise `ValueError`. See [math domains and errors](python-13-math.en.md#section-6).

<a id="api-ZeroDivisionError"></a>

`ZeroDivisionError`

Raised when the second argument of a division or modulo operation is zero.

Integer division, true division and integer remainder all require a nonzero divisor. When averaging a filtered sample, check the number of accepted items before dividing. A nonempty original list can still leave no accepted items.

The change-of-base formula in `math.log(x, 1)` divides by `log(1)` and also raises this exception. The call `math.fmod(x, 0)` raises `ValueError`. See [domains and errors in math](python-13-math.en.md#section-6).

<a id="api-OverflowError"></a>

`OverflowError`

A result exceeds the representation allowed by the operation.

Check the operation that needs a bounded representation. A result can fit in an integer yet exceed the range of a conversion or a floating-point operation. Reducing a display width changes only the output text.

<a id="api-LookupError"></a>

`LookupError`

The base class for exceptions raised when a key or index used on a mapping or sequence is invalid. Subclasses include `IndexError` and `KeyError`.

The two common subclasses distinguish sequence indices from mapping keys. Handle the base class when both missing entries have the same interpretation. For a dictionary with an explicit default, `get` performs the lookup without raising a missing-key error.

<a id="api-IndexError"></a>

`IndexError`

Raised when a sequence index is out of range. Slice bounds are silently truncated to the allowed range. Invalid index types such as floats raise `TypeError`.

For a nonempty list of length `n` the valid single indices extend from `-n` through `n - 1`. A slice such as `a[n:]` is valid and empty. For `n == 0` even `a[-1]` fails.

<a id="api-KeyError"></a>

`KeyError`

Raised when a mapping key is absent from the set of existing keys.

The key `"1"` differs from the integer key `1`. Convert input before looking up a numeric key. A missing element passed to `set.remove` also raises this exception.

For an optional key, `d.get(k)` returns `None` on absence. Use `k in d` to distinguish an absent key from a stored `None`. The operation `d.pop(k)` also requires an existing key unless a second positional argument supplies a fallback.

<a id="api-TypeError"></a>

`TypeError`

Raised when an operation or function is applied to an object of inappropriate type. A failed attempt to bind arguments to parameters also raises this exception.

For example, `"3" + 1` attempts to concatenate an integer to a string. On the calculator, `next` takes a single positional argument, so `next(iter([]), 0)` also raises `TypeError`.

<a id="api-ValueError"></a>

`ValueError`

Raised when an operation or function receives an argument of the right type but an inappropriate value, and no more specific exception such as `IndexError` applies.

For example, `int("3.5")` receives a string, but the string does not denote an integer. Other causes include a zero step in `range` and a failed search in `list.index`.

<a id="api-AttributeError"></a>

`AttributeError`

Raised when an attribute reference or assignment fails.

After `import math`, a misspelling such as `math.squrt` fails during attribute lookup. Access to `math.sqrt` succeeds even if a later call will fail because its argument is negative.

<a id="api-NameError"></a>

`NameError`

Raised when a local or global name is not found. This applies only to unqualified names.

After `import math as m` the local name is `m`. A reference to `math` requires a separate binding. A local variable assigned only on some paths can also be missing when another path reads it.

<a id="api-ImportError"></a>

`ImportError`

A module or named member could not be imported.

A module may be found and start running before one of its own imports fails. Check the innermost file and line in the exception report. A declaration in a local `.pyi` file cannot supply executable code for the calculator.

<a id="api-SyntaxError"></a>

`SyntaxError`

The source violates a syntax rule.

The reported token can be where a previous construct becomes impossible to complete. Check the preceding line for an unclosed quote or bracket. A handler in the same invalid module cannot execute. A caller compiling text with `eval` can catch a syntax error in the supplied text.

<a id="api-IndentationError"></a>

`IndentationError`

The base class for syntax errors related to incorrect indentation. This is a subclass of `SyntaxError`.

A subclass of `SyntaxError`. Check that a suite follows each required header and that a dedent returns to an earlier level. The calculator editor expands a tab into two spaces on opening a file.

<a id="api-AssertionError"></a>

`AssertionError`

Raised when an `assert` statement fails.

The optional message expression is evaluated on failure. `assert n >= 0, n` reports the offending value. For input that the user can correct, a conditional and a prompt allow another attempt.

<a id="api-MemoryError"></a>

`MemoryError`

An allocation failed, for example while retaining large lists.

The failing allocation can be an intermediate list, an imported module or a new string created while an old one is still live. See [reducing peak memory](python-memory.en.md) for ways to keep fewer objects live at once.

<a id="api-NotImplementedError"></a>

`NotImplementedError`

The implementation recognizes an operation but omits the requested form.

For example, `"abc"[::-1]` uses a non-unit step on a string. A list supports that step. The expression `"".join(list("abc")[::-1])` yields `"cba"`. For long inputs, read the indices in reverse order without building a copy.

<a id="api-RuntimeError"></a>

`RuntimeError`

An execution error has no more specific category.

`NotImplementedError` is a subclass. Place its handler first if the program has a specific fallback for an unsupported operation. Handling `RuntimeError` first would also catch that case.

<a id="api-OSError"></a>

`OSError`

A system operation failed.

The failure depends on the operation. In particular, `open("missing.txt")` gives `None` on the calculator. An `except OSError` clause around this expression cannot detect the missing file.

<a id="api-EOFError"></a>

`EOFError`

An input operation reached the end of its source.

An empty line submitted to `input` yields the empty string. Test for `""` when using a blank line to finish a sample. A user interrupt has its own exception, `KeyboardInterrupt`.
