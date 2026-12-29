# Built-in types

<a id="section-1"></a>

## Truth value testing

`None`, `False`, numeric zero and empty standard containers are false. Nonempty containers are true even when all their elements are false. Thus `bool([0])` is `True`. See [Expressions](python-05-expressions.en.md) for the results of Boolean operations.

A truth test examines the container itself. To inspect its contents, use [all](python-11-builtins.en.md#api-all) or [any](python-11-builtins.en.md#api-any). A nonempty container can still fail both a condition on every item and a condition on any item.

| `s` | `bool(s)` | `all(s)` | `any(s)` |
| --- | --- | --- | --- |
| `[]` | `False` | `True` | `False` |
| `[0]` | `True` | `False` | `False` |
| `[0, 1]` | `True` | `False` | `True` |
| `[1, 2]` | `True` | `True` | `True` |

For a mapping, iteration yields keys. To check the truth of any stored value, write `any(d.values())`. A key equal to zero is false even when its associated value is nonzero.

<a id="section-2"></a>

## Sequence types

For lists, tuples, strings and bytes, `s[i]` retrieves an item and `s[i:j]` a subsequence starting at i and ending before j. Slice bounds are clipped. An out-of-range single index raises `IndexError`. Use `+` for concatenation and `*` for repetition.

Slice behavior depends on the sequence type. Each example below uses a sequence of length four.

| Type | `s[1:3]` | `s[::-1]` | `s[::2]` |
| --- | --- | --- | --- |
| `[0, 1, 2, 3]` | `[1, 2]` | `[3, 2, 1, 0]` | `[0, 2]` |
| `"abcd"` | `"bc"` | `NotImplementedError` | `NotImplementedError` |
| `b"abcd"` | `b"bc"` | `NotImplementedError` | `NotImplementedError` |
| `(0, 1, 2, 3)` | `(1, 2)` | `NotImplementedError` | `NotImplementedError` |

In the following two operations `s` stands for either a list or a tuple. A single compared item may itself be a sequence. Equality is tested on each outer item, so `[1, [1], 1].count(1)` returns 2.

<a id="api-s.count"></a>

`s.count(x)`

Count items equal to x in a list or tuple.

<a id="api-list.count"></a>

`list.count(x)`

<a id="api-tuple.count"></a>

`tuple.count(x)`

Return zero if the value is absent. In contrast, membership testing can stop at the first match. Use `x in s` when the number of matches is immaterial.

<a id="api-s.index"></a>

`s.index(x)`

Return the first index whose item equals x. Raise `ValueError` if absent.

<a id="api-list.index"></a>

`list.index(x[, start[, end]])`

<a id="api-tuple.index"></a>

`tuple.index(x[, start[, end]])`

Search the interval beginning at `start` and ending before `end`. Return the position relative to the original sequence. For example, `[4, 2, 4].index(4, 1)` returns 2. Narrowing the search to positions 1 through 1 removes both matches and raises `ValueError`.

<a id="section-3"></a>

## Lists

Mutating a list changes the object seen through every alias. Of the mutating methods below, only `pop` returns an element. The others return `None`. Methods that compare values use equality. Indices start at zero and count backward from the end when negative.

<a id="api-list.append"></a>

`list.append(x)`

Append x as a single item.

Appending a list adds one reference to that list. Its items can still be changed through the original reference. Appending the same mutable row on each pass through a loop creates repeated references to one row. Append `row[:]` to keep a snapshot of the outer row.

<a id="api-list.extend"></a>

`list.extend(iterable)`

Append each item from iterable in order.

Extending `[1]` by `(2, 3)` gives `[1, 2, 3]`. Extending by `"AB"` appends two individual characters. To store a single line of text as one item, use `append`.

<a id="api-list.insert"></a>

`list.insert(i, x)`

Insert x before the item at index i.

Index 0 inserts at the front. An index equal to the current length inserts at the end. Inserting at `-1` places the new item immediately before the former last item of a nonempty list. Later elements shift one position to the right.

<a id="api-list.remove"></a>

`list.remove(x)`

Remove the first occurrence of x. Raise `ValueError` if absent.

For `a = [4, 2, 4]`, `a.remove(4)` leaves `[2, 4]`. To remove by position instead, use `del a[i]` or `a.pop(i)`. Mutating a list while traversing it from left to right can skip an item that has just shifted left.

<a id="api-list.pop"></a>

`list.pop([i])`

Remove and return item i, the last by default. An empty list or invalid index raises `IndexError`.

Pair `append` and `pop()` to use a list as a stack. Test the list before each removal. Removing from the end avoids shifting every remaining item.

```python
stack = []
for value in [3, 7, 2]:
    stack.append(value)
while stack:
    print(stack.pop())  # 2, 7, 3
```

<a id="api-list.clear"></a>

`list.clear()`

Remove all items. Other references to the list see the change.

<a id="api-list.copy"></a>

`list.copy()`

Return a shallow copy, equivalent to `a[:]`.

Changing an entry of the copy leaves the original slot alone. Changing an object stored in both lists affects both. See [containers and references](python-03-collections.en.md#section-3) for copying a list of rows.

<a id="api-list.reverse"></a>

`list.reverse()`

Reverse the items in place and return `None`.

<a id="api-list.sort"></a>

`list.sort(key=None, reverse=False)`

Sort in place and return `None`. Use [sorted](python-11-builtins.en.md) to retain the original order.

Passing `key=abs` orders numbers by magnitude. The keys are compared, while the stored values keep their original signs. For mixed data such as integers and text, define a key that maps all elements to comparable values. To reverse the existing order without comparing elements use `reverse()`.

```python
a = [3, 1]
a.append([2, 4])
print(a.pop())  # [2, 4]
a.extend([2, 4])
a.sort()
print(a)        # [1, 2, 3, 4]
```

<a id="section-4"></a>

## Mapping types

A dictionary associates hashable keys with values. `d[k]` raises `KeyError` for a missing key. Iteration yields keys.

Assigning `d[k] = value` creates an entry or replaces the value for an equal key. The number of entries increases only on insertion. To distinguish an absent entry from one explicitly set to `None`, use `k in d`. The test `if d.get(k):` also fails for a stored zero or empty string.

<a id="api-dict.get"></a>

`dict.get(key[, default])`

Return the value, or default (initially `None`) without inserting a key.

<a id="api-dict.setdefault"></a>

`dict.setdefault(key[, default])`

Insert the default if absent and return the resulting value.

This permits grouping items by a key in one expression. An existing entry keeps its old list. The default expression is evaluated before the call even when its result will be discarded.

```python
groups = {}
for word in ["red", "blue", "rose"]:
    groups.setdefault(word[0], []).append(word)
print(groups["r"])  # ['red', 'rose']
```

<a id="api-dict.pop"></a>

`dict.pop(key[, default])`

Remove and return the value. A missing key with no default raises `KeyError`.

<a id="api-dict.popitem"></a>

`dict.popitem()`

Remove and return a key-value pair. An empty dictionary raises `KeyError`.

Treat the selected pair as arbitrary. To visit keys in a defined order without deleting entries, use `for k in sorted(d):` and look up `d[k]`. With `popitem` the dictionary itself becomes shorter at each successful call.

<a id="api-dict.keys"></a>

`dict.keys()`

<a id="api-dict.values"></a>

`dict.values()`

<a id="api-dict.items"></a>

`dict.items()`

Return views of keys, values or pairs. Avoid inserting and deleting keys during iteration.

Iterate with `for key, value in d.items():` to unpack both components. When removal depends on a value, loop over `list(d)` to retain the initial keys independently of the dictionary.

```python
d = {"a": 0, "b": 2}
for k in list(d):
    if d[k] == 0:
        del d[k]
print(list(d.items()))  # [('b', 2)]
```

<a id="api-dict.fromkeys"></a>

`dict.fromkeys(iterable[, value])`

Create a dictionary whose keys come from iterable and share a single value.

The default value is `None`. With `dict.fromkeys("ab", [])`, appending to the value for `"a"` also changes the list retrieved for `"b"`. To give each key a separate list, create it in the loop body or a dictionary comprehension.

<a id="api-dict.update"></a>

`dict.update(other)`

Insert pairs from another mapping or iterable, replacing existing values.

Return `None`. An existing key absent from the update remains unchanged. A pair sequence may supply a key repeatedly. Its last value remains in the dictionary.

<a id="api-dict.copy"></a>

`dict.copy()`

<a id="api-dict.clear"></a>

`dict.clear()`

Return a shallow copy or remove all items, respectively.

```python
counts = {}
for c in "abba":
    counts[c] = counts.get(c, 0) + 1
print(counts["a"])  # 2
```

<a id="section-5"></a>

## Set types

A set stores one representative of each distinct value. Its elements must be hashable. Iteration order carries no positional meaning. The examples use `sorted` for reproducible output. Methods that add, discard, remove, clear or update elements return `None` when successful.

<a id="api-set.add"></a>

`set.add(x)`

<a id="api-set.discard"></a>

`set.discard(x)`

<a id="api-set.remove"></a>

`set.remove(x)`

`add` inserts an element. `discard` and `remove` delete one. Only the latter raises `KeyError` for a missing element.

Adding an existing value leaves the length unchanged. `discard` is useful for removing all members of an exclusion list when some of them may already be absent. Use `remove` when absence indicates a broken assumption in the program.

<a id="api-set.pop"></a>

`set.pop()`

Remove and return an arbitrary element. An empty set raises `KeyError`.

<a id="api-set.isdisjoint"></a>

`set.isdisjoint(other)`

<a id="api-set.issubset"></a>

`set.issubset(other)`

<a id="api-set.issuperset"></a>

`set.issuperset(other)`

Test for an empty intersection, a subset or a superset, respectively.

A set is both a subset and a superset of itself. The empty set is a subset of every set and disjoint from every set. To test for a proper subset, require both inclusion and a smaller size.

<a id="api-set.union"></a>

`set.union(other)`

<a id="api-set.intersection"></a>

`set.intersection(other)`

<a id="api-set.difference"></a>

`set.difference(other)`

<a id="api-set.symmetric_difference"></a>

`set.symmetric_difference(other)`

Return a new set with elements in either set, both, the first only or exactly one, respectively.

```python
a = {1, 2, 3}
b = {2, 4}
print(sorted(a.union(b)))                 # [1, 2, 3, 4]
print(sorted(a.intersection(b)))          # [2]
print(sorted(a.difference(b)))            # [1, 3]
print(sorted(a.symmetric_difference(b)))  # [1, 3, 4]
```

Swapping the arguments changes the ordinary difference. In this example `b.difference(a)` contains only 4. Symmetric difference includes elements present in just one operand regardless of order.

<a id="api-set.update"></a>

`set.update(other)`

<a id="api-set.intersection_update"></a>

`set.intersection_update(other)`

<a id="api-set.difference_update"></a>

`set.difference_update(other)`

<a id="api-set.symmetric_difference_update"></a>

`set.symmetric_difference_update(other)`

Update the set in place with the union, intersection, difference or symmetric difference.

An alias observes each change. For example, after `b = a` and `a.intersection_update(allowed)`, the name `b` refers to the reduced set. To preserve the original, use `a = a.intersection(allowed)` instead.

<a id="api-set.copy"></a>

`set.copy()`

<a id="api-set.clear"></a>

`set.clear()`

Return a shallow copy or remove all elements, respectively.

<a id="section-6"></a>

## Text sequence type

Strings are immutable. Methods that return text leave the receiver unchanged. Indexing bytes gives an integer, while indexing text gives a one-character string.

<a id="api-str.find"></a>

`str.find(sub[, start[, end]])`

<a id="api-str.rfind"></a>

`str.rfind(sub[, start[, end]])`

Return the lowest or highest starting index in the given bounds, or −1 if absent.

The optional bounds select a region. The reported index still counts from the start of the original string. Compare the result with `-1` or test `>= 0`. In a truth test, a valid index of zero is false and the failure value −1 is true.

```python
name = "run.3.py"
print(name.find("."), name.rfind("."))  # 3 5
print(name.find(".", 4))                # 5
print(name.find("x"))                   # -1
```

<a id="api-str.index"></a>

`str.index(sub[, start[, end]])`

<a id="api-str.rindex"></a>

`str.rindex(sub[, start[, end]])`

Like `find` and `rfind` but raise `ValueError` on failure.

<a id="api-str.count"></a>

`str.count(sub[, start[, end]])`

Count non-overlapping matches.

`"aaaa".count("aa")` is 2. After a match, searching continues beyond its last character. The bounds select the part to examine. For example, `"ababa".count("a", 1, 4)` is 1.

<a id="api-str.startswith"></a>

`str.startswith(prefix[, start])`

<a id="api-str.endswith"></a>

`str.endswith(suffix)`

Test whether the beginning or end matches.

On OS 3.50 `"abc".startswith("b", 1)` returns `True` but `"abc".endswith("c", 1)` raises `NotImplementedError`. Supplying both bounds to either method raises `TypeError`. The slice form works for both tests.

To perform both tests on a selected region, first take a slice. For example, `"run.py"[1:].startswith("un")` is true. Matching is case-sensitive. For an ASCII extension, `name.lower().endswith(".py")` also accepts uppercase letters.

<a id="api-str.split"></a>

`str.split([sep[, maxsplit]])`

<a id="api-str.rsplit"></a>

`str.rsplit([sep[, maxsplit]])`

Split from the left or right, returning a list. Omitting sep splits on runs of whitespace.

An explicit separator preserves empty fields between adjacent separators and at either end. An empty separator raises `ValueError`. A nonnegative split limit bounds the number of cuts, so at most `maxsplit + 1` elements are returned. Splitting from the right keeps the original order in the result.

```python
print(" a  b ".split())          # ['a', 'b']
print("a,,b,".split(","))        # ['a', '', 'b', '']
print("a.b.py".rsplit(".", 1))   # ['a.b', 'py']
```

<a id="api-str.join"></a>

`str.join(iterable)`

Join strings using the receiver as separator. A non-string item raises `TypeError`.

The empty input yields an empty string. A single string element needs no separator. To join numbers, convert each item first. For example, `",".join(str(x) for x in [2, 3])` yields `"2,3"`.

<a id="api-str.strip"></a>

`str.strip([chars])`

<a id="api-str.lstrip"></a>

`str.lstrip([chars])`

<a id="api-str.rstrip"></a>

`str.rstrip([chars])`

Strip members of chars from both ends, the left or the right. Whitespace is the default.

The argument lists characters that can be removed repeatedly in any order. For example, `"abba2ba".strip("ab")` leaves `"2"`. To remove a literal suffix once, test `endswith` and slice off its exact length.

<a id="api-str.replace"></a>

`str.replace(old, new[, count])`

Replace non-overlapping occurrences of old with new up to count times.

Replacement proceeds from the left. With `count=1` only the first occurrence changes. Use an empty replacement string to delete matches. The inserted text is not rescanned for another match during the same operation.

<a id="api-str.lower"></a>

`str.lower()`

<a id="api-str.upper"></a>

`str.upper()`

Return a lowercase or uppercase copy.

<a id="api-str.isalpha"></a>

`str.isalpha()`

<a id="api-str.isdigit"></a>

`str.isdigit()`

<a id="api-str.isspace"></a>

`str.isspace()`

Test for nonempty strings consisting only of letters, digits or whitespace, respectively.

For ASCII text, a sign or decimal point fails the digit test even in a valid number such as `"-12"` or `"1.5"`. To validate an integer with an optional sign, perform the conversion and handle `ValueError`.

<a id="api-str.islower"></a>

`str.islower()`

<a id="api-str.isupper"></a>

`str.isupper()`

Test that all cased characters are lower or upper case, with at least one such character.

<a id="api-str.format"></a>

`str.format(*args)`

Substitute arguments for replacement fields. Double braces denote literal braces.

```python
fields = "  2,5,9  ".strip().split(",")
print("-".join(fields))          # 2-5-9
print("n={}".format(len(fields)))  # n=3
```

<a id="section-7"></a>

## Bytes and integers

A `bytes` object is an immutable sequence of bytes. `b"AB"[0]` yields the integer `65`, while `b"AB"[:1]` yields `b"A"`. Convert text to bytes with `bytes("AB", "utf-8")` and back with `str(b"AB", "utf-8")`. On the calculator, `str` has no `encode` method, and `bytes` has no `decode` method.

<a id="api-int.from_bytes"></a>

`int.from_bytes(data, byteorder)`

Interpret a byte string as a nonnegative integer. With `"big"` the most significant byte comes first. With `"little"` the least significant byte comes first. `int.from_bytes(b"AB", "big")` evaluates to `65 * 256 + 66`, or `16706`.

<a id="api-int.to_bytes"></a>

`int.to_bytes(length, byteorder)`

Return `length` bytes in the specified order. Supply both arguments explicitly. Before writing a fixed-width field, check that the value fits. OS 3.50 truncates high bytes when the length is too small. For example, `(258).to_bytes(1, "big")` yields `b"\x02"`.

```python
n = 258
if 0 <= n < 65536:
    data = n.to_bytes(2, "big")
    print(data[0], data[1])            # 1 2
    print(int.from_bytes(data, "big")) # 258
```

<a id="section-8"></a>

## Replacement fields and separators

An empty field `{}` in `str.format` takes the next argument. A number selects a position, starting at `0`. The format specifier after a colon controls width and precision. `"{:03d}".format(7)` pads to three digits with leading zeros. `"{:.2f}".format(1.234)` keeps two decimal places.

```python
print("{1}, {0}".format(2, 5))    # 5, 2
print("x={:03d}".format(7))       # x=007
print("a b c".rsplit(" ", 1))     # ['a b', 'c']
```

For splitting on whitespace from the right, `rsplit()` accepts no arguments. OS 3.50 raises `NotImplementedError` for `rsplit(None, 1)`. Specify a separator when limiting the number of splits.

To display braces around a substituted field, double the outer braces. An explicit position can be used more than once. Field width pads short values but leaves a longer result intact. Precision limits the displayed decimal places and leaves the value passed to `format` unchanged.

```python
print("{{{0}}}={0}".format(7))   # {7}=7
print("{:03d}".format(1234))     # 1234
print("{:.2f}".format(1.237))    # 1.24
```

<a id="section-9"></a>

## Binary sequence methods

A `bytes` object stores values from 0 through 255. Its search and transformation methods use byte offsets and binary arguments. A zero byte is part of the sequence. Taking a slice preserves the binary type, even when the slice contains exactly one item. Indexing that same item produces an integer.

<a id="api-bytes.find"></a>

`bytes.find(sub[, start[, end]])`

<a id="api-bytes.rfind"></a>

`bytes.rfind(sub[, start[, end]])`

Return the first or last byte offset of `sub` in the selected interval. The interval excludes `end`. A missing subsequence gives −1. For example, `b"ABAB".rfind(b"AB")` is 2.

<a id="api-bytes.index"></a>

`bytes.index(sub[, start[, end]])`

<a id="api-bytes.rindex"></a>

`bytes.rindex(sub[, start[, end]])`

Use the same offsets as `find` and `rfind`. A missing subsequence raises `ValueError`. Use this form when the separator is required in a record.

<a id="api-bytes.count"></a>

`bytes.count(sub[, start[, end]])`

Count non-overlapping matches within the selected region. An absent nonempty subsequence gives zero. For example, `b"aaa".count(b"aa")` gives 1.

<a id="api-bytes.startswith"></a>

`bytes.startswith(prefix)`

<a id="api-bytes.endswith"></a>

`bytes.endswith(suffix)`

Return a Boolean indicating a matching prefix or suffix. Supply a byte string such as `b"ID="`. Converting the entire record to text is unnecessary.

<a id="api-bytes.split"></a>

`bytes.split([sep[, maxsplit]])`

<a id="api-bytes.rsplit"></a>

`bytes.rsplit([sep[, maxsplit]])`

Return a list of byte strings split from the left or right. An explicit separator can contain several bytes. A split limit of 1 separates a field from the remainder of the record. For splitting on spaces without a limit, omitting the separator combines runs of whitespace.

<a id="api-bytes.join"></a>

`bytes.join(iterable)`

Join binary fields with the receiver between successive fields. The result is a byte string. To construct bytes from integers use `bytes(values)`.

<a id="api-bytes.strip"></a>

`bytes.strip([chars])`

<a id="api-bytes.lstrip"></a>

`bytes.lstrip([chars])`

<a id="api-bytes.rstrip"></a>

`bytes.rstrip([chars])`

Remove matching bytes at both ends, at the left or at the right. The default removes ASCII whitespace. `b"AB\x00\x00".rstrip(b"\x00")` removes trailing padding and leaves `b"AB"`.

<a id="api-bytes.replace"></a>

`bytes.replace(old, new[, count])`

Replace occurrences of `old` by `new`, beginning at the left and stopping after the optional limit. The returned byte string can differ in length from the original.

```python
record = b"ID=AB\x00\x00"
key, data = record.split(b"=", 1)
clean = data.rstrip(b"\x00")
print(key, len(data), len(clean))  # b'ID' 4 2
print(b":".join([key, clean]))     # b'ID:AB'
```

<a id="api-bytes.lower"></a>

`bytes.lower()`

<a id="api-bytes.upper"></a>

`bytes.upper()`

Return bytes with ASCII letters converted to lower or upper case. Nonletter bytes remain in place. For example, `b"A1".lower()` yields `b"a1"`.

<a id="api-bytes.isalpha"></a>

`bytes.isalpha()`

<a id="api-bytes.isdigit"></a>

`bytes.isdigit()`

<a id="api-bytes.isspace"></a>

`bytes.isspace()`

Return `True` if the input is nonempty and every byte is respectively an ASCII letter, digit or whitespace character. A null byte fails each of the three tests.

<a id="api-bytes.islower"></a>

`bytes.islower()`

<a id="api-bytes.isupper"></a>

`bytes.isupper()`

Test the case of the letters. At least one letter is required. Thus `b"r2".islower()` is true and `b"2".islower()` is false.

<a id="api-bytes.format"></a>

`bytes.format(*args)`

The calculator provides replacement fields on byte strings. On OS 3.50, `b"a{}".format(7)` returns the text string `"a7"`. To build a binary record containing a formatted number, format the text first and explicitly convert the result with `bytes(text, "utf-8")`.
