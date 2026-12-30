# Built-in functions

The following functions and types are available in the built-in namespace. Entries are in alphabetical order. Square brackets enclose optional arguments. `*args` collects positional arguments and `**kwargs` collects keyword arguments. A bare `*` marks the parameters that follow as keyword-only. `=...` denotes an optional argument whose omission is described in the entry. See [Built-in types](python-12-methods.en.md) for methods.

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

Return the absolute value of a number, or the magnitude of a complex number.

An integer argument gives an integer. A floating-point argument gives a float. For `z = 3 + 4j`, `abs(z)` gives `5.0`, the distance from zero in the complex plane. For a signed measurement error use `abs(observed - expected)` when either direction counts against a tolerance.

<a id="api-all"></a>

`all(iterable)`

Return `True` if all items are true. Stop at the first false item. An empty iterable gives `True`.

The result for empty input follows from the absence of any counterexample. For a sequence that must contain at least one reading, test `bool(data) and all(x > 0 for x in data)`. A generator object itself can be true even after exhaustion.

<a id="api-any"></a>

`any(iterable)`

Return `True` at the first true item. An empty iterable gives `False`.

Both `all` and `any` advance their input through the decisive item. An exception from a later item is never reached if the result is already known.

```python
it = iter([0, 0, 4, 9])
print(any(it), next(it))  # True 9
print(all([]), any([]))   # True False
```

<a id="api-bin"></a>

`bin(n)`

Return a binary string with a `0b` prefix. A minus sign precedes the prefix.

`bin(-5)` gives `"-0b101"`. For the low eight bits of a signed value, mask it before conversion. `bin(-5 & 255)` gives `"0b11111011"`. The conversion supplies no leading zeros to pad a positive value to a fixed width.

<a id="api-bool"></a>

`bool([x])`

Apply a truth test to x. Omitting x gives `False`.

The strings `"0"` and `"False"` are both nonempty and yield `True`. To accept a numeric flag from the keyboard, convert the text to an integer before testing it, or compare the text directly with `"1"`.

<a id="api-bytes"></a>

`bytes()`

Return the empty byte string `b""`. Its length is zero.

`bytes(source)`

Build immutable bytes from a sequence of byte values. An integer specifies a count of zero bytes.

Values outside the byte range raise `ValueError`. To combine a high and a low byte into an integer, pass the result to [int.from_bytes](python-12-methods.en.md#api-int.from_bytes).

The empty call produces `b""`. Compare `bytes(3)` with `bytes([3])`. The first has length 3 and contains three zero bytes. The second has length 1 and stores the value 3. A byte occupies the unsigned range 0 through 255.

`bytes(text, encoding)`

Convert text to bytes. For example, `bytes("AB", "utf-8")` gives `b"AB"`. The calculator’s string type has no `encode` method. See [bytes and integers](python-12-methods.en.md#section-7).

<a id="api-callable"></a>

`callable(obj)`

Test whether obj supports calls. Argument compatibility is checked at call time.

`callable(int)` is true and `callable(3)` is false. A bound method such as `items.append` is callable. Evaluating `items.append(x)` performs the mutation immediately and produces `None`, which cannot be called.

<a id="api-chr"></a>

`chr(i)`

Return a one-character string with code i. `chr(65)` gives `"A"`.

The fx-9860GIII running OS 3.50 accepts codes from 0 through 255. `ord(chr(255))` returns 255 and `chr(256)` raises `ValueError`. The printable ASCII subset is the range 32 through 126.

For printable digits use `chr(ord("0") + d)` with `0 <= d <= 9`. A character code and the number the glyph represents are distinct. For example, `ord("7")` is 55 while `int("7")` is 7.

<a id="api-classmethod"></a>

`classmethod(function)`

Wrap a function as a class method. The implicit first argument is the class.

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

The empty call gives complex zero. For real inputs, `complex(3, -4)` equals `3 - 4j`. Complex values support arithmetic and equality. Ordering them with `<` or `>` raises `TypeError`. Compare magnitudes with `abs` if that is the order required.

<a id="api-dict"></a>

`dict([source], **kwargs)`

Entries may also be given by keyword. Each keyword name becomes a string key. Positional input is processed first. `dict([("x", 1)], x=2, y=3)` maps `"x"` to 2 and `"y"` to 3.

Build a dictionary from a mapping or a sequence of pairs. The last value for each key wins.

The new mapping has its own entries. Keys must be hashable. Values are stored by reference. In `dict([("x", 1), ("x", 4)])` the result contains one key with value 4. Omitting the source is equivalent to an empty dictionary display `{}`.

<a id="api-dir"></a>

`dir([obj])`

List names in the current namespace or on obj. Use `dir(math)` to inspect the imported module.

The result is a list of strings. Use `"sqrt" in dir(math)` to test the presence of a listed member. A listed function can still reject a particular call form. For the value of a known attribute, use `getattr`.

<a id="api-divmod"></a>

`divmod(a, b)`

For integers return `(a // b, a % b)`. A zero divisor raises `ZeroDivisionError`.

If `q, r = divmod(a, b)` then `a == b*q + r`. For `b > 0` the remainder is nonnegative and less than `b`. For example, `divmod(-1, 60)` gives `(-1, 59)`. This places the value one second before zero in the preceding minute.

Real operands may include floats. `divmod(3.5, 1.5)` has quotient 2 and remainder 0.5. Complex operands raise `TypeError`.

<a id="api-eval"></a>

`eval(expression[, globals[, locals]])`

Parse an expression string and return its value. Use `exec` for statements.

The input is Python source. Arithmetic, name lookup and function calls have their usual effects. `eval("2 + 3")` returns 5. An assignment such as `"x = 3"` is a statement and raises `SyntaxError` here. For numeric input, `int` and `float` accept numeric text without executing arbitrary expressions.

If supplied, the `globals` dictionary provides global names. Omitting `locals` makes it serve as the local namespace too. With two dictionaries, lookup starts in `locals`. For example, `eval("v+1", {"v": 4}, {"v": 7})` returns 8. The choice of namespaces applies to this evaluation. See [Expression input](python-toplevel.en.md#section-4).

<a id="api-exec"></a>

`exec(source[, globals[, locals]])`

Execute statements in the string on the calculator and return `None`.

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

The empty call gives `0.0`. An invalid numeric string such as `"12 cm"` raises `ValueError`. A floating-point representation has finite precision. Converting an integer to a float and back can lose low digits for large values. Keep counts as integers until a calculation requires division.

On fx-9860GIII OS 3.50 the strings `"inf"`, `"-inf"` and `"nan"` are also accepted. A decimal input outside the floating-point range, such as `"1e400"`, can produce positive infinity. For a real number in a prescribed range, use `lo <= x <= hi` after conversion. With finite bounds this condition also excludes infinities and NaN.

<a id="section-2"></a>

## G to M

<a id="api-getattr"></a>

`getattr(obj, name[, default])`

Fetch the attribute named by the string name. A missing attribute returns the supplied default or raises `AttributeError`.

A default applies only to the lookup. For example, `f = getattr(math, "sqrt", None)` retrieves a function if present. A subsequent `f(-1)` still raises `ValueError`. To distinguish an absent attribute from an attribute whose value is `None`, pass a unique `object()` as the default.

<a id="api-globals"></a>

`globals()`

Return the dictionary of the current module's global namespace.

The mapping belongs to the module in which the running function was defined. A module imported under an alias keeps its own global dictionary. Inside a function, local parameters are separate from entries with the same names in this mapping.

Inside a function, `globals()["rate"]` retrieves the module's `rate` even if the function has a parameter of the same name. When binding a new name in the module, an explicit [global](python-04-scope.en.md#section-3) declaration makes the target of the assignment apparent in the source.

<a id="api-hasattr"></a>

`hasattr(obj, name)`

Test whether obj has the named attribute.

The attribute name is a string. For dictionary entries use membership testing instead. With `d = {"x": 7}`, `"x" in d` is true while `hasattr(d, "x")` is false.

<a id="api-hash"></a>

`hash(obj)`

Return the hash of obj. Unhashable objects such as lists raise `TypeError`.

Equal keys must return equal hashes. Two unequal keys may also produce the same integer, so equality still decides whether they designate a single entry. For coordinate pairs use a tuple of integers as the key, retaining both coordinates.

<a id="api-hex"></a>

`hex(n)`

Return the hexadecimal representation of n with a `0x` prefix.

`hex(31)` gives `"0x1f"`. Parsing the result with `int(text, 0)` recognizes the prefix and recovers the integer. For a negative input the sign precedes the prefix.

<a id="api-id"></a>

`id(obj)`

Return an integer identity unique during the lifetime of obj.

Two references to the same live object have equal identities. A new object may reuse an identity after the previous object is gone. Use `is` to compare two current references and a separate run number to identify saved measurements.

<a id="api-input"></a>

`input([prompt])`

Write the optional prompt, read a line and return a string without the final newline. Use `int(input())` to read an integer.

Submitting a line with no characters returns `""`. Test for that value before conversion when an empty line ends a data set. The string `"0"` is nonempty. Pressing [[key:EXE]] after typing it supplies an ordinary reading of zero once converted.

The prompt box on the fx-9860GIII 3.50 shows up to 16 characters. A longer prompt is shortened to the first 15 followed by `~`. Use a short prompt containing the unit and print longer directions first.

<a id="api-int"></a>

`int()`

Return the integer `0`.

`int(x[, base])`

Truncate floats towards zero. Parse strings in the given base, decimal by default. `int("1f", 16)` returns 31. Invalid digits raise `ValueError`.

With no argument the result is zero. A base of zero selects the radix from the string prefix. Supply the base by position. On OS 3.50 the call `int("ff", base=16)` raises `TypeError`.

```python
print(int("0b1011", 0))   # 11
print(int("ff", 16))      # 255
print(int(-2.9))          # -2
```

Leading and trailing whitespace and a single sign before the digits are permitted. The call `int("  +7  ")` returns 7. A decimal point in `"7.0"` or a digit separator in `"1_000"` raises `ValueError`. With base zero, `int("0x10", 0)` gives 16. Supplying a base for an argument that is already numeric, as in `int(9, 2)`, raises `TypeError`.

<a id="api-isinstance"></a>

`isinstance(obj, classinfo)`

Test whether obj is an instance of the class or one of its subclasses.

A tuple of classes tests alternatives. For example, `isinstance(3, (int, float))` is true. This check is useful before a calculation that accepts either representation. A numeric string still needs conversion.

<a id="api-issubclass"></a>

`issubclass(cls, classinfo)`

Test whether cls is the given class or a subclass.

Pass the class itself as the first argument. `issubclass(IndexError, LookupError)` is true. The same inheritance relation lets `except LookupError` handle an out-of-range list index.

<a id="api-iter"></a>

`iter(iterable)`

Obtain an iterator. Applying this to an iterator does not rewind it.

Each call on a list creates an independent cursor. An iterator obtained from a generator shares the generator's current position. Use `next` for one item, or pass the iterator to `list` to collect all remaining items.

The two-argument form `iter(callable, sentinel)` raises `TypeError` on the calculator. To read up to a sentinel, call the function in a loop and `break` on the terminating value.

<a id="api-len"></a>

`len(obj)`

Return the number of items. A generator has no predetermined length.

Calling `len` on a generator raises `TypeError`. Counting an iterator with `sum(1 for x in it)` consumes its remaining items. For a dictionary, length counts distinct keys. For a two-dimensional list, it counts rows.

<a id="api-list"></a>

`list([iterable])`

Construct a new list in iteration order. Passing a list produces a shallow copy.

Without arguments the result is empty. `list("AB")` yields `["A", "B"]` and `list(b"AB")` yields `[65, 66]`. When the input is a generator, construction runs it to exhaustion and stores every result.

<a id="api-locals"></a>

`locals()`

Return the interpreter's current dictionary for local name lookup. Mutating the dictionary does not rebind an ordinary function's local variables.

At module level `locals() is globals()` is true. In a class body the dictionary includes class attributes defined so far. In an ordinary module-level function on fx-9860GIII OS 3.50, `locals()` returns the module dictionary. The function's parameters and local variables do not appear as entries.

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

Return an iterator applying function to successive items from each input.

The function receives one item from each input per call. Evaluation stops at the shortest input. Invalid conversions occur when the result is requested, so put the handler around iteration if a conversion may fail.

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

For empty input the default is returned without applying `key`. Thus `max([], key=abs, default=-3)` gives −3. On OS 3.50, `max([1, 2], key=None)` attempts to call `None` and raises `TypeError`. Omit `key` to compare the items themselves.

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

Return the next item. Exhaustion raises `StopIteration`. This implementation rejects a second, default argument.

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

Create a new instance of the base class object.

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

For example, `oct(64)` gives `"0o100"`. The prefix contains a zero followed by the letter o. Use `int("100", 8)` to read octal digits without a prefix.

<a id="api-open"></a>

`open(name[, mode])`

On these calculators, `open("missing.txt")` returns `None`. The call supplies no stream on which to invoke `read` or `write`. Calling such a method on the result raises `AttributeError`. Load a sibling source module with [import](python-10-modules.en.md). For a fixed data set, put a list or tuple assignment in that module and access the exported value by name.

On fx-9860GIII OS 3.50 both `open("A.py")` and `open("A.py", "r")` return `None` even while `A.py` itself is running. The function therefore cannot determine file existence, and `with open(...) as f:` has no context manager to enter. For keyboard input see [input](python-11-builtins.en.md#api-input). For fixed data see [obtaining a data set from a file](python-tio.en.md#section-4).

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

Convert objects to text, writing sep between items and end after the last item. With no objects, write only end.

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

Return a printable representation. Strings retain delimiting quotes and escapes.

`print(repr("a\nb"))` shows the escape sequence on one line. `print("a\nb")` sends an actual newline between the letters. Use `repr` to find unexpected tabs, line breaks or spaces when comparing input.

<a id="api-round"></a>

`round(number[, ndigits])`

Round to the requested decimal place. Omitting ndigits gives a nearest integer. Floating-point approximations may affect rounding.

On OS 3.50 an integer input retains its value even with negative `ndigits`. For example, `round(25, -1)` gives 25, while `round(25.0, -1)` gives 20.0. For a nonnegative count that must round up at a half, the integer expression `(n + 5) // 10 * 10` gives the nearest multiple of ten with that rule.

Exactly halfway between integers, the even integer is selected. Thus `round(2.5)` is 2 and `round(3.5)` is 4. Use `"{:.2f}".format(x)` for a label with two decimal places. The number of digits requested for rounding does not fix the number of zeros printed.

Numeric rounding and text formatting can give different results at a midpoint. On fx-9860GIII OS 3.50, `round(1.25, 1)` gives the float `1.2` and `"{:.1f}".format(1.25)` gives the text `"1.3"`. Likewise `round(-2.5)` gives −2 while `"{:.0f}".format(-2.5)` gives `"-3"`. When the display and later calculations must agree, first compute the required numeric value, then format that result.

<a id="section-4"></a>

## S to Z

<a id="api-set"></a>

`set([iterable])`

Construct a set of distinct hashable elements.

The empty call returns an empty set. The empty display `{}` denotes a dictionary. To list the distinct integer readings in ascending order use `sorted(set(values))`. Inserting a list into a set raises `TypeError`.

<a id="api-setattr"></a>

`setattr(obj, name, value)`

Assign value to the attribute named by the string name.

The operation returns `None`. For a writable attribute, `setattr(point, "x", 4)` has the effect of `point.x = 4`. To change a dictionary entry with string key `"x"` use `d["x"] = 4`.

<a id="api-slice"></a>

`slice`

The built-in type for slice keys. On OS 3.50 and 3.71, calling `slice(3)`, `slice(1, 3)` or `slice(1, 3, 2)` raises `TypeError`. Use [slice notation](python-05-expressions.en.md#section-2) directly, as in `items[1:3]`.

<a id="api-sorted"></a>

`sorted(iterable, *, key=None, reverse=False)`

Return a new sorted list. A key function supplies comparison values. A true reverse flag requests descending order.

Supply `key` and `reverse` by keyword. Passing a second positional argument, as in `sorted([2, 1], None)`, raises `TypeError`. A descending sort of two integers can be written `sorted([1, 2], reverse=True)`.

The source can be any iterable. A list argument retains its order. An iterator is consumed. To order two-field records by the second field and resolve ties by the first, supply `key=lambda row: (row[1], row[0])`. The original records appear in the output.

Sorting on fx-9860GIII OS 3.50 is unstable. Items with equal keys can exchange positions. For instance, `sorted([2, -2], key=abs)` gives `[-2, 2]`. To keep records with the same key in their original order, append an increasing index to each comparison key.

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

Interpret bytes as text using the specified encoding. The result of `str(b"AB", "utf-8")` is `"AB"`. Without an encoding, `str(b"AB")` includes the literal prefix and quotes in the representation.

<a id="api-sum"></a>

`sum(iterable[, start])`

Accumulate items by addition starting at start, which defaults to 0. Empty input returns the initial value.

For a running balance use `sum([3, -2, 4], 10)`, which gives 15. For large generated inputs, `sum(x*x for x in values)` accumulates terms as they are generated. Joining a sequence of strings uses `str.join`.

Supply `start` as the second positional argument. On fx-9860GIII OS 3.50, `sum([], 5)` returns 5 directly and `sum([], start=5)` raises `TypeError`. An initial value of `0.0` selects floating-point addition from the first term of an integer sequence.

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

Return an iterator yielding tuples of corresponding items. Stop at the shortest input.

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
