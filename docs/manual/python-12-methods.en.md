# 12. Built-in types and methods

## list

These methods mutate a list. Indices start at zero. Negative indices count from the end.

| Call | Effect and return value |
| --- | --- |
| `a.append(x)` | Add one item at the end and return None |
| `a.extend(it)` | Append each yielded item and return None |
| `a.insert(i,x)` | Insert before i and return None |
| `a.pop([i])` | Remove and return item i, defaulting to the last. A bad index raises IndexError. |
| `a.remove(x)` | Remove the first item equal to x. A miss raises ValueError. |
| `a.reverse()`　`a.sort()` | Reverse or sort ascending in place. Both return None. |

```python
a = [3, 1]
a.append([2, 4])
print(a.pop())  # [2, 4]
a.extend([2, 4])
a.sort()
print(a)        # [1, 2, 3, 4]
```

## dict

Keys must be hashable. `d[k]` raises KeyError for a missing key. Avoid changing the key set during iteration.

| Call | Missing key |
| --- | --- |
| `d.get(k[, default])` | Return the default, or None if omitted. Leave d unchanged. |
| `d.setdefault(k, v)` | Insert and return v. An existing key returns its current value. |
| `d.pop(k[, default])` | Return the default or raise KeyError. A present key is removed and its value returned. |

```python
counts = {}
for c in "abba":
    counts[c] = counts.get(c, 0) + 1
print(counts["a"])  # 2
```

## str

Strings are immutable. Methods returning text leave the original string intact.

| Call | Result |
| --- | --- |
| `" a ".strip()` | `"a"` |
| `"a,b".split(",")` | `["a", "b"]` |
| `"-".join(["a","b"])` | `"a-b"` |
| `"ab".find("x")` | −1 |
| `"ab".replace("a","c")` | `"cb"` |
| `"ab".upper()`　`"AB".lower()` | `"AB"`　`"ab"` |

`join` expects strings. Convert numbers using [str](python-11-builtins.en.md) first.

[Table of contents](python.en.md)　[‹ Built-in functions](python-11-builtins.en.md)　[math and random ›](python-13-math.en.md)
