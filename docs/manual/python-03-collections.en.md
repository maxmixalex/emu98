# 3. Data model

<a id="section-1"></a>

## 3.1. Objects, values and types

Objects are Python’s abstraction for data. All data in a Python program is represented by objects or relations between objects.

Every object has an identity, a type and a value. Identity never changes after creation. The `is` operator compares identities and [`id()`](python-11-builtins.en.md#api-id) returns an integer representing an identity. An object’s type determines its operations and possible values. The built-in function [`type()`](python-11-builtins.en.md#api-type) returns the type, which is itself an object.

The type also determines whether the value can change. Objects whose values can change are mutable. Those whose values are fixed at creation are immutable. The mutability of a container concerns the identities of the objects it directly references.

```python
a = [2]
b = a
c = a[:]
a[0] = 3
print(a is b, a == c)  # True False
```

Identity and equality answer different questions for mutable values. Two lists created by separate displays start with distinct identities even if their items compare equal. Use `is None` to check an absent result and `== 0` to check a numeric value. Equal numbers need not be the same object.

<a id="section-2"></a>

## 3.2. The standard type hierarchy

[`None`](python-12-constants.en.md#api-None) is returned by functions that produce no explicit result. The Boolean values are [`True`](python-12-constants.en.md#api-True) and [`False`](python-12-constants.en.md#api-False). Integers support exact integer arithmetic. Floats have finite precision. Complex numbers have real and imaginary parts.

**Sequences**　A sequence is a finite ordered collection indexed by nonnegative integers. A sequence of length `n` has indices from `0` to `n-1`. A negative index is interpreted by adding the length, so `a[-2]` and `a[n-2]` select the same item. Strings, bytes, tuples and ranges are immutable. Lists are mutable.

In MicroPython, indexing a string returns a string of length one. Each character occupies one byte, with an ordinal between 0 and 255.

**Mappings**　`a[k]` selects the item with key `k` in a mapping `a`. A subscription can be an expression or the target of assignment or [`del`](python-06-statements.en.md#section-3). The built-in mapping type is [`dict`](python-11-builtins.en.md#api-dict).

**Sets**　A set contains distinct hashable objects and has no positional indices. Sets support iteration, membership tests, intersection, union, difference and symmetric difference.

| Object | Meaning of `x in obj` | Result of `obj[0]` |
| --- | --- | --- |
| `"ab"` | Substring search | `"a"` |
| `b"ab"` | Search binary data | `97` |
| `[4, 5]` | Compare against each element | `4` |
| `{0: "a"}` | Test keys | `"a"` |
| `{4, 5}` | Test set membership | `TypeError` |

**Callable objects**　Functions, classes, bound methods and instances defining `__call__` can all be called. If a function body contains [`yield`](python-06-statements.en.md#section-6), a call first creates a generator. Execution of the body is deferred until iteration starts. Calling a class normally creates and initializes an instance.

**Modules**　Each module has its own global namespace. Passing a module to a function binds the parameter to the same module object. `module.name` reads an attribute of the module. See [The import system](python-10-modules.en.md).

<a id="section-3"></a>

## 3.3. Containers and references

Sequence repetition copies references. When repeated rows share a list, modifying a cell is visible through every reference to its row. To obtain independent rows, construct a new list on each iteration.

```python
a = [[0] * 2] * 3
b = [[0] * 2 for i in range(3)]
a[0][1] = b[0][1] = 5
print(a[2][1], b[2][1])  # 5 0
```

A tuple prevents replacement of its slots. Calling a method on an item can still change the item. Copying just the containing list also leaves references to the original rows in place.

```python
rows = [[1], [2]]
shallow = rows[:]
separate = [r[:] for r in rows]
pair = (rows[0], rows[1])
pair[0].append(3)
print(shallow[0], separate[0])  # [1, 3] [1]
print(rows[0] is pair[0])       # True
```

The row copies in `separate` isolate changes to row length and to individual slots. If a row itself contains a mutable element, that element remains shared at the next level.

<a id="section-4"></a>

## 3.4. Instances and special methods

Calling a class constructs an instance. The initializer `__init__` receives the new instance and the supplied arguments. An ordinary method retrieved through an instance binds that instance as its first argument. `len(x)` and `x[i]` use the length and subscription operations defined by the type.

```python
class Row:
    def __init__(self, data):
        self.data = data
    def __len__(self):
        return len(self.data)
    def __getitem__(self, i):
        return self.data[i]

row = Row([4, 9])
print(len(row), row[1])  # 2 9
```

**See also** [Built-in types](python-12-methods.en.md) for container operations and [Execution model](python-04-scope.en.md) for the scope of names.

Reading `row.data` retrieves the attribute assigned by the initializer. Reading `row.__getitem__` instead retrieves a bound method. Saving that method preserves the receiver, so `get = row.__getitem__` followed by `get(1)` still operates on `row`. An attribute lookup that finds no matching instance or class attribute normally raises [`AttributeError`](python-12-types-exceptions.en.md#api-AttributeError).

Special methods associate built-in syntax with operations defined by a type. In this table `obj` stands for an instance. A call may take any number of arguments. The `key` in a subscription can be an integer or another kind of mapping key.

| Operation | Method on the class | Result or effect |
| --- | --- | --- |
| `str(obj)` | `__str__(self)` | String for display |
| `repr(obj)` | `__repr__(self)` | Representation of the object |
| `bool(obj)` | `__bool__(self)` | Truth value |
| `len(obj)` | `__len__(self)` | Nonnegative length |
| `obj[key]` | `__getitem__(self, key)` | Value for a key |
| `x in obj` | `__contains__(self, x)` | Membership |
| `obj(x)` | `__call__(self, x)` | Result of a call |
| `obj == x` | `__eq__(self, x)` | Equality comparison |
| `obj < x` | `__lt__(self, x)` | Ordering comparison |
| `obj + x` | `__add__(self, x)` | Sum |

```python
class Band:
    def __init__(self, lo, hi):
        self.lo = lo
        self.hi = hi
    def __contains__(self, x):
        return self.lo <= x <= self.hi
    def __call__(self, x):
        return min(self.hi, max(self.lo, x))
    def __repr__(self):
        return "Band({}, {})".format(self.lo, self.hi)

b = Band(950, 1050)
print(repr(b))         # Band(950, 1050)
print(945 in b)        # False
print(b(945), b(980))  # 950 980
```

Both operations share the same bounds. Membership tests a reading, whereas a call returns the nearest value inside the interval. In `b(945)` the interpreter supplies `self` and the caller supplies only `x`.

<a id="section-5"></a>

## 3.5. Hashable objects

Dictionary keys and set elements must be hashable. A key’s hash must remain stable throughout its lifetime. Equal keys must have equal hashes. A list can change in place and cannot serve as a key. A pair of integers in a tuple can represent a fixed coordinate.

```python
counts = {}
for point in [(1, 2), (1, 3), (1, 2)]:
    counts[point] = counts.get(point, 0) + 1
print(counts[(1, 2)])  # 2
```

A hash narrows the choice of candidate keys. Equality determines whether two of them denote the same entry. For instance, `1` and `1.0` compare equal. When used in two successive assignments to a dictionary, the second replaces the first entry. If keys must also distinguish the source of a reading, pair its source with its value.

```python
counts = {1: "first"}
counts[1.0] = "second"
print(len(counts), counts[1])
by_source = {("A", 1): 8, ("B", 1): 7}
print(by_source["B", 1])
```

The first line prints `1 second`. The two keys in the second dictionary differ in their first component and occupy separate entries. A comma between the subscript expressions makes a single tuple key. See [expression lists](python-05-expressions.en.md#section-9).

<a id="section-6"></a>

## 3.6. Iteration protocol

The call `iter(obj)` obtains an iterator. Each `next(it)` consumes a value. Exhaustion raises [`StopIteration`](python-12-types-exceptions.en.md#api-StopIteration). A list can provide fresh iterators repeatedly. A shared iterator has a single current position.

```python
values = [4, 5, 6]
it = iter(values)
print(next(it))    # 4
print(list(it))    # [5, 6]
print(list(it))    # []
print(values)      # [4, 5, 6]
```

A consumer may stop before exhaustion. For example, `any(it)` returns as soon as it reads a true item. The next consumer starts after that item. This behavior also applies when a loop exits through [`break`](python-06-statements.en.md#section-7). Creating another reference to the same iterator shares that progress.

<a id="section-7"></a>

## 3.7. Object lifetime

The statement `del x` removes a binding. An object held by a list, dictionary, local variable or closure remains reachable. Losing the last reference does not guarantee immediate memory reclamation. See [reducing peak memory](python-memory.en.md) for allocation failures.

An object may outlive the call that constructed it. Returning a bound method keeps its receiver alive. Returning a suspended generator also preserves the local objects needed on its next resumption. For storage use, the ability to reach a large table from a live object often matters more than the line at which it was created. See [reducing peak memory](python-memory.en.md).

<a id="section-8"></a>

## 3.8. User-defined iterators

A user-defined iterable can supply an iterator through `__iter__`. An iterator’s own `__iter__` returns itself. Each call to `__next__` either returns the next item or raises [`StopIteration`](python-12-types-exceptions.en.md#api-StopIteration). Once exhaustion has been reported, further requests should also report exhaustion.

```python
class Countdown:
    def __init__(self, n):
        self.n = n
    def __iter__(self):
        return self
    def __next__(self):
        if self.n <= 0:
            raise StopIteration
        n = self.n
        self.n -= 1
        return n

it = Countdown(3)
print(iter(it) is it)  # True
print(next(it))        # 3
print(list(it))        # [2, 1]
print(list(it))        # []
```

For a fresh count at the start of every [`for`](python-07-flow.en.md#section-2) loop, store the initial value on a separate object whose `__iter__` constructs a new `Countdown` each time. Two loops can also make independent calls to one [generator function](python-08-functions.en.md#section-6) to obtain distinct iterators.

<a id="section-9"></a>

## 3.9. Operand order in numeric operations

In `__add__` the instance is the left operand and the second argument receives the right operand. The method determines the result type. The example treats an integer as an increment in milliseconds and returns a new instant, leaving the original unchanged.

```python
class Instant:
    def __init__(self, ms):
        self.ms = ms
    def __add__(self, delta):
        return Instant(self.ms + delta)
    def __radd__(self, delta):
        return self + delta

start = Instant(900)
end = start + 25
print(start.ms, end.ms)  # 900 925
```

The reverse expression `25 + start` raises [`TypeError`](python-12-types-exceptions.en.md#api-TypeError). Addition on the calculator does not fall back to the right operand’s `__radd__` method.
