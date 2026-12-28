# Built-in types

[CASIO Python](python.en.md) » Built-in types　|　[previous](python-11-builtins.en.md)　|　[next](python-12-types-exceptions.en.md)

## Truth value testing

`None`, `False`, numeric zero and empty standard containers are false. Nonempty containers are true even when all their elements are false. Thus `bool([0])` is `True`. See [Expressions](python-05-expressions.en.md) for the results of Boolean operations.

## Sequence types

For lists, tuples, strings and bytes, `s[i]` retrieves an item and `s[i:j]` a subsequence starting at i and ending before j. Slice bounds are clipped. An out-of-range single index raises `IndexError`. Use `+` for concatenation and `*` for repetition.

Slice behavior depends on the sequence type. Each example below uses a sequence of length four.

| Type | `s[1:3]` | `s[::-1]` | `s[::2]` |
| --- | --- | --- | --- |
| `[0, 1, 2, 3]` | `[1, 2]` | `[3, 2, 1, 0]` | `[0, 2]` |
| `"abcd"` | `"bc"` | `NotImplementedError` | `NotImplementedError` |
| `b"abcd"` | `b"bc"` | `NotImplementedError` | `NotImplementedError` |
| `(0, 1, 2, 3)` | `(1, 2)` | `NotImplementedError` | `NotImplementedError` |

`s.count(x)`

Count items equal to x in a list or tuple.

`s.index(x)`

Return the first index whose item equals x. Raise `ValueError` if absent.

## Lists

`list.append(x)`

Append x as a single item.

`list.extend(iterable)`

Append each item from iterable in order.

`list.insert(i, x)`

Insert x before the item at index i.

`list.remove(x)`

Remove the first occurrence of x. Raise `ValueError` if absent.

`list.pop([i])`

Remove and return item i, the last by default. An empty list or invalid index raises `IndexError`.

`list.clear()`

Remove all items. Other references to the list see the change.

`list.copy()`

Return a shallow copy, equivalent to `a[:]`.

`list.reverse()`

Reverse the items in place and return `None`.

`list.sort(key=None, reverse=False)`

Sort in place and return `None`. Use [sorted](python-11-builtins.en.md) to retain the original order.

```python
a = [3, 1]
a.append([2, 4])
print(a.pop())  # [2, 4]
a.extend([2, 4])
a.sort()
print(a)        # [1, 2, 3, 4]
```

## Mapping types

A dictionary associates hashable keys with values. `d[k]` raises `KeyError` for a missing key. Iteration yields keys.

`dict.get(key[, default])`

Return the value, or default (initially `None`) without inserting a key.

`dict.setdefault(key[, default])`

Insert the default if absent and return the resulting value.

`dict.pop(key[, default])`

Remove and return the value. A missing key with no default raises `KeyError`.

`dict.popitem()`

Remove and return a key-value pair. An empty dictionary raises `KeyError`.

`dict.keys()`

`dict.values()`

`dict.items()`

Return views of keys, values or pairs. Avoid inserting and deleting keys during iteration.

`dict.fromkeys(iterable[, value])`

Create a dictionary whose keys come from iterable and share a single value.

`dict.update(other)`

Insert pairs from another mapping or iterable, replacing existing values.

`dict.copy()`

`dict.clear()`

Return a shallow copy or remove all items, respectively.

```python
counts = {}
for c in "abba":
    counts[c] = counts.get(c, 0) + 1
print(counts["a"])  # 2
```

## Set types

`set.add(x)`

`set.discard(x)`

`set.remove(x)`

`add` inserts an element. `discard` and `remove` delete one. Only the latter raises `KeyError` for a missing element.

`set.pop()`

Remove and return an arbitrary element. An empty set raises `KeyError`.

`set.isdisjoint(other)`

`set.issubset(other)`

`set.issuperset(other)`

Test for an empty intersection, a subset or a superset, respectively.

`set.union(other)`

`set.intersection(other)`

`set.difference(other)`

`set.symmetric_difference(other)`

Return a new set with elements in either set, both, the first only or exactly one, respectively.

`set.update(other)`

`set.intersection_update(other)`

`set.difference_update(other)`

`set.symmetric_difference_update(other)`

Update the set in place with the union, intersection, difference or symmetric difference.

`set.copy()`

`set.clear()`

Return a shallow copy or remove all elements, respectively.

## Text sequence type

Strings are immutable. Methods that return text leave the receiver unchanged. Indexing bytes gives an integer, while indexing text gives a one-character string.

`str.find(sub[, start[, end]])`

`str.rfind(sub[, start[, end]])`

Return the lowest or highest starting index in the given bounds, or −1 if absent.

`str.index(sub)`

`str.rindex(sub)`

Like `find` and `rfind` but raise `ValueError` on failure.

`str.count(sub)`

Count non-overlapping matches.

`str.startswith(prefix)`

`str.endswith(suffix)`

Test whether the beginning or end matches.

`str.split([sep[, maxsplit]])`

`str.rsplit([sep[, maxsplit]])`

Split from the left or right, returning a list. Omitting sep splits on runs of whitespace.

`str.join(iterable)`

Join strings using the receiver as separator. A non-string item raises `TypeError`.

`str.strip([chars])`

`str.lstrip([chars])`

`str.rstrip([chars])`

Strip members of chars from both ends, the left or the right. Whitespace is the default.

`str.replace(old, new[, count])`

Replace non-overlapping occurrences of old with new up to count times.

`str.lower()`

`str.upper()`

Return a lowercase or uppercase copy.

`str.isalpha()`

`str.isdigit()`

`str.isspace()`

Test for nonempty strings consisting only of letters, digits or whitespace, respectively.

`str.islower()`

`str.isupper()`

Test that all cased characters are lower or upper case, with at least one such character.

`str.format(*args)`

Substitute arguments for replacement fields. Double braces denote literal braces.

```python
fields = "  2,5,9  ".strip().split(",")
print("-".join(fields))          # 2-5-9
print("n={}".format(len(fields)))  # n=3
```

[CASIO Python](python.en.md) » Built-in types　|　[previous](python-11-builtins.en.md)　|　[next](python-12-types-exceptions.en.md)
