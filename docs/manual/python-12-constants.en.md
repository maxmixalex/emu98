# Built-in constants

The interpreter recognizes `False`, `True` and `None` directly. These names are case-sensitive and cannot be reassigned. The lowercase names `false` and `none` are ordinary identifiers. Reading one without a binding raises `NameError`.

<a id="section-1"></a>

## Truth values

<a id="api-False"></a>

`False`

The false value of type [bool](python-11-builtins.en.md#api-bool). The comparison `3 < 2`, the membership test `7 in []` and the expression `not True` all produce this object. Its integer conversion gives zero.

<a id="api-True"></a>

`True`

The true value of type `bool`. Its integer conversion gives one. Adding comparison results counts the items that satisfy a condition.

```python
values = [1010, 945, 1020, 970]
inside = sum(950 <= x <= 1050 for x in values)
print(inside)             # 3
print(inside == len(values))  # False
```

The Boolean operators `and` and `or` can return objects of other types. Use `bool` for an explicit truth value. For instance, `[] or 4` gives the integer 4 and `bool([] or 4)` gives `True`.

<a id="section-2"></a>

## Absence of a value

<a id="api-None"></a>

`None`

An object commonly used to represent the absence of a value. `None` is the sole instance of its type. A function returns it upon reaching the end of its body or executing a `return` without an expression. Its truth value is false. Test with `is None` to distinguish a missing result from zero.

```python
def locate(values, target):
    for i in range(len(values)):
        if values[i] == target:
            return i

for target in (4, 7):
    pos = locate([4, 5], target)
    if pos is None:
        print("missing")
    else:
        print(pos)
```

The output is `0` followed by `missing`. A test of `if not pos:` would treat index zero as absent too. A container may also hold `None` as a regular item. To distinguish a missing key from a stored `None`, test `key in d` or supply a distinct default object to [dict.get](python-12-methods.en.md#api-dict.get).

Omission of an argument can denote a different request from supplying `None`. For example, a lookup may allow `None` as a fallback for an absent key but raise an exception if no fallback is given. A distinct object for the omitted argument preserves both meanings.

```python
missing = object()

def lookup(table, key, fallback=missing):
    if fallback is missing:
        return table[key]
    return table.get(key, fallback)

table = {"zero": 0}
print(lookup(table, "zero", None))  # 0
print(lookup(table, "one", None))   # None
```

Omitting the third argument of the second call would select subscription and raise `KeyError`. Testing the identity of `missing` avoids reserving a special numeric value that may occur in the data.

<a id="section-3"></a>

## Other constants

<a id="api-Ellipsis"></a>

`Ellipsis`

The literal `...` designates this object. `... is Ellipsis` is true. A standalone ellipsis is an expression statement. In a [stub](python-16-types.en.md#section-4) it marks a body supplied elsewhere. A regular function whose body contains only `...` reaches the end and returns `None`.

<a id="api-__debug__"></a>

`__debug__`

This constant is `True`. An assignment to it raises `SyntaxError`. The interpreter evaluates the test expression of an [assert](python-06-statements.en.md#section-5) statement.

**Difference from desktop Python**　The calculator does not define `NotImplemented`. A reference to that name raises `NameError`. The [exception class](python-12-types-exceptions.en.md#api-NotImplementedError) `NotImplementedError` can be raised with `raise` and caught with `except`.
