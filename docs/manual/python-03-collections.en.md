# 3. Data model

<a id="section-1"></a>

## 3.1. Objects, values and types

Every object has an identity, a type and a value. Identity is fixed during its lifetime. `is` compares identities and `==` compares values. Rebinding a name leaves the object formerly bound to it unchanged.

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

`None` is returned by functions that produce no explicit result. The Boolean values are `True` and `False`. Integers support exact integer arithmetic. Floats have finite precision. Complex numbers have real and imaginary parts.

Sequences are indexed by position. Strings, bytes, tuples and ranges are immutable. Lists are mutable. A tuple fixes its references but may refer to mutable objects. Mappings retrieve values by key. Sets hold distinct hashable elements and do not support positional indexing.

| Object | Meaning of `x in obj` | Result of `obj[0]` |
| --- | --- | --- |
| `"ab"` | Substring search | `"a"` |
| `b"ab"` | Search binary data | `97` |
| `[4, 5]` | Compare against each element | `4` |
| `{0: "a"}` | Test keys | `"a"` |
| `{4, 5}` | Test set membership | `TypeError` |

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

Reading `row.data` retrieves the attribute assigned by the initializer. Reading `row.__getitem__` instead retrieves a bound method. Saving that method preserves the receiver, so `get = row.__getitem__` followed by `get(1)` still operates on `row`. An attribute lookup that finds no matching instance or class attribute normally raises `AttributeError`.

<a id="section-5"></a>

## 3.5. Hashable objects

Dictionary keys and set elements must be hashable. A key’s hash must remain stable throughout its lifetime. Equal keys must have equal hashes. A list can change in place and cannot serve as a key. A pair of integers in a tuple can represent a fixed coordinate.

```python
counts = {}
for point in [(1, 2), (1, 3), (1, 2)]:
    counts[point] = counts.get(point, 0) + 1
print(counts[(1, 2)])  # 2
```

<a id="section-6"></a>

## 3.6. Iteration protocol

The call `iter(obj)` obtains an iterator. Each `next(it)` consumes a value. Exhaustion raises `StopIteration`. A list can provide fresh iterators repeatedly. A shared iterator has a single current position.

```python
values = [4, 5, 6]
it = iter(values)
print(next(it))    # 4
print(list(it))    # [5, 6]
print(list(it))    # []
print(values)      # [4, 5, 6]
```

A consumer may stop before exhaustion. For example, `any(it)` returns as soon as it reads a true item. The next consumer starts after that item. This behavior also applies when a loop exits through `break`. Creating another reference to the same iterator shares that progress.

<a id="section-7"></a>

## 3.7. Object lifetime

The statement `del x` removes a binding. An object held by a list, dictionary, local variable or closure remains reachable. Losing the last reference does not guarantee immediate memory reclamation. See [reducing peak memory](python-memory.en.md) for allocation failures.
