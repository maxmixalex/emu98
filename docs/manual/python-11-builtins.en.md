# Built-in functions

The following functions and types are built into the interpreter and available without an import. They are listed alphabetically. Multiple signatures under a name describe alternative call forms. Arguments in brackets can be omitted. For instance methods see [Built-in types](python-12-methods.en.md).

A name found in the local or global scope takes precedence over a built-in with the same spelling. After `sum = 4`, the expression `sum([1, 2])` attempts to call the integer 4. The qualified form `builtins.sum([1, 2])` remains available after `import builtins`. See [name resolution](python-04-scope.en.md#section-3).

| [`__import__`](python-11-builtins.en.md#api-__import__) | [dict](python-11-builtins.en.md#api-dict) | [id](python-11-builtins.en.md#api-id) | [min](python-11-builtins.en.md#api-min) | [set](python-11-builtins.en.md#api-set) |
| --- | --- | --- | --- | --- |
| [abs](python-11-builtins.en.md#api-abs) | [dir](python-11-builtins.en.md#api-dir) | [input](python-11-builtins.en.md#api-input) | [next](python-11-builtins.en.md#api-next) | [setattr](python-11-builtins.en.md#api-setattr) |
| [all](python-11-builtins.en.md#api-all) | [divmod](python-11-builtins.en.md#api-divmod) | [int](python-11-builtins.en.md#api-int) | [object](python-11-builtins.en.md#api-object) | [slice](python-11-builtins.en.md#api-slice) |
| [any](python-11-builtins.en.md#api-any) | [eval](python-11-builtins.en.md#api-eval) | [isinstance](python-11-builtins.en.md#api-isinstance) | [oct](python-11-builtins.en.md#api-oct) | [sorted](python-11-builtins.en.md#api-sorted) |
| [bin](python-11-builtins.en.md#api-bin) | [exec](python-11-builtins.en.md#api-exec) | [issubclass](python-11-builtins.en.md#api-issubclass) | [open](python-11-builtins.en.md#api-open) | [staticmethod](python-11-builtins.en.md#api-staticmethod) |
| [bool](python-11-builtins.en.md#api-bool) | [float](python-11-builtins.en.md#api-float) | [iter](python-11-builtins.en.md#api-iter) | [ord](python-11-builtins.en.md#api-ord) | [str](python-11-builtins.en.md#api-str) |
| [bytes](python-11-builtins.en.md#api-bytes) | [getattr](python-11-builtins.en.md#api-getattr) | [len](python-11-builtins.en.md#api-len) | [pow](python-11-builtins.en.md#api-pow) | [sum](python-11-builtins.en.md#api-sum) |
| [callable](python-11-builtins.en.md#api-callable) | [globals](python-11-builtins.en.md#api-globals) | [list](python-11-builtins.en.md#api-list) | [print](python-11-builtins.en.md#api-print) | [super](python-11-builtins.en.md#api-super) |
| [chr](python-11-builtins.en.md#api-chr) | [hasattr](python-11-builtins.en.md#api-hasattr) | [locals](python-11-builtins.en.md#api-locals) | [range](python-11-builtins.en.md#api-range) | [tuple](python-11-builtins.en.md#api-tuple) |
| [classmethod](python-11-builtins.en.md#api-classmethod) | [hash](python-11-builtins.en.md#api-hash) | [map](python-11-builtins.en.md#api-map) | [repr](python-11-builtins.en.md#api-repr) | [type](python-11-builtins.en.md#api-type) |
| [complex](python-11-builtins.en.md#api-complex) | [hex](python-11-builtins.en.md#api-hex) | [max](python-11-builtins.en.md#api-max) | [round](python-11-builtins.en.md#api-round) | [zip](python-11-builtins.en.md#api-zip) |

<a id="section-1"></a>

## A to F

<a id="api-abs"></a>

`abs(x)`

Return the absolute value of a number. The argument can be an integer, a floating-point number or a complex number. For a complex number the result is its magnitude.

```pycon
>>> abs(-12)
12
>>> abs(3 + 4j)
5.0
```

<a id="api-all"></a>

`all(iterable)`

Return `True` if all elements of `iterable` are true or the iterable is empty. Equivalent to the following definition.

```python
def all(iterable):
    for element in iterable:
        if not element:
            return False
    return True
```

To require a nonempty sequence as well, use `bool(data) and all(x > 0 for x in data)`. The truth value of an iterator does not indicate whether it is exhausted.

<a id="api-any"></a>

`any(iterable)`

Return `True` if any element of `iterable` is true. If the iterable is empty, return `False`. Equivalent to the following definition.

```python
def any(iterable):
    for element in iterable:
        if element:
            return True
    return False
```

Both `all` and `any` advance their input through the decisive item. An exception from a later item is never reached if the result is already known.

```python
it = iter([0, 0, 4, 9])
print(any(it), next(it))  # True 9
print(all([]), any([]))   # True False
```

<a id="api-bin"></a>

`bin(n)`

Return a binary string with a `0b` prefix. A minus sign precedes the prefix.

```pycon
>>> bin(3)
'0b11'
>>> bin(-10)
'-0b1010'
```

`bin(-5)` gives `"-0b101"`. For the low eight bits of a signed value, mask it before conversion. `bin(-5 & 255)` gives `"0b11111011"`. The conversion supplies no leading zeros to pad a positive value to a fixed width.

<a id="api-bool"></a>

`bool([x])`

Return a Boolean value, either `True` or `False`. The argument is converted according to the usual [truth value testing](python-12-methods.en.md#section-1) rules. Return `False` if it is false or omitted and `True` otherwise.

The strings `"0"` and `"False"` are both nonempty and yield `True`. To accept a numeric flag from the keyboard, convert the text to an integer before testing it, or compare the text directly with `"1"`.

<a id="api-bytes"></a>

`bytes()`

Return the empty byte string `b""`. Its length is zero.

`bytes(source)`

Build immutable bytes from a sequence of byte values. An integer specifies a count of zero bytes.

Values outside the byte range raise `ValueError`. To combine a high and a low byte into an integer, pass the result to [int.from_bytes](python-12-methods.en.md#api-int.from_bytes).

`bytes(3)` contains three zero bytes. `bytes([3])` contains one byte whose value is 3. Byte values range from 0 to 255.

`bytes(text, encoding)`

Convert text to bytes. For example, `bytes("AB", "utf-8")` gives `b"AB"`. The calculator’s string type has no `encode` method. See [bytes and integers](python-12-methods.en.md#section-7).

<a id="api-callable"></a>

`callable(obj)`

Return `True` if `obj` is callable and `False` otherwise. A call can still fail with unsuitable arguments even when the result is `True`.

`callable(int)` is true and `callable(3)` is false. A bound method such as `items.append` is callable. Evaluating `items.append(x)` performs the mutation immediately and produces `None`, which cannot be called.

<a id="api-chr"></a>

`chr(i)`

Return the one-character string with code `i`. This is the inverse of [ord](python-11-builtins.en.md#api-ord).

The calculator accepts codes from 0 through 255. Values outside that range raise `ValueError`. Printable ASCII characters have codes 32 through 126.

```pycon
>>> chr(97)
'a'
>>> ord('7')
55
>>> int('7')
7
```

<a id="api-classmethod"></a>

`classmethod(function)`

Transform a function into a class method. A class method receives the class as its implicit first argument.

Access through an instance supplies its class too. A common use is an alternate constructor. The constructor below accepts seconds and stores minutes. Invoking it through a subclass passes that subclass as `cls`.

```python
class Interval:
    def __init__(self, minutes):
        self.minutes = minutes

    @classmethod
    def seconds(cls, n):
        return cls(n / 60)

print(Interval.seconds(90).minutes)  # 1.5
```

<a id="api-complex"></a>

`complex()`

Return complex zero. `complex() == 0j` is true.

`complex(string)`

Parse a complex number from a string. `complex("3j")` has real part `0.0` and imaginary part `3.0`. Omit the second argument when passing a string.

`complex(real[, imag])`

Construct a complex number with an imaginary part defaulting to zero.

`complex(3, -4)` equals `3 - 4j`. Complex numbers support arithmetic and equality tests. Ordering comparisons raise `TypeError`. Use `sorted(values, key=abs)` to sort by magnitude.

<a id="api-dict"></a>

`dict([source], **kwargs)`

Create a new dictionary from a mapping or iterable. Each item in an iterable of pairs must contain exactly two elements. The first is the key and the second the value. If a key occurs more than once, the last value is retained.

Keyword arguments are incorporated after the positional argument. Their names become string keys, replacing values already stored under those keys.

```pycon
>>> dict([('x', 1)], x=2)
{'x': 2}
>>> dict([('x', 1), ('x', 4)])
{'x': 4}
```

<a id="api-dir"></a>

`dir([obj])`

With no argument, return the names listed by the interpreter. On the calculator, calling `dir()` inside a function does not list the parameters of that function. With an argument, attempt to return a list of valid attributes for that object.

The result is a list of strings. Use `"sqrt" in dir(math)` to test the presence of a listed member. A listed function can still reject a particular call form. For the value of a known attribute, use `getattr`.

<a id="api-divmod"></a>

`divmod(a, b)`

Take two non-complex numbers and return their quotient and remainder as a pair. For integers this is `(a // b, a % b)`. A zero divisor raises `ZeroDivisionError`.

If `q, r = divmod(a, b)` then `a == b*q + r`. For `b > 0` the remainder is nonnegative and less than `b`. For example, `divmod(-1, 60)` gives `(-1, 59)`. This places the value one second before zero in the preceding minute.

Real operands may include floats. `divmod(3.5, 1.5)` has quotient 2 and remainder 0.5. Complex operands raise `TypeError`.

<a id="api-eval"></a>

`eval(expression[, globals[, locals]])`

Parse the string `expression` as a Python expression list, evaluate it in the supplied global and local namespaces and return the result. For statements see [exec](python-11-builtins.en.md#api-exec).

The input is Python source. Arithmetic, name lookup and function calls have their usual effects. `eval("2 + 3")` returns 5. An assignment such as `"x = 3"` is a statement and raises `SyntaxError` here. For numeric input, `int` and `float` accept numeric text without executing arbitrary expressions.

If supplied, the `globals` dictionary provides global names. Omitting `locals` makes it serve as the local namespace too. With two dictionaries, lookup starts in `locals`. For example, `eval("v+1", {"v": 4}, {"v": 7})` returns 8. The choice of namespaces applies to this evaluation. See [Expression input](python-toplevel.en.md#section-4).

<a id="api-exec"></a>

`exec(source[, globals[, locals]])`

Parse `source` as a suite of Python statements and execute it. Normal completion returns `None`.

The return value does not contain the values of expression statements. Put `print` in the string if output is required. Both `exec` and `eval` compile the supplied text at run time. An outer handler can therefore catch a syntax error in that text.

```python
exec("print(6 * 7)")
try:
    eval("x = 3")
except SyntaxError:
    print("statement")
```

The optional dictionaries have the same meaning as for `eval`. Module-level assignments write to the local dictionary. To define a function and its global variables together, pass just one namespace dictionary.

<a id="api-float"></a>

`float()`

Return the floating-point number `0.0`.

`float(x)`

Convert a number or decimal string to floating point. `float("1e-3")` approximates 0.001.

Strings that do not represent numbers, such as `"12 cm"`, raise `ValueError`. Converting a large integer to a float may discard low bits.

The strings `"inf"`, `"-inf"` and `"nan"` are accepted. A decimal input such as `"1e400"` can overflow to positive infinity. With finite bounds, `lo <= x <= hi` excludes both infinities and NaN.

<a id="section-2"></a>

## G to M

<a id="api-getattr"></a>

`getattr(obj, name[, default])`

Return the value of the attribute named `name` on `obj`. The name must be a string. `getattr(x, "value")` is equivalent to `x.value`. If the attribute is missing, return `default` if supplied or raise `AttributeError`.

A default applies only to the lookup. For example, `f = getattr(math, "sqrt", None)` retrieves a function if present. A subsequent `f(-1)` still raises `ValueError`. To distinguish an absent attribute from an attribute whose value is `None`, pass a unique `object()` as the default.

<a id="api-globals"></a>

`globals()`

Return the dictionary implementing the current module namespace. For code inside a function, this is set when the function is defined and remains the same regardless of where it is called.

Inside a function, `globals()["rate"]` retrieves the module's `rate` even if the function has a parameter of the same name. When binding a new name in the module, an explicit [global](python-04-scope.en.md#section-3) declaration makes the target of the assignment apparent in the source.

<a id="api-hasattr"></a>

`hasattr(obj, name)`

Return `True` if the string `name` names an attribute of `obj` and `False` otherwise.

The attribute name is a string. For dictionary entries use membership testing instead. With `d = {"x": 7}`, `"x" in d` is true while `hasattr(d, "x")` is false.

<a id="api-hash"></a>

`hash(obj)`

Return the hash value of the object. Hash values are integers used to compare dictionary keys quickly during a lookup. An unhashable object such as a list raises `TypeError`.

Equal keys must return equal hashes. Two unequal keys may also produce the same integer, so equality still decides whether they designate a single entry. For coordinate pairs use a tuple of integers as the key, retaining both coordinates.

<a id="api-hex"></a>

`hex(n)`

Convert an integer to a lowercase hexadecimal string prefixed with `0x`.

```pycon
>>> hex(255)
'0xff'
>>> hex(-42)
'-0x2a'
```

`hex(31)` gives `"0x1f"`. Parsing the result with `int(text, 0)` recognizes the prefix and recovers the integer. For a negative input the sign precedes the prefix.

<a id="api-id"></a>

`id(obj)`

Return the identity of an object as an integer. This value is unique and constant throughout the object’s lifetime. Objects with non-overlapping lifetimes may have the same `id`.

Use `is` to compare the identities of two live objects directly.

<a id="api-input"></a>

`input([prompt])`

Write the optional prompt, read a line and return a string without the final newline. Use `int(input())` to read an integer.

Submitting a line with no characters returns `""`. Test for that value before conversion when an empty line ends a data set. The string `"0"` is nonempty. Pressing [[key:EXE]] after typing it supplies an ordinary reading of zero once converted.

The prompt box displays up to 16 characters. Longer prompts are truncated to the first 15 characters followed by `~`.

<a id="api-int"></a>

`int()`

Return the integer `0`.

`int(x[, base])`

Truncate floats towards zero. Parse strings in the given base, decimal by default. `int("1f", 16)` returns 31. Invalid digits raise `ValueError`.

With base zero, the prefix determines the radix. The base must be passed positionally. `int("ff", base=16)` raises `TypeError`.

```python
print(int("0b1011", 0))   # 11
print(int("ff", 16))      # 255
print(int(-2.9))          # -2
```

Leading and trailing whitespace and a single sign before the digits are permitted. The call `int("  +7  ")` returns 7. A decimal point in `"7.0"` or a digit separator in `"1_000"` raises `ValueError`. With base zero, `int("0x10", 0)` gives 16. Supplying a base for an argument that is already numeric, as in `int(9, 2)`, raises `TypeError`.

<a id="api-isinstance"></a>

`isinstance(obj, classinfo)`

Return `True` if `obj` is an instance of the class represented by `classinfo` or of a direct or indirect subclass. Otherwise return `False`.

A tuple of classes tests alternatives. For example, `isinstance(3, (int, float))` is true. This check is useful before a calculation that accepts either representation. A numeric string still needs conversion.

<a id="api-issubclass"></a>

`issubclass(cls, classinfo)`

Return `True` if `cls` is a direct or indirect subclass of `classinfo`. A class is considered a subclass of itself.

Pass the class itself as the first argument. `issubclass(IndexError, LookupError)` is true. The same inheritance relation lets `except LookupError` handle an out-of-range list index.

<a id="api-iter"></a>

`iter(iterable)`

Obtain an iterator. Applying this to an iterator does not rewind it.

Each call on a list creates an independent cursor. An iterator obtained from a generator shares the generator's current position. Use `next` for one item, or pass the iterator to `list` to collect all remaining items.

The two-argument form `iter(callable, sentinel)` raises `TypeError` on the calculator. To read up to a sentinel, call the function in a loop and `break` on the terminating value.

<a id="api-len"></a>

`len(obj)`

Return the length of an object, that is, the number of items it contains. The argument can be a sequence such as a string, bytes, tuple, list or range, or a collection such as a dictionary or set.

Calling `len` on a generator raises `TypeError`. Counting an iterator with `sum(1 for x in it)` consumes its remaining items. For a dictionary, length counts distinct keys. For a two-dimensional list, it counts rows.

<a id="api-list"></a>

`list([iterable])`

Construct a new list in iteration order. Passing a list produces a shallow copy.

Without arguments the result is empty. `list("AB")` yields `["A", "B"]` and `list(b"AB")` yields `[65, 66]`. When the input is a generator, construction runs it to exhaustion and stores every result.

<a id="api-locals"></a>

`locals()`

Return the interpreter's current dictionary for local name lookup. Mutating the dictionary does not rebind an ordinary function's local variables.

At module level, `locals() is globals()` is true. In a class body, the dictionary contains the class attributes defined so far. In an ordinary module-level function the calculator returns the module dictionary, without entries for the function’s parameters and local variables.

```python
level = 3
def report(level):
    twice = 2 * level
    print(level, twice)
    print(locals()["level"])

report(8)
```

The direct references to local names print `8 16`. The dictionary lookup retrieves the module value `3`. To examine this invocation by name, build `{"level": level, "twice": twice}` explicitly or inspect its frame in the [Emu98 debugger](python-18-debug.en.md#section-2).

<a id="api-map"></a>

`map(function, iterable, *others)`

Return an iterator that applies `function` to each item of `iterable` and yields the results. With additional iterables, `function` must accept one argument from each input. Iteration stops when the shortest input is exhausted.

Each call takes place when its result is requested. Here the first call to `next` returns an integer. The conversion error occurs on the second call.

```python
data = map(int, ["7", "x"])
print(next(data))  # 7
try:
    next(data)
except ValueError:
    print("bad number")
```

<a id="api-max"></a>

`max(iterable)`

Return the largest item in the iterable, exhausting an iterator. If several items compare equal at the maximum, return the first one encountered. An empty input without `default` raises `ValueError`.

`max(a, b, *others, key=...)`

Compare two or more positional arguments directly. `max(3, 8, 4)` returns 8. Supply a `key` function to select the comparison value for each item. For instance, `max(-8, 4, key=abs)` returns −8.

`max(iterable, *, key=..., default=...)`

The keywords `key` and `default` are optional. The key function supplies comparison values, while the result is an original item. The default is the result for an empty iterable. With several positional candidates, `key` can still supply the comparison rule.

```python
print(max([-8, 2, 5], key=abs))  # -8
print(max([], default=0))        # 0
```

The default value for empty input is returned without applying `key`. For example, `max([], key=abs, default=-3)` returns −3. Omit `key` to compare the items directly. Supplying `key=None` attempts to call `None` and raises `TypeError`.

<a id="api-min"></a>

`min(iterable)`

Return the smallest item of the iterable. Ties go to the first item encountered. Empty input raises `ValueError`.

`min(iterable, *, key=..., default=...)`

Both keywords are optional. `key` takes an item and returns a comparison value. Supply `default` to return that value for empty input. Thus `min([], default=None)` distinguishes an empty sequence from a numeric sequence whose minimum is zero.

`min(a, b, *others, key=...)`

Return the least item under the same comparison rules as `max`.

For pairs of coordinates, the key can select one component while the call returns the entire pair. The default applies only when a single iterable is empty. With no default an empty input raises `ValueError`.

```python
points = [(4, 2), (1, 9), (3, 5)]
print(min(points, key=lambda p: p[1]))  # (4, 2)
print(min([], default=None))            # None
```

<a id="section-3"></a>

## N to R

<a id="api-next"></a>

`next(iterator)`

Retrieve the next item by calling `iterator`’s `__next__()` method. An exhausted iterator raises `StopIteration`. No second argument is accepted.

A list is iterable but is not itself an iterator. Pass `iter(values)` once and keep that result for successive calls. Repeating `next(iter(values))` on a nonempty list retrieves the first item each time.

To supply a fallback for empty input, place just the call to `next` in a protected suite. A first item of zero or `None` is then preserved.

```python
def first(values, otherwise):
    it = iter(values)
    try:
        return next(it)
    except StopIteration:
        return otherwise

print(first([], 7), first([0], 7))  # 7 0
```

If the argument is already an iterator, `iter` returns that same iterator and this function consumes its first item. A list supplies a new iterator on each call.

<a id="api-object"></a>

`object()`

Return a new base object. `object` is the ultimate base of all classes. Its constructor takes no arguments.

A fresh object can distinguish missing entries from entries that explicitly store `None`. Keep one reference and compare by identity.

```python
missing = object()
d = {"x": None}
print(d.get("x", missing) is missing)  # False
print(d.get("y", missing) is missing)  # True
```

<a id="api-oct"></a>

`oct(n)`

Return an octal string prefixed by `0o`.

```pycon
>>> oct(8)
'0o10'
>>> oct(-56)
'-0o70'
```

<a id="api-open"></a>

`open(name[, mode])`

This name is present in the built-in namespace but does not provide a file stream. Both `open("A.py")` and `open("A.py", "r")` return `None` whether or not the file exists, so the return value cannot be used to test for existence.

For keyboard input, use [input](python-11-builtins.en.md#api-input). Fixed data can be defined in a source module and loaded with [import](python-10-modules.en.md). See [Reading data from a module](python-tio.en.md#section-4).

<a id="api-ord"></a>

`ord(c)`

Return the integer code of a single character, inverse to `chr`.

For example, `ord("A")` is 65. When iterating over bytes, the items are already integers. The equivalent operation for the first byte of `b"AB"` is simply `b"AB"[0]`.

A byte string of length one is also accepted. For example, `ord(b"A")` is 65.

<a id="api-pow"></a>

`pow(x, y)`

Return `x ** y`. A third modulus argument raises `NotImplementedError`. See [math](python-13-math.en.md) for floating-point exponentiation.

For nonnegative integer exponents and integer bases the result is an integer. A negative exponent calls for a reciprocal. Thus `pow(2, -3)` yields `0.125`. Use parentheses around a negative base in operator notation, as in `(-2) ** 2`.

<a id="api-print"></a>

`print(*objects, sep=" ", end="\n")`

Convert the objects to text, separate them with `sep` and append `end`. With no objects, write only `end`.

The keywords `sep` and `end` are strings. The result is `None`. Choosing an empty end string lets the next call continue on the same line. The final call below terminates the line after the unit.

```python
print(3, 7, sep="/", end=" ")
print("runs")
```

The output is `3/7 runs`. A long output line is subject to the [shell's line limit](python-shell.en.md#section-2).

<a id="api-range"></a>

`range(stop)`

Construct a sequence of integers starting at zero, with step one, excluding `stop`. The sequence is empty for `stop <= 0`. The object stores the parameters of the sequence and computes items on demand.

`range(start, stop[, step])`

Return an integer range. Defaults for start and step are 0 and 1. Positive steps stop before reaching or exceeding stop. Negative steps stop before reaching or falling below it. Zero raises `ValueError`.

```python
print(list(range(5, 0, -2)))  # [5, 3, 1]
print(list(range(5, 0)))      # []
```

A `range` supports length, indexing and slicing. Slicing gives another `range`. See [Integer sequences](python-12-methods.en.md#section-10).

<a id="api-repr"></a>

`repr(obj)`

Return a string containing a printable representation of the object. The representation of a string retains its delimiters and escape sequences.

`print(repr("a\nb"))` shows the escape sequence on one line. `print("a\nb")` sends an actual newline between the letters. Use `repr` to find unexpected tabs, line breaks or spaces when comparing input.

<a id="api-round"></a>

`round(number[, ndigits])`

Return `number` rounded to `ndigits` places after the decimal point. With `ndigits` omitted, return the nearest integer. An exact tie between two integers is resolved in favor of the even one.

An integer argument is unchanged even for negative `ndigits`. For a float, negative precision rounds to the left of the decimal point.

```pycon
>>> round(25, -1)
25
>>> round(25.0, -1)
20.0
>>> round(2.5), round(3.5)
(2, 4)
```

Numeric rounding and text formatting handle ties differently. `round(1.25, 1)` returns the float `1.2`, whereas `"{:.1f}".format(1.25)` returns the string `"1.3"`. To display the value used in subsequent calculations, round first and then format the result.

<a id="section-4"></a>

## S to Z

<a id="api-set"></a>

`set([iterable])`

Construct a set of distinct hashable elements.

The empty call returns an empty set. The empty display `{}` denotes a dictionary. To list the distinct integer readings in ascending order use `sorted(set(values))`. Inserting a list into a set raises `TypeError`.

<a id="api-setattr"></a>

`setattr(obj, name, value)`

The counterpart of [getattr](python-11-builtins.en.md#api-getattr). Set the attribute named `name` on `obj` to `value`. The name can identify a new attribute if the object permits it.

The operation returns `None`. For a writable attribute, `setattr(point, "x", 4)` has the effect of `point.x = 4`. To change a dictionary entry with string key `"x"` use `d["x"] = 4`.

<a id="api-slice"></a>

`slice`

The built-in type of a slice subscript. Use [slice notation](python-05-expressions.en.md#section-2), as in `items[1:3]`. Calling `slice(3)`, `slice(1, 3)` or `slice(1, 3, 2)` directly raises `TypeError`.

<a id="api-sorted"></a>

`sorted(iterable, *, key=None, reverse=False)`

Return a new sorted list from the items in `iterable`. The function `key` extracts the comparison key from each item. A true `reverse` requests descending order.

Supply `key` and `reverse` by keyword. Passing a second positional argument, as in `sorted([2, 1], None)`, raises `TypeError`. A descending sort of two integers can be written `sorted([1, 2], reverse=True)`.

The source can be any iterable. A list argument retains its order. An iterator is consumed. To order two-field records by the second field and resolve ties by the first, supply `key=lambda row: (row[1], row[0])`. The original records appear in the output.

Sorting on the calculator is not stable. Items with equal comparison keys can exchange places. For example, `sorted([2, -2], key=abs)` can yield `[-2, 2]`. To preserve the original order within each group, append the original index to the comparison key.

```python
values = [2, -1, -2, 1]
order = sorted(range(len(values)),
               key=lambda i: (abs(values[i]), i))
print([values[i] for i in order])  # [-1, 1, 2, -2]
```

For a descending numeric key with ties in input order, negate only the first component, as in `(-abs(values[i]), i)`. Applying `reverse=True` to the pair would reverse the indices as well.

<a id="api-staticmethod"></a>

`staticmethod(function)`

Wrap a function so that access binds neither an instance nor a class.

A static method uses the same argument list whether called through the class or an instance. In the example, `ok` needs neither a particular reading nor the class that created it.

```python
class Reading:
    @staticmethod
    def ok(ms):
        return 950 <= ms <= 1050

print(Reading.ok(950), Reading().ok(949))
```

<a id="api-str"></a>

`str()`

Return the empty string `""`.

`str(obj)`

Return the text representation of obj. `str(42)` gives `"42"`.

`str(data, encoding)`

Access the byte contents as text. Even with `"utf-8"`, a two-byte sequence still occupies two characters. The result of `str(b"AB", "utf-8")` is `"AB"`. Without an encoding, `str(b"AB")` includes the literal prefix and quotes in the representation.

<a id="api-sum"></a>

`sum(iterable[, start])`

Sum the items of `iterable` from left to right, starting with `start`, which defaults to zero. Return `start` for an empty iterable.

For a running balance use `sum([3, -2, 4], 10)`, which gives 15. For large generated inputs, `sum(x*x for x in values)` accumulates terms as they are generated. Joining a sequence of strings uses `str.join`.

Pass `start` positionally. `sum([], 5)` returns 5 but `sum([], start=5)` raises `TypeError`. Use `0.0` as the initial value to start with floating-point addition.

<a id="api-super"></a>

`super()`

Within a method, obtain a proxy that continues attribute lookup along the inheritance chain.

For a subclass that extends a base calculation, the lookup through `super()` lets the base method operate on the current instance. Calling `self.value()` inside the override instead would call the override recursively.

```python
class Base:
    def value(self):
        return 3

class Adjusted(Base):
    def value(self):
        return super().value() + 2

print(Adjusted().value())  # 5
```

<a id="api-tuple"></a>

`tuple([iterable])`

Return an immutable tuple in iteration order.

The empty call returns `()`. Converting a list of coordinates to a tuple fixes the outer sequence. The tuple is suitable as a dictionary key when every component is hashable. A one-element tuple display requires a comma, as in `(4,)`.

For a tuple input, do not depend on the constructor providing a new identity. Concatenation and slicing operate on the outer sequence and may retain the same mutable elements.

<a id="api-type"></a>

`type(obj)`

Return the runtime type of obj. Use `isinstance` to accept subclasses.

For example, `type(7) is int` is true, while `type(7 / 1) is float` is also true. A displayed value alone can hide the distinction between an integer and a floating-point result of equal magnitude.

`type(name, bases, namespace)`

Create a class with the given string `name`, tuple of base classes `bases` and attribute dictionary `namespace`. A [class statement](python-07-flow.en.md#section-5) builds that dictionary as its body executes. The example passes both `Point` and an instance to the one-argument form.

```python
Point = type("Point", (), {"x": 0})
p = Point()
print(type(p) is Point)   # True
print(type(Point) is type)  # True
print(p.x)                 # 0
```

<a id="api-zip"></a>

`zip(*iterables)`

Iterate over several iterables in parallel, returning an iterator of tuples. The tuple at index `i` contains the item at index `i` from each input. Iteration stops when the shortest input is exhausted.

```pycon
>>> list(zip(range(3), ['fee', 'fi', 'fo', 'fum']))
[(0, 'fee'), (1, 'fi'), (2, 'fo')]
```

Unequal lengths do not raise an exception. Check both lengths before pairing coordinates when every reading must have a partner. With one input, each result is a one-element tuple.

```python
print(list(zip([1, 2, 3], ["a", "b"])))
print(list(zip([1, 2])))
```

The results are `[(1, 'a'), (2, 'b')]` and `[(1,), (2,)]`.

Unpack rows of equal length as arguments with a star to read by column. With `rows = [(1, 2), (3, 4)]`, the expression `list(zip(*rows))` gives `[(1, 3), (2, 4)]`. An empty row leaves no complete columns and the result is empty. Calling `zip()` with no arguments gives an empty iterator.

<a id="api-__import__"></a>

`__import__(name)`

Import a module by name. Names constructed at runtime do not participate in static dependency discovery.

For a simple module name the return value is the module. For example, `m = __import__("math")` binds the result to `m`. A failed lookup raises `ImportError`. An explicit `import math as m` expresses the same dependency in source that the editor can inspect.

**Availability.** The built-in namespace omits `enumerate`, `filter` and `reversed`. This loop obtains indices and elements in reverse order.

```python
a = [12, 18, 30]
for i in range(len(a) - 1, -1, -1):
    print(i, a[i])
```
