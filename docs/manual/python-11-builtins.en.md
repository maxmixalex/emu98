# Built-in functions

[CASIO Python](python.en.md) » [Library reference](python-library.en.md) » Built-in functions  |  [Previous](python-library.en.md)  |  [Next](python-12-methods.en.md)

The following functions and types are available in the built-in namespace. Entries are in alphabetical order. Square brackets indicate optional arguments. An asterisk introduces a variable number of arguments. See [Built-in types](python-12-methods.en.md) for methods.

## A to F

`abs(x)`

Return the absolute value of a number, or the magnitude of a complex number.

`all(iterable)`

Return `True` if all items are true. Stop at the first false item. An empty iterable gives `True`.

`any(iterable)`

Return `True` at the first true item. An empty iterable gives `False`.

`bin(n)`

Return a binary string with a `0b` prefix. A minus sign precedes the prefix.

`bool([x])`

Apply a truth test to x. Omitting x gives `False`.

`bytes()`

`bytes(source)`

Build immutable bytes from a sequence of byte values. An integer specifies a count of zero bytes.

`bytes(text, encoding)`

Convert text to bytes. For example, `bytes("AB", "utf-8")` gives `b"AB"`. The calculator’s string type has no `encode` method. See [bytes and integers](python-12-methods.en.md#section-7).

`callable(obj)`

Test whether obj supports calls. Argument compatibility is checked at call time.

`chr(i)`

Return a one-character string with code i. `chr(65)` gives `"A"`.

`classmethod(function)`

Wrap a function as a class method. The implicit first argument is the class.

`complex()`

`complex(real[, imag])`

Construct a complex number with an imaginary part defaulting to zero.

`dict([source])`

Build a dictionary from a mapping or a sequence of pairs. The last value for each key wins.

`dir([obj])`

List names in the current namespace or on obj. Use `dir(math)` to inspect the imported module.

`divmod(a, b)`

For integers return `(a // b, a % b)`. A zero divisor raises `ZeroDivisionError`.

`eval(expression)`

Parse an expression string and return its value. Use `exec` for statements.

`exec(source)`

Execute statements in the string on the calculator and return `None`.

`float()`

`float(x)`

Convert a number or decimal string to floating point. `float("1e-3")` approximates 0.001.

## G to M

`getattr(obj, name[, default])`

Fetch the attribute named by the string name. A missing attribute returns the supplied default or raises `AttributeError`.

`globals()`

Return the dictionary of the current module's global namespace.

`hasattr(obj, name)`

Test whether obj has the named attribute.

`hash(obj)`

Return the hash of obj. Unhashable objects such as lists raise `TypeError`.

`hex(n)`

Return the hexadecimal representation of n with a `0x` prefix.

`id(obj)`

Return an integer identity unique during the lifetime of obj.

`input([prompt])`

Write the optional prompt, read a line and return a string without the final newline. Use `int(input())` to read an integer.

The prompt box on the fx-9860GIII 3.50 shows up to 16 characters. A longer prompt is shortened to the first 15 followed by `~`. Use a short prompt containing the unit and print longer directions first.

`int()`

`int(x[, base])`

Truncate floats towards zero. Parse strings in the given base, decimal by default. `int("1f", 16)` returns 31. Invalid digits raise `ValueError`.

With no argument the result is zero. A base of zero selects the radix from the string prefix. The examples pass the base by position.

```python
print(int("0b1011", 0))   # 11
print(int("ff", 16))      # 255
print(int(-2.9))          # -2
```

`isinstance(obj, classinfo)`

Test whether obj is an instance of the class or one of its subclasses.

`issubclass(cls, classinfo)`

Test whether cls is the given class or a subclass.

`iter(iterable)`

Obtain an iterator. Applying this to an iterator does not rewind it.

`len(obj)`

Return the number of items. A generator has no predetermined length.

`list([iterable])`

Construct a new list in iteration order. Passing a list produces a shallow copy.

`locals()`

Return the local namespace. Mutating the result is not a portable way to rebind function locals.

`map(function, iterable, *others)`

Return an iterator applying function to successive items from each input.

`max(iterable)`

`max(a, b, *others)`

Return the greatest item. An empty iterable passed alone raises `ValueError`.

`max(iterable, *, key, default)`

The keywords `key` and `default` are optional. The key function supplies comparison values, while the result is an original item. The default is the result for an empty iterable. With several positional candidates, `key` can still supply the comparison rule.

```python
print(max([-8, 2, 5], key=abs))  # -8
print(max([], default=0))        # 0
```

`min(iterable)`

`min(iterable, *, key, default)`

`min(a, b, *others)`

Return the least item under the same comparison rules as `max`.

## N to R

`next(iterator)`

Return the next item. Exhaustion raises `StopIteration`. This implementation rejects a second, default argument.

`object()`

Create a new instance of the base class object.

`oct(n)`

Return an octal string prefixed by `0o`.

`open(name)`

This name is present in the built-in namespace. Opening a missing text file gave `None` on the listed systems. Use [import](python-10-modules.en.md) to load sibling modules.

`ord(c)`

Return the integer code of a single character, inverse to `chr`.

`pow(x, y)`

Return `x ** y`. A third modulus argument raises `NotImplementedError`. See [math](python-13-math.en.md) for floating-point exponentiation.

`print(*objects, sep=" ", end="\n")`

Convert objects to text, writing sep between items and end after the last item. With no objects, write only end.

`range(stop)`

`range(start, stop[, step])`

Return an integer range. Defaults for start and step are 0 and 1. Positive steps stop before reaching or exceeding stop. Negative steps stop before reaching or falling below it. Zero raises `ValueError`.

```python
print(list(range(5, 0, -2)))  # [5, 3, 1]
print(list(range(5, 0)))      # []
```

`repr(obj)`

Return a printable representation. Strings retain delimiting quotes and escapes.

`round(number[, ndigits])`

Round to the requested decimal place. Omitting ndigits gives a nearest integer. Floating-point approximations may affect rounding.

## S to Z

`set([iterable])`

Construct a set of distinct hashable elements.

`setattr(obj, name, value)`

Assign value to the attribute named by the string name.

**slice**

The built-in type for slice keys. On OS 3.50 and 3.71, calling `slice(3)`, `slice(1, 3)` or `slice(1, 3, 2)` raises `TypeError`. Use [slice notation](python-05-expressions.en.md#section-2) directly, as in `items[1:3]`.

`sorted(iterable, key=None, reverse=False)`

Return a new sorted list. A key function supplies comparison values. A true reverse flag requests descending order.

`staticmethod(function)`

Wrap a function so that access binds neither an instance nor a class.

`str()`

`str(obj)`

Return the text representation of obj. `str(42)` gives `"42"`.

`str(data, encoding)`

Interpret bytes as text using the specified encoding. The result of `str(b"AB", "utf-8")` is `"AB"`. Without an encoding, `str(b"AB")` includes the literal prefix and quotes in the representation.

`sum(iterable[, start])`

Accumulate items by addition starting at start, which defaults to 0. Empty input returns the initial value.

`super()`

Within a method, obtain a proxy that continues attribute lookup along the inheritance chain.

`tuple([iterable])`

Return an immutable tuple in iteration order.

For a tuple input, do not depend on the constructor providing a new identity. Concatenation and slicing operate on the outer sequence and may retain the same mutable elements.

`type(obj)`

Return the runtime type of obj. Use `isinstance` to accept subclasses.

`zip(*iterables)`

Return an iterator yielding tuples of corresponding items. Stop at the shortest input.

`__import__(name)`

Import a module by name. Names constructed at runtime do not participate in static dependency discovery.

**Availability.** The built-in namespace omits `enumerate`, `filter` and `reversed`. This loop obtains indices and elements in reverse order.

```python
a = [12, 18, 30]
for i in range(len(a) - 1, -1, -1):
    print(i, a[i])
```
