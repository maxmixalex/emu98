# 3. Data model

[CASIO Python](python.en.md) » 3. Data model　|　[previous](python-02-lexical.en.md)　|　[next](python-04-scope.en.md)

## 3.1. Objects, values and types

Every object has an identity, a type and a value. Identity is fixed during its lifetime. `is` compares identities and `==` compares values. Rebinding a name leaves the object formerly bound to it unchanged.

```python
a = [2]
b = a
c = a[:]
a[0] = 3
print(a is b, a == c)  # True False
```

## 3.2. The standard type hierarchy

`None` is returned by functions that produce no explicit result. The Boolean values are `True` and `False`. Integers support exact integer arithmetic. Floats have finite precision. Complex numbers have real and imaginary parts.

Sequences are indexed by position. Strings, bytes, tuples and ranges are immutable. Lists are mutable. A tuple fixes its references but may refer to mutable objects. Mappings retrieve values by key. Sets hold distinct hashable elements and do not support positional indexing.

## 3.3. Containers and references

Sequence repetition copies references. When repeated rows share a list, modifying a cell is visible through every reference to its row. To obtain independent rows, construct a new list on each iteration.

```python
a = [[0] * 2] * 3
b = [[0] * 2 for i in range(3)]
a[0][1] = b[0][1] = 5
print(a[2][1], b[2][1])  # 5 0
```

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

[CASIO Python](python.en.md) » 3. Data model　|　[previous](python-02-lexical.en.md)　|　[next](python-04-scope.en.md)
