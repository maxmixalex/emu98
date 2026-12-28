# Built-in exceptions

[CASIO Python](python.en.md) » Built-in exceptions　|　[previous](python-12-methods.en.md)　|　[next](python-13-math.en.md)

An exception handler matches by inheritance. Catching a base class catches its subclasses as well. The classes below are available by name in an `except` clause. See [Selecting a handler](python-09-errors.en.md).

## Base classes and control flow

`BaseException`

Common base of the built-in exceptions.

`Exception`

Base of ordinary program errors.

`StopIteration`

The iterator is exhausted. A `for` loop consumes this exception.

`GeneratorExit`

A generator is being closed.

`KeyboardInterrupt`

The user requested interruption.

`SystemExit`

The interpreter received an exit request.

## Errors

`ArithmeticError`

Base of arithmetic errors.

`ZeroDivisionError`

A divisor or modulus is zero.

`OverflowError`

A result exceeds the representation allowed by the operation.

`LookupError`

Base of indexing and key lookup failures.

`IndexError`

A single index is outside the sequence.

`KeyError`

A requested mapping key is absent.

`TypeError`

An operand has the wrong type or arguments do not bind to parameters.

`ValueError`

A value of the right type is inappropriate, as in `int("abc")`.

`AttributeError`

Attribute lookup or assignment failed.

`NameError`

A name could not be resolved.

`ImportError`

A module or named member could not be imported.

`SyntaxError`

The source violates a syntax rule.

`IndentationError`

Indentation does not conform to the grammar.

`AssertionError`

An assertion failed.

`MemoryError`

An allocation failed, for example while retaining large lists.

`NotImplementedError`

The implementation recognizes an operation but omits the requested form.

`RuntimeError`

An execution error has no more specific category.

`OSError`

A system operation failed.

`EOFError`

An input operation reached the end of its source.

[CASIO Python](python.en.md) » Built-in exceptions　|　[previous](python-12-methods.en.md)　|　[next](python-13-math.en.md)
