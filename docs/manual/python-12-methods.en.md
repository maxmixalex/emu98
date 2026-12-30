# Built-in types

For constructors of numbers, sequences, mappings and sets, see [Built-in functions](python-11-builtins.en.md). A type name identifies the owner of each instance method. For example, the entry `list.append(x)` describes the call `a.append(x)` on a list `a`. Methods that mutate a container return `None` unless stated otherwise.

| Category | Entries |
| --- | --- |
| Sequence types | [list.count](python-12-methods.en.md#api-list.count) · [tuple.count](python-12-methods.en.md#api-tuple.count) · [list.index](python-12-methods.en.md#api-list.index) · [tuple.index](python-12-methods.en.md#api-tuple.index) |
| Lists | [append](python-12-methods.en.md#api-list.append) · [extend](python-12-methods.en.md#api-list.extend) · [insert](python-12-methods.en.md#api-list.insert) · [remove](python-12-methods.en.md#api-list.remove) · [pop](python-12-methods.en.md#api-list.pop) · [clear](python-12-methods.en.md#api-list.clear) · [copy](python-12-methods.en.md#api-list.copy) · [reverse](python-12-methods.en.md#api-list.reverse) · [sort](python-12-methods.en.md#api-list.sort) |
| Mapping types | [get](python-12-methods.en.md#api-dict.get) · [setdefault](python-12-methods.en.md#api-dict.setdefault) · [pop](python-12-methods.en.md#api-dict.pop) · [popitem](python-12-methods.en.md#api-dict.popitem) · [keys](python-12-methods.en.md#api-dict.keys) · [values](python-12-methods.en.md#api-dict.values) · [items](python-12-methods.en.md#api-dict.items) · [fromkeys](python-12-methods.en.md#api-dict.fromkeys) · [update](python-12-methods.en.md#api-dict.update) · [copy](python-12-methods.en.md#api-dict.copy) · [clear](python-12-methods.en.md#api-dict.clear) |
| Set types | [add](python-12-methods.en.md#api-set.add) · [discard](python-12-methods.en.md#api-set.discard) · [remove](python-12-methods.en.md#api-set.remove) · [pop](python-12-methods.en.md#api-set.pop) · [isdisjoint](python-12-methods.en.md#api-set.isdisjoint) · [issubset](python-12-methods.en.md#api-set.issubset) · [issuperset](python-12-methods.en.md#api-set.issuperset) · [union](python-12-methods.en.md#api-set.union) · [intersection](python-12-methods.en.md#api-set.intersection) · [difference](python-12-methods.en.md#api-set.difference) · [symmetric_difference](python-12-methods.en.md#api-set.symmetric_difference) · [update](python-12-methods.en.md#api-set.update) · [intersection_update](python-12-methods.en.md#api-set.intersection_update) · [difference_update](python-12-methods.en.md#api-set.difference_update) · [symmetric_difference_update](python-12-methods.en.md#api-set.symmetric_difference_update) · [copy](python-12-methods.en.md#api-set.copy) · [clear](python-12-methods.en.md#api-set.clear) |
| Text sequence type | [find](python-12-methods.en.md#api-str.find) · [rfind](python-12-methods.en.md#api-str.rfind) · [index](python-12-methods.en.md#api-str.index) · [rindex](python-12-methods.en.md#api-str.rindex) · [count](python-12-methods.en.md#api-str.count) · [startswith](python-12-methods.en.md#api-str.startswith) · [endswith](python-12-methods.en.md#api-str.endswith) · [split](python-12-methods.en.md#api-str.split) · [rsplit](python-12-methods.en.md#api-str.rsplit) · [join](python-12-methods.en.md#api-str.join) · [strip](python-12-methods.en.md#api-str.strip) · [lstrip](python-12-methods.en.md#api-str.lstrip) · [rstrip](python-12-methods.en.md#api-str.rstrip) · [replace](python-12-methods.en.md#api-str.replace) · [lower](python-12-methods.en.md#api-str.lower) · [upper](python-12-methods.en.md#api-str.upper) · [isalpha](python-12-methods.en.md#api-str.isalpha) · [isdigit](python-12-methods.en.md#api-str.isdigit) · [isspace](python-12-methods.en.md#api-str.isspace) · [islower](python-12-methods.en.md#api-str.islower) · [isupper](python-12-methods.en.md#api-str.isupper) · [format](python-12-methods.en.md#api-str.format) |
| Bytes and integers | [from_bytes](python-12-methods.en.md#api-int.from_bytes) · [to_bytes](python-12-methods.en.md#api-int.to_bytes) |
| Binary sequence methods | [find](python-12-methods.en.md#api-bytes.find) · [rfind](python-12-methods.en.md#api-bytes.rfind) · [index](python-12-methods.en.md#api-bytes.index) · [rindex](python-12-methods.en.md#api-bytes.rindex) · [count](python-12-methods.en.md#api-bytes.count) · [startswith](python-12-methods.en.md#api-bytes.startswith) · [endswith](python-12-methods.en.md#api-bytes.endswith) · [split](python-12-methods.en.md#api-bytes.split) · [rsplit](python-12-methods.en.md#api-bytes.rsplit) · [join](python-12-methods.en.md#api-bytes.join) · [strip](python-12-methods.en.md#api-bytes.strip) · [lstrip](python-12-methods.en.md#api-bytes.lstrip) · [rstrip](python-12-methods.en.md#api-bytes.rstrip) · [replace](python-12-methods.en.md#api-bytes.replace) · [lower](python-12-methods.en.md#api-bytes.lower) · [upper](python-12-methods.en.md#api-bytes.upper) · [isalpha](python-12-methods.en.md#api-bytes.isalpha) · [isdigit](python-12-methods.en.md#api-bytes.isdigit) · [isspace](python-12-methods.en.md#api-bytes.isspace) · [islower](python-12-methods.en.md#api-bytes.islower) · [isupper](python-12-methods.en.md#api-bytes.isupper) · [format](python-12-methods.en.md#api-bytes.format) |
| Integer sequences of type range | [start](python-12-methods.en.md#api-range.start) · [stop](python-12-methods.en.md#api-range.stop) · [step](python-12-methods.en.md#api-range.step) |
| Numeric types int, float and complex | [real](python-12-methods.en.md#api-complex.real) · [imag](python-12-methods.en.md#api-complex.imag) |
| Generator iterators | [send](python-12-methods.en.md#api-generator.send) · [throw](python-12-methods.en.md#api-generator.throw) · [close](python-12-methods.en.md#api-generator.close) |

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

The two values of `bool`, `False` and `True`, act as 0 and 1 in integer arithmetic. `True + True` is 2. The integer key `1` and Boolean key `True` refer to the same dictionary entry. OS 3.50 treats `bool` and `int` as separate types. Both `issubclass(bool, int)` and `isinstance(True, int)` are false.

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

Lists and tuples both provide `count` and `index`. A single compared item may itself be a sequence. Equality is tested on each outer item, so `[1, [1], 1].count(1)` returns 2.

<a id="api-list.count"></a>

`list.count(x)`

Return the number of list items equal to `x`. Repeated references count separately. `[[1], [1]].count([1])` is 2.

This counts items that compare equal. The result of `[1, True, 1.0].count(1)` is 3. For a presence test, `1 in values` can finish at the first match.

<a id="api-tuple.count"></a>

`tuple.count(x)`

Return the number of tuple items equal to `x`. `(1, 0, 1).count(1)` is 2.

Return zero if the value is absent. In contrast, membership testing can stop at the first match. Use `x in s` when the number of matches is immaterial.

<a id="api-list.index"></a>

`list.index(x[, start[, end]])`

Return the index of the first list item equal to `x`. Search only the portion corresponding to `a[start:end]`. Count from the beginning of the list. Raise `ValueError` if the item is absent.

<a id="api-tuple.index"></a>

`tuple.index(x[, start[, end]])`

Return the index of the first tuple item equal to `x`. The search includes `start` and excludes `end`. `(4, 2, 4).index(4, 1)` gives 2. Limiting the search to index 1 excludes both matches, so `(4, 2, 4).index(4, 1, 2)` raises `ValueError`.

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

This has the effect of `del a[:]`. After `b = a`, calling `a.clear()` leaves `len(b)` equal to zero. An assignment `a = []` would instead bind just `a` to a new list.

<a id="api-list.copy"></a>

`list.copy()`

Return a shallow copy, equivalent to `a[:]`.

Changing an entry of the copy leaves the original slot alone. Changing an object stored in both lists affects both. See [containers and references](python-03-collections.en.md#section-3) for copying a list of rows.

<a id="api-list.reverse"></a>

`list.reverse()`

Reverse the items in place and return `None`.

Reversal never compares the items and therefore also works on lists of mixed types. To preserve the list use `a[::-1]` for a reversed shallow copy. To visit the items from the end without a copy, use `range(len(a) - 1, -1, -1)`.

<a id="api-list.sort"></a>

`list.sort(*, key=None, reverse=False)`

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

Equal keys can change relative order. To order equal scores by registration time, use `(score, index)` as the comparison key. See [sorted](python-11-builtins.en.md#api-sorted).

<a id="section-4"></a>

## Mapping types

A dictionary associates hashable keys with values. `d[k]` raises `KeyError` for a missing key. Iteration yields keys.

Assigning `d[k] = value` creates an entry or replaces the value for an equal key. The number of entries increases only on insertion. To distinguish an absent entry from one explicitly set to `None`, use `k in d`. The test `if d.get(k):` also fails for a stored zero or empty string.

<a id="api-dict.get"></a>

`dict.get(key[, default])`

Return the value, or default (initially `None`) without inserting a key.

The expression `d.get(k, 0) + 1` is useful for counting. A present key whose value is `None` still gives `None`. To distinguish a missing key from a key with that value, use `k in d`.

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

For a missing key with a supplied default the method returns the default without inserting an entry. The call `d.pop(k, None)` is therefore convenient for removing an optional field when the previous state is immaterial.

<a id="api-dict.popitem"></a>

`dict.popitem()`

Remove and return a key-value pair. An empty dictionary raises `KeyError`.

Treat the selected pair as arbitrary. To visit keys in a defined order without deleting entries, use `for k in sorted(d):` and look up `d[k]`. With `popitem` the dictionary itself becomes shorter at each successful call.

<a id="api-dict.keys"></a>

`dict.keys()`

Return a view of the keys. The view retains a reference to the dictionary, so later insertions and deletions affect the next iteration. Iterating over the dictionary itself also yields its keys.

The view follows changes to the dictionary. Use `list(d)` to retain the keys present at that moment. Use `sorted(d)` to list string keys in lexical order.

<a id="api-dict.values"></a>

`dict.values()`

Return a view of the values. Equal values stored under different keys appear separately during iteration. `sum(d.values())` adds the values of all entries.

Distinct keys can map to the same value. Thus `sum({"a": 2, "b": 2}.values())` is 4. Iterate over `items()` to keep each value together with its key.

<a id="api-dict.items"></a>

`dict.items()`

Return a view of `(key, value)` pairs. `for key, value in d.items():` unpacks one pair per iteration. Avoid adding or deleting keys while iterating over a view. To remove entries in a loop, take a snapshot of the keys with `list(d)`.

```python
d = {"a": 0, "b": 2}
for k in list(d):
    if d[k] == 0:
        del d[k]
print(list(d.items()))  # [('b', 2)]
```

Dictionary views on OS 3.50 have no length. `len(d.keys())` raises `TypeError`, while `bool({}.keys())` is true. Test for an empty dictionary with `if not d:` and count entries with `len(d)`.

<a id="api-dict.fromkeys"></a>

`dict.fromkeys(iterable[, value])`

Create a dictionary whose keys come from iterable and share a single value.

The default value is `None`. With `dict.fromkeys("ab", [])`, appending to the value for `"a"` also changes the list retrieved for `"b"`. To give each key a separate list, create it in the loop body or a dictionary comprehension.

<a id="api-dict.update"></a>

`dict.update([other], **kwargs)`

Insert pairs from another mapping or iterable, replacing existing values.

Return `None`. An existing key absent from the update remains unchanged. A pair sequence may supply a key repeatedly. Its last value remains in the dictionary.

Keyword arguments also update entries. For example, `d.update(x=1, y=2)` assigns 1 and 2 to the string keys `"x"` and `"y"` respectively.

<a id="api-dict.copy"></a>

`dict.copy()`

Return a shallow copy. Each dictionary has its own entries. Keys and values remain shared.

With `old = {"a": [1]}` and `new = old.copy()`, calling `new["a"].append(2)` leaves `old["a"]` equal to `[1, 2]`. Assigning a new list to `new["a"]` separates the two entries.

<a id="api-dict.clear"></a>

`dict.clear()`

Remove every entry. Existing views become empty too.

```python
counts = {}
for c in "abba":
    counts[c] = counts.get(c, 0) + 1
keys = counts.keys()
print(counts["a"])  # 2
counts.clear()
print(list(keys))   # []
```

<a id="section-5"></a>

## Set types

A set stores one representative of each distinct value. Its elements must be hashable. Iteration order carries no positional meaning. The examples use `sorted` for reproducible output. Methods that add, discard, remove, clear or update elements return `None` when successful.

<a id="api-set.add"></a>

`set.add(x)`

Add `x` to the set. If an equal item is already present, the size stays the same. An unhashable item raises `TypeError`.

<a id="api-set.discard"></a>

`set.discard(x)`

Remove `x` if present. Discarding the same item twice leaves the set unchanged on the second call.

Use this to withdraw a flag repeatedly. Calling `pending.discard(name)` twice still leaves `name not in pending` true. Use `remove` when the absence of the flag is an error.

<a id="api-set.remove"></a>

`set.remove(x)`

Remove `x`. Raise `KeyError` if the item is absent. For instance, removing each completed job from a set of pending identifiers can detect a duplicate submission.

<a id="api-set.pop"></a>

`set.pop()`

Remove and return an arbitrary element. An empty set raises `KeyError`.

A set has no first or last item. To give priority to the least element, find `x = min(s)` and then perform `s.remove(x)`. This requires ordered elements.

<a id="api-set.isdisjoint"></a>

`set.isdisjoint(other)`

Return `True` if there are no common items. The empty set is disjoint from every set, including itself.

<a id="api-set.issubset"></a>

`set.issubset(other)`

Return `True` if every member also occurs in `other`. For set operands, use `<=` for inclusion and `<` for proper inclusion.

The expression `{1, 2}.issubset([2, 2, 1])` is true. Multiplicity does not affect membership. The empty set is a subset of every set, including itself.

<a id="api-set.issuperset"></a>

`set.issuperset(other)`

Return `True` if the set contains every item of `other`. A set is a superset of itself. With set operands, `>` also requires an item unique to the left operand.

<a id="api-set.union"></a>

`set.union(other)`

Return a new set of the elements that occur in either operand. This method accepts one iterable, so `{1}.union([2, 2])` gives `{1, 2}`. The infix union operator requires two sets.

<a id="api-set.intersection"></a>

`set.intersection(other)`

Return a new set containing the common elements. `a.intersection(b)` takes one iterable. If `b` is a set, `a & b` gives the same result.

<a id="api-set.difference"></a>

`set.difference(*others)`

Return a new set of elements from this set that occur in none of the other inputs. `{1, 2, 3}.difference([1], [3])` gives `{2}`.

<a id="api-set.symmetric_difference"></a>

`set.symmetric_difference(other)`

Return a new set containing the elements present in exactly one operand. For sets, `a.symmetric_difference(b)` is equivalent to `a ^ b`.

The following example computes the union, intersection, difference and symmetric difference of the same two sets.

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

`set.update(*others)`

Add the elements from all the input iterables to this set. `a.update([1], [2])` has the same effect as calling `a.add(1)` and then `a.add(2)`.

<a id="api-set.intersection_update"></a>

`set.intersection_update(other)`

Keep only the elements also found in `other`. Supply one iterable per call. To intersect three sets, apply the method twice.

<a id="api-set.difference_update"></a>

`set.difference_update(*others)`

Remove all elements found in any of the input iterables. Repetitions in the inputs have the same effect as a single occurrence.

<a id="api-set.symmetric_difference_update"></a>

`set.symmetric_difference_update(other)`

Replace the contents with the symmetric difference. For sets `a` and `b`, `a.symmetric_difference_update(b)` toggles membership in `a` for each element of `b`.

Update the set in place with the union, intersection, difference or symmetric difference.

An alias observes each change. For example, after `b = a` and `a.intersection_update(allowed)`, the name `b` refers to the reduced set. To preserve the original, use `a = a.intersection(allowed)` instead.

<a id="api-set.copy"></a>

`set.copy()`

Return a shallow copy of the set. Insertions and removals affect each set independently.

<a id="api-set.clear"></a>

`set.clear()`

Remove all elements. After `s.clear()`, `len(s)` is zero and `s` still denotes the same set.

<a id="section-6"></a>

## Text sequence type

Strings are immutable. Methods that return text leave the receiver unchanged. Indexing bytes gives an integer, while indexing text gives a one-character string.

<a id="api-str.find"></a>

`str.find(sub[, start[, end]])`

Return the lowest index where `sub` occurs within the range delimited by the slice bounds. Return −1 for no match. Use `sub in s` to test for a substring without obtaining its position.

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

Return the lowest matching start index. Raise `ValueError` on failure. If every record must have a separator, `line.index("=")` both checks for it and gives its position.

<a id="api-str.rindex"></a>

`str.rindex(sub[, start[, end]])`

Return the highest matching start index. Unlike `rfind`, raise `ValueError` if there is no match. `"a.b.py".rindex(".")` gives 3.

<a id="api-str.count"></a>

`str.count(sub[, start[, end]])`

Count non-overlapping matches.

`"aaaa".count("aa")` is 2. After a match, searching continues beyond its last character. The bounds select the part to examine. For example, `"ababa".count("a", 1, 4)` is 1.

<a id="api-str.startswith"></a>

`str.startswith(prefix[, start])`

Test whether the text starting at `start` begins with `prefix`. The default start is zero. Supply a string for `prefix`. The calculator rejects a tuple of prefixes. To test several prefixes, use `any(s.startswith(p) for p in prefixes)`.

<a id="api-str.endswith"></a>

`str.endswith(suffix)`

Return `True` if the string ends with `suffix`. Matching is case-sensitive. For an ASCII filename extension use `name.lower().endswith(".py")` to accept uppercase letters as well.

On OS 3.50, `"abc".endswith("c", 1)` raises `NotImplementedError`. Giving both slice bounds to `startswith` or `endswith` raises `TypeError`. Take a slice first to limit the test to an interval. For example, `"run.py"[1:3].endswith("n")` is true.

<a id="api-str.split"></a>

`str.split([sep[, maxsplit]])`

Split from the left and return a list of substrings. If `sep` is omitted or `None`, runs of whitespace act as a single separator. Leading and trailing whitespace is ignored. Empty and all-whitespace strings give an empty list in this case.

With an explicit separator, `"".split(",")` yields `[""]`. `"a,b,c".split(",", 1)` stops at the first comma, giving `["a", "b,c"]`.

<a id="api-str.rsplit"></a>

`str.rsplit([sep[, maxsplit]])`

Split from the left or right, returning a list. Omitting sep splits on runs of whitespace.

An explicit separator preserves empty fields between adjacent separators and at either end. An empty separator raises `ValueError`. A nonnegative split limit bounds the number of cuts, so at most `maxsplit + 1` elements are returned. Splitting from the right keeps the original order in the result.

```python
print(" a  b ".split())          # ['a', 'b']
print("a,,b,".split(","))        # ['a', '', 'b', '']
print("a.b.py".rsplit(".", 1))   # ['a.b', 'py']
```

Use `rsplit()` for unrestricted whitespace splitting. On OS 3.50, `rsplit(None, 1)` raises `NotImplementedError`. Supply an explicit separator to limit the number of rightmost splits.

<a id="api-str.join"></a>

`str.join(iterable)`

Join strings using the receiver as separator. A non-string item raises `TypeError`.

The empty input yields an empty string. A single string element needs no separator. To join numbers, convert each item first. For example, `",".join(str(x) for x in [2, 3])` yields `"2,3"`.

<a id="api-str.strip"></a>

`str.strip([chars])`

Remove leading and trailing characters belonging to the given set. Omit the argument to remove whitespace. A string containing only such characters gives the empty string, as in `"000".strip("0")`.

The result of `"ab12ba".strip("ab")` is `"12"`. Removal continues as long as an end character is either `a` or `b`. To remove exactly one known prefix, establish its presence with `startswith` and then take `s[len(prefix):]`.

<a id="api-str.lstrip"></a>

`str.lstrip([chars])`

Remove leading characters in the specified set. Stop at the first character outside the set. `"  x  ".lstrip()` retains both trailing spaces.

<a id="api-str.rstrip"></a>

`str.rstrip([chars])`

Strip members of chars from both ends, the left or the right. Whitespace is the default.

The argument lists characters that can be removed repeatedly in any order. For example, `"abba2ba".strip("ab")` leaves `"2"`. To remove a literal suffix once, test `endswith` and slice off its exact length.

<a id="api-str.replace"></a>

`str.replace(old, new[, count])`

Replace non-overlapping occurrences of old with new up to count times.

Replacement proceeds from the left. With `count=1` only the first occurrence changes. Use an empty replacement string to delete matches. The inserted text is not rescanned for another match during the same operation.

An empty search string matches before the first character, between successive characters and after the last character. Thus `"abc".replace("", ".")` gives `".a.b.c."`.

<a id="api-str.lower"></a>

`str.lower()`

Return a string with uppercase ASCII letters changed to lowercase. `"A1.PY".lower()` gives `"a1.py"`.

<a id="api-str.upper"></a>

`str.upper()`

Return a string with lowercase ASCII letters changed to uppercase. `"a-1".upper()` gives `"A-1"`.

<a id="api-str.isalpha"></a>

`str.isalpha()`

For nonempty ASCII text, return `True` if every character is a letter. An underscore is not a letter, so `"a_b".isalpha()` is false.

<a id="api-str.isdigit"></a>

`str.isdigit()`

For nonempty ASCII text, return `True` if every character is in the range `"0"` through `"9"`. `"003".isdigit()` is true.

The strings `"-3"`, `"1.0"` and `" 7"` all contain nondigit characters. To accept whitespace and a sign, call `int` directly and handle `ValueError` so recognition and conversion use the same rules.

<a id="api-str.isspace"></a>

`str.isspace()`

Return `True` for a nonempty string made entirely of whitespace. Spaces, tabs and newlines are whitespace. `" \n".isspace()` is true, while `"".isspace()` is false.

<a id="api-str.islower"></a>

`str.islower()`

Return `True` if at least one lowercase letter and no uppercase letters occur. `"a2".islower()` is true and `"2".islower()` is false.

<a id="api-str.isupper"></a>

`str.isupper()`

Return `True` if at least one uppercase letter and no lowercase letters occur. `"A2".isupper()` is true and `"Aa".isupper()` is false.

<a id="api-str.format"></a>

`str.format(*args, **kwargs)`

Return text constructed from the format string and the supplied positional and keyword arguments. For syntax, presentation types and errors, see [Replacement fields](python-12-methods.en.md#section-8).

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

The top bit has no sign role. `int.from_bytes(b"\xff", "big")` gives 255. For a single byte in two’s complement, subtract 256 if the result is at least 128. OS 3.50 does not accept the keyword argument `signed=True`.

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

Negative values contribute the low bits of their two’s complement representation. `list((-3).to_bytes(2, "big"))` gives `[255, 253]`. Reading those bytes as an unsigned integer gives 65533.

<a id="section-8"></a>

## Replacement fields and format specifications

The [format method](python-12-methods.en.md#api-str.format) processes replacement fields from left to right. Outside a field, `{{` and `}}` stand for a single opening or closing brace.

```text
field  ::= "{" [name] ["!" conversion] [":" spec] "}"
name   ::= integer | identifier
conversion ::= "s" | "r"
```

Omitting the name numbers positional arguments consecutively from zero. Explicit indices may repeat. Mixing automatic and explicit positional numbering raises `ValueError`. A missing positional argument raises `IndexError`. An unknown keyword raises `KeyError`. `!s` converts with `str` first and `!r` with `repr`.

```python
print("{1}, {0}".format(2, 5))    # 5, 2
print("{{{0}}}={0}".format(7))   # {7}=7
print("{n!r}".format(n="x"))     # 'x'
```

Attribute access and subscripting within a field raise `NotImplementedError` on the calculator. To display the first column use `"{0}".format(row[0])`. The form `"{0[0]}".format(row)` fails during substitution.

**Format specification**　Width sets a minimum field size. Use `<` to left-align, `>` to right-align and `^` to center. A character before the alignment marker specifies the fill. A result longer than the width is written in full.

| Field | Value | Result | Meaning |
| --- | --- | --- | --- |
| `{:*^6}` | `"A"` | `"**A***"` | Center, filling with asterisks |
| `{:05d}` | `-3` | `"-0003"` | Zero-fill after sign |
| `{:+d}` | `15` | `"+15"` | Show positive sign |
| `{:#x}` | `15` | `"0xf"` | Hexadecimal with prefix |
| `{:.2f}` | `2.5` | `"2.50"` | Two decimal places |
| `{:.3s}` | `"abcde"` | `"abc"` | At most three characters |

Integers support binary `b`, octal `o`, decimal `d` and hexadecimal `x` or `X`. Use `c` for a character code. For real numbers `f` selects fixed point, `e` selects exponential notation and `g` chooses between them. `%` multiplies by 100 and appends a percent sign. Precision specifies decimal places for `f` and `e` and significant digits for `g`. Formatting leaves the original number unchanged.

A nested field can supply the width from a separate argument. Here the units digits line up. Three places accommodate the largest identifier and one more leaves room for the sign.

```python
for n in (7, -11, 125):
    print("[{0:>{1}}]".format(n, 4))
```

The square brackets mark the field boundaries.

```text
[   7]
[ -11]
[ 125]
```

<a id="section-9"></a>

## Binary sequence methods

A `bytes` object stores values from 0 through 255. Its search and transformation methods use byte offsets and binary arguments. A zero byte is part of the sequence. Taking a slice preserves the binary type, even when the slice contains exactly one item. Indexing that same item produces an integer.

<a id="api-bytes.find"></a>

`bytes.find(sub[, start[, end]])`

Return the first matching byte offset in the range, or −1 on failure. Supply a byte string such as `b"A"` even for one byte. An integer argument raises `TypeError`.

<a id="api-bytes.rfind"></a>

`bytes.rfind(sub[, start[, end]])`

Return the first or last byte offset of `sub` in the selected interval. The interval excludes `end`. A missing subsequence gives −1. For example, `b"ABAB".rfind(b"AB")` is 2.

<a id="api-bytes.index"></a>

`bytes.index(sub[, start[, end]])`

Return the first matching byte offset within the range. Raise `ValueError` if the match is absent. `b"A\x00B".index(b"\x00")` gives 1.

<a id="api-bytes.rindex"></a>

`bytes.rindex(sub[, start[, end]])`

Return the last matching byte offset within the range. Raise `ValueError` if no match exists.

<a id="api-bytes.count"></a>

`bytes.count(sub[, start[, end]])`

Count non-overlapping matches within the selected region. An absent nonempty subsequence gives zero. For example, `b"aaa".count(b"aa")` gives 1.

<a id="api-bytes.startswith"></a>

`bytes.startswith(prefix[, start])`

Test for a prefix at the supplied byte offset, defaulting to zero. `b"AB".startswith(b"B", 1)` is true.

<a id="api-bytes.endswith"></a>

`bytes.endswith(suffix)`

Test whether the final bytes match `suffix`. `b"A\x00".endswith(b"\x00")` is true. Passing a starting offset too raises `NotImplementedError` on OS 3.50.

<a id="api-bytes.split"></a>

`bytes.split([sep[, maxsplit]])`

Split into a list of byte strings at the leftmost separators. `b"a,b,c".split(b",", 1)` gives `[b"a", b"b,c"]`. Omit the separator for ASCII whitespace splitting.

<a id="api-bytes.rsplit"></a>

`bytes.rsplit([sep[, maxsplit]])`

Return a list of byte strings split from the left or right. An explicit separator can contain several bytes. A split limit of 1 separates a field from the remainder of the record. For splitting on spaces without a limit, omitting the separator combines runs of whitespace.

<a id="api-bytes.join"></a>

`bytes.join(iterable)`

Join binary fields with the receiver between successive fields. The result is a byte string. To construct bytes from integers use `bytes(values)`.

The separator can be empty. The call `b"".join([b"A", b"\x00", b"B"])` produces three bytes with a zero in the middle. To construct the same byte string from integers, use `bytes([65, 0, 66])`.

<a id="api-bytes.strip"></a>

`bytes.strip([chars])`

Remove leading and trailing bytes found in `chars`. Without an argument remove ASCII whitespace, retaining zero bytes.

The result of `b"\x00A\x00".strip(b"\x00")` is `b"A"`. When a fixed-width record is padded with zeroes and leading zeroes matter, use `rstrip` to remove only trailing padding.

<a id="api-bytes.lstrip"></a>

`bytes.lstrip([chars])`

Remove matching leading bytes. `b"\x00A\x00".lstrip(b"\x00")` leaves `b"A\x00"`.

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

Return a byte string with uppercase ASCII letters changed to lowercase. `b"A1".lower()` gives `b"a1"`.

<a id="api-bytes.upper"></a>

`bytes.upper()`

Return a byte string with lowercase ASCII letters changed to uppercase. Leave all other bytes unchanged.

<a id="api-bytes.isalpha"></a>

`bytes.isalpha()`

Return `True` for a nonempty sequence of ASCII letters. `b"A1".isalpha()` is false.

<a id="api-bytes.isdigit"></a>

`bytes.isdigit()`

Return `True` for a nonempty sequence of ASCII digits. `b"0".isdigit()` is true and `b"\x00".isdigit()` is false.

<a id="api-bytes.isspace"></a>

`bytes.isspace()`

Return `True` for a nonempty sequence of ASCII whitespace bytes. A zero byte is not whitespace.

<a id="api-bytes.islower"></a>

`bytes.islower()`

Return `True` if there is at least one lowercase ASCII letter and no uppercase letter. `b"r2".islower()` is true.

<a id="api-bytes.isupper"></a>

`bytes.isupper()`

Return `True` if there is at least one uppercase ASCII letter and no lowercase letter. `b"A2".isupper()` is true.

<a id="api-bytes.format"></a>

`bytes.format(*args, **kwargs)`

The calculator provides replacement fields on byte strings. On OS 3.50, `b"a{}".format(7)` returns the text string `"a7"`. To build a binary record containing a formatted number, format the text first and explicitly convert the result with `bytes(text, "utf-8")`.

<a id="section-10"></a>

## Integer sequences of type range

[range](python-11-builtins.en.md#api-range) represents an arithmetic progression of integers. For a nonnegative index `i` the value is `start + i * step`. A positive step stops before the first value greater than or equal to `stop`. A negative step stops before the first value less than or equal to `stop`. Either rule can yield an empty sequence.

<a id="api-range.start"></a>

`range.start`

The first candidate value, defaulting to zero. Even an empty range has a start, though it has no item at index zero.

<a id="api-range.stop"></a>

`range.stop`

The excluded boundary. The stop of `range(2, 10, 3)` is 10 and its final element is 8.

<a id="api-range.step"></a>

`range.step`

The difference between successive values, defaulting to one. A zero step raises `ValueError` at construction. Slicing with stride `k` multiplies the step by `k`.

```python
r = range(2, 10, 3)
print(r.start, r.stop, r.step)  # 2 10 3
print(len(r), r[-1])            # 3 8
print(list(r[::-1]))            # [8, 5, 2]
print(list(r[::2]))             # [2, 8]
```

Use a subscript for direct access to one element. `r.count(x)` raises `AttributeError` on OS 3.50. A nonzero step makes the elements distinct, so `int(x in r)` gives the occurrence count.

Slicing can produce another `range`. For example, `list(range(1, 5, 2)[::-1])` gives `[3, 1]`, with the negative stride reversing the order of access. On fx-9860GIII OS 3.50 two separately constructed `range(4)` objects compare unequal with `==`. For short sequences convert both to lists to compare the represented values.

<a id="section-11"></a>

## Numeric types int, float and complex

Addition, subtraction, multiplication and floor division of integers yield integers. Even `2 ** 80` can be represented exactly. True division converts to floating point, so `6 / 2` gives `3.0` even though the division is exact. To obtain an integer index use floor division or [int](python-11-builtins.en.md#api-int). Their rounding directions differ for negative values.

| Expression | Result | Rule |
| --- | --- | --- |
| `-7 // 3` | `-3` | Floor |
| `int(-7 / 3)` | `-2` | Truncation toward zero |
| `-7 % 3` | `2` | A nonzero remainder has the sign of the divisor |
| `round(12.5)` | `12` | A midpoint rounds to even |

Mixed real and complex arithmetic treats a real operand as having zero imaginary part. Complex numbers support equality but do not support ordering, floor division or remainder. Their absolute value is their magnitude.

<a id="api-complex.real"></a>

`complex.real`

Real part as a float. `(3+4j).real` is `3.0`.

<a id="api-complex.imag"></a>

`complex.imag`

Imaginary part as a float. `(3+4j).imag` is `4.0`. Complex numbers on OS 3.50 have no `conjugate` method. Use the components to construct the conjugate directly.

```python
z = 3 + 4j
w = complex(z.real, -z.imag)
print(abs(z))        # 5.0
print(z*w == 25)     # True
```

<a id="section-12"></a>

## Generator iterators

Calling a function containing `yield` returns a generator. At a yield point the interpreter retains local bindings, the execution position and active exception handlers. Use `next(g)` or one of the following methods to resume execution.

<a id="api-generator.send"></a>

`generator.send(value)`

Supply `value` as the result of the suspended `yield` expression. Run until the next yield and return its value. Completion raises `StopIteration`. Start a generator with `next(g)` or `g.send(None)`. Any other initial value raises `TypeError`.

<a id="api-generator.throw"></a>

`generator.throw(exception)`

Raise the given exception at the suspension point. If the generator handles it and yields again, return the yielded value. Unhandled exceptions propagate to the caller.

A `return` reached after handling the exception gives the caller `StopIteration`. A completion value supplied by `return value` is available in the exception's `args`. A `for` loop treats normal exhaustion as the end of iteration. The completion value does not become a final item.

```python
def series():
    try:
        yield 1
    except ValueError:
        yield 2
    return 7

g = series()
print(next(g))                  # 1
print(g.throw(ValueError()))    # 2
try:
    next(g)
except StopIteration as end:
    print(end.args)             # (7,)
```

<a id="api-generator.close"></a>

`generator.close()`

Request termination. A suspended generator receives `GeneratorExit` and runs its applicable `finally` clauses. Normal closure returns `None`. After closure `next` raises `StopIteration`.

```python
def total():
    value = 0
    while True:
        try:
            delta = yield value
        except ValueError:
            value = 0
        else:
            value += delta

g = total()
print(next(g))              # 0
print(g.send(7))            # 7
print(g.send(-2))           # 5
print(g.throw(ValueError))  # 0
g.close()
```

At the first suspension `delta` is still unbound. `send(7)` completes the assignment, then obtains the updated sum at the following suspension. `throw` transfers control to the handler before the assignment, so the previous increment is not added again.
