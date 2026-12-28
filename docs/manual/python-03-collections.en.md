# 3. Data model and containers

```text
tuple_display ::= "(" [expression "," [expression_list]] ")"
list_display  ::= "[" [expression_list | comprehension] "]"
dict_display  ::= "{" [pair ("," pair)* [","]] "}"
pair          ::= expression ":" expression
slice         ::= [lower] ":" [upper] [":" [step]]
```

## Choosing a container

| Form | Behavior |
| --- | --- |
| `"abc"` | Immutable string. `"a,b".split(",")` produces two items. |
| `(1,)` | A one-item tuple needs a comma. Tuples are immutable. |
| `[2, 3]` | Mutable list. append adds at the end. pop removes and returns an item. |
| `{"x": 2}` | A dictionary maps unique keys to values. Use `{}` for an empty one. |
| `{2, 3}` | A set removes duplicates. Use `set()` for an empty one. |

## Indices and slices

Sequences start at index 0. Index −1 selects the final item. len counts items. `a[start:stop:step]` includes start and excludes stop. Step defaults to 1 and cannot be 0. Prefer slices without an explicit step on older MicroPython builds.

## Sharing and shallow copies

`b = a` shares a list. `a[:]` copies the outer list and shares its items. Reading a missing dictionary key raises KeyError. Use get to provide a default.

```python
a = [2, 3, 5]
b = a[:]
b.append(7)
rec = {"last": b[-1]}
print(len(a), rec.get("last", 0))  # 3 7
```

## Identity and mutability

A tuple fixes its references at construction. It can still refer to a mutable object. Repetition copies references, so every row of `[[0] * 3] * 2` names the same list. A comprehension creates independent rows.

```python
grid = [[0] * 3 for row in range(2)]
grid[0][1] = 1
print(grid[1][1])  # 0
```

[Table of contents](python.en.md)　[‹ Lexical analysis](python-02-lexical.en.md)　[Execution model and name binding ›](python-04-scope.en.md)
