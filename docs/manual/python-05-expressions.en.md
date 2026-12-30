# 6. Expressions

<a id="section-1"></a>

## 6.1. Atoms and displays

Atoms are the basic constituents of expressions. The simplest atoms are names, built-in constants and literals. More complex atoms are enclosed in paired delimiters. The syntax for constructing a list, set or dictionary is called a display.

```text
atom    ::= identifier | literal | "(" [expression_list] ")"
          | list_display | dict_display | set_display
list_display ::= "[" [expression_list | comprehension] "]"
comprehension ::= expression "for" target "in" iterable [comp_iter]
comp_iter ::= "for" target "in" iterable [comp_iter] | "if" expression [comp_iter]
```

A name evaluates to the object bound to it. A single parenthesized expression without a comma retains its value. A comma forms a nonempty tuple. `{}` creates an empty dictionary. Use [`set()`](python-11-builtins.en.md#api-set) for an empty set. Comprehension clauses nest from left to right.

```python
print((3), (3,))
pairs = [(x, y) for x in range(3) for y in range(x)]
print(pairs)  # [(1, 0), (2, 0), (2, 1)]
```

Braces delimit both set and dictionary displays. Empty braces always create an empty dictionary.

```text
set_display  ::= "{" (expression_list | comprehension) "}"
dict_display ::= "{" [pairs | dict_comp] "}"
pairs        ::= pair ("," pair)* [","]
pair         ::= expression ":" expression
dict_comp    ::= pair comp_for
```

A dictionary display separates key and value with a colon. Entries for the same key are applied successively, retaining the last value. A set display retains distinct elements. Lists retain all items in their original order.

```python
values = [2, 3, 2]
print([n*n for n in values])       # [4, 9, 4]
print(sorted({n*n for n in values}))  # [4, 9]
last = {values[i]: i for i in range(len(values))}
print(last[2], last[3])            # 2 1
```

Unpacking in container displays such as `[*seq]` and `{**d}` is unavailable. Use `list(seq)` or `dict(d)` to make a shallow copy. To merge dictionaries, call [update](python-12-methods.en.md#api-dict.update) on a copy of the first dictionary for each remaining mapping.

<a id="section-2"></a>

## 6.2. Primaries

```text
primary      ::= atom | attributeref | subscription | slicing | call
attributeref ::= primary "." identifier
subscription ::= primary "[" expression_list "]"
slicing      ::= primary "[" [lower] ":" [upper] [":" [step]] "]"
call         ::= primary "(" [arguments] ")"
```

Primary operations can be chained. `a[i].f(x)` evaluates `a[i]`, obtains its attribute `f` and calls it with the value of `x`. Sequence indices start at zero. Negative indices count from the end. Slices exclude the stop position. The default step is 1. A zero step raises [`ValueError`](python-12-types-exceptions.en.md#api-ValueError).

**Implementation note.** Lists support negative and non-unit steps. Strings, bytes and tuples raise [`NotImplementedError`](python-12-types-exceptions.en.md#api-NotImplementedError) for non-unit steps. For example, `"abcd"[::-1]` fails. The following example reverses a list of characters instead.

```python
a = "abcd"
print(a[1:3], a[-1])  # bc d
letters = list(a)
print("".join(letters[::-1]))  # dcba
```

For a positive step the omitted bounds select the beginning and the end. For a negative step iteration starts at the last item and proceeds toward a position just before the first item. An explicit negative bound is first interpreted relative to the length. In particular, an omitted stop and a stop of `-1` have different meanings on a reversed list.

```python
s = [10, 20, 30, 40]
print(s[3::-1])    # [40, 30, 20, 10]
print(s[3:-1:-1])  # []
print(s[-8:9:2])   # [10, 30]
```

<a id="section-3"></a>

## 6.3. Arithmetic and shifts

`/` performs true division. `//` rounds the quotient down. A nonzero remainder from `%` has the sign of the divisor. For integers, `x == (x // y) * y + x % y`. A left shift by n multiplies by `2**n` and a right shift uses floor division by that power. A negative shift raises [`ValueError`](python-12-types-exceptions.en.md#api-ValueError).

For positive `y` the integer remainder is in `0 <= r < y`. For negative `y` it is in `y < r <= 0`. Thus `divmod(7, -3)` gives `(-3, -2)`. A zero divisor raises [`ZeroDivisionError`](python-12-types-exceptions.en.md#api-ZeroDivisionError). The floating-point operation [math.fmod](python-13-math.en.md#api-math.fmod) uses a different sign rule.

**Power and unary operations**　On the left of `**`, exponentiation binds more tightly than unary minus. On the right a signed factor is allowed. `-2**2` gives −4, `(-2)**2` gives 4 and `2**-2` gives 0.25. Powers group from right to left, so `2**3**2` means `2**(3**2)`. Grouping determines the expression structure. The operands themselves are still evaluated from left to right.

<a id="section-4"></a>

## 6.4. Comparisons and Boolean operations

Comparisons share a single precedence level below arithmetic, shifts and bitwise operations. They can be chained arbitrarily. For example, `x < y <= z` is equivalent to `x < y and y <= z` except that `y` is evaluated only once. In both forms, `z` is not evaluated if `x < y` is false.

Only adjacent operands are compared. The chain `x < y > z` implies no relationship between `x` and `z`. The operators `in` and `not in` test membership. For dictionaries, they test the keys.

The Boolean operators `and` and `or` return the last operand evaluated. `not` always returns a Boolean. The conditional expression `x if test else y` evaluates `test` first and evaluates only the selected branch.

```python
print(-7 // 3, -7 % 3)  # -3 2
values = []
print(values and values[0])  # []
print(10 if not values else values[0])  # 10
```

`x or default` replaces every false value, including an empty string, zero and an empty list. To replace only a missing result use `default if x is None else x`. Chaining two comparisons is equivalent to joining their truth tests with `and` while saving the middle operand. The difference is observable if computing that operand consumes input or advances an iterator.

```python
it = iter([5, 8])
print(0 < next(it) < 10)  # True
print(next(it))           # 8
```

**Equality, ordering and identity**　Numbers compare by value, so `1 == 1.0` is true. Lists and tuples are different sequence types. `[1] == (1,)` is false despite the equal items. Ordering this pair with `<` raises [`TypeError`](python-12-types-exceptions.en.md#api-TypeError). Lists compare lexicographically. The first unequal pair determines the order. A proper prefix comes first.

For sets `<` means proper inclusion. Two distinct sets can be incomparable, making `a < b`, `a == b` and `a > b` all false. To order sets by cardinality use `sorted(groups, key=len)`.

`is` and `is not` compare identities only. Use `==` or `!=` to compare the values of numbers and strings independently of any object reuse.

<a id="section-5"></a>

## 6.5. Operators from high to low precedence

| Form | Meaning |
| --- | --- |
| `f(x)`　`a[i]`　`a.x` | Call, subscript, attribute |
| `**` | Power, groups from the right |
| `+x`　`-x`　`~x` | Positive, negative, bitwise inversion |
| `*`　`/`　`//`　`%` | Product, division, floor division, remainder |
| `+`　`-` | Addition and subtraction |
| `<<`　`>>` | Left and right shift |
| Bit operations | AND, XOR, OR in descending order |
| `<`　`<=`　`==`　`!=`　`>`　`>=` | Compare, same level as in, not in, is, is not |
| `not`　`and`　`or` | Logical tests in descending order |
| `x if test else y` | Evaluate only the chosen branch |

Bitwise AND, XOR and OR use `&`, `^` and `|`.

A [`lambda`](python-08-functions.en.md#section-4) expression has lower precedence than a conditional expression. `lambda x: x if x > 0 else 0` yields a function that tests its argument when called. To select one of two functions immediately, use `f if enabled else g`.

<a id="section-6"></a>

## 6.6. Evaluation order

Python evaluates expressions from left to right. In an assignment, the right-hand side is evaluated before the targets on the left.

Binding determines how operands are grouped. Exponentiation binds more tightly than a unary operator to its left and less tightly than a unary operator to its right. Thus `-2**2` means `-(2**2)` and yields `-4`, whereas `2**-2` means `2**(-2)` and yields `0.25`.

A call evaluates the callable before the arguments. For example, `f(g(), h())` looks up `f`, calls `g` and `h` in order and finally calls `f`. Assignment evaluates its right-hand side before writing to any [targets](python-06-statements.en.md#section-1).

The three calls below run in source order. The inner exponentiation cannot start until all three operands have been produced. Left-to-right evaluation therefore coexists with right grouping.

```python
seen = []
def term(x):
    seen.append(x)
    return x

answer = term(2) ** term(3) ** term(1)
print(seen)    # [2, 3, 1]
print(answer)  # 8
```

**Dictionary displays**　Entries are evaluated in source order. Within a `key: value` pair the calculator evaluates the value before the key. The order matters when both expressions draw from the same iterator.

```python
items = iter([1, 2, 3, 4])
d = {next(items): next(items), next(items): next(items)}
print(d[2], d[4])  # 1 3
```

To read in key, value order, perform `key = next(items)` and `value = next(items)` first, followed by `d[key] = value`. This also identifies the step that raises [`StopIteration`](python-12-types-exceptions.en.md#api-StopIteration) if there is a final key without a value.

<a id="section-7"></a>

## 6.7. Comprehensions and generator expressions

A list comprehension collects all its results. A generator expression in parentheses yields results on demand. Successive [`for`](python-07-flow.en.md#section-2) clauses nest from left to right. Each [`if`](python-07-flow.en.md#section-1) filters combinations produced by the preceding clauses.

```python
pairs = [(x, y) for x in [1, 2] for y in [2, 3] if x < y]
print(pairs)  # [(1, 2), (1, 3), (2, 3)]
squares = (x * x for x in range(4))
print(sum(squares), list(squares))  # 14 []
```

The call to [`sum`](python-11-builtins.en.md#api-sum) exhausts the iterator. Recreate the generator or retain a list if a second pass is necessary and the data fits in memory.

The iterable expression in the first `for` is evaluated once. Each following `for` evaluates its iterable for a particular choice of the variables in the preceding clauses. The inner bounds can therefore refer to an outer variable. Moving a filter outward can also reduce the number of evaluations of the inner iterable.

```python
n = 4
pairs = [(i, j) for i in range(n)
         if i % 2 == 0
         for j in range(i)]
print(pairs)  # [(2, 0), (2, 1)]
```

For `i` equal to 0 the filter passes, but `range(0)` is empty and contributes no items. With 1 or 3 the inner [`range`](python-11-builtins.en.md#api-range) is never evaluated. Putting the `if` last gives the same result but evaluates the condition once per pair `(i, j)`.

<a id="section-8"></a>

## 6.8. Bitwise operations

For integers, `x & mask` selects the bits set in the mask, `x | mask` sets them, and `x ^ mask` toggles them. Bitwise inversion satisfies `~x == -x - 1`. To keep just the low eight bits, apply `& 0xff` after inversion.

A packed field with width `w` starting at bit `k` can be read as `(value >> k) & ((1 << w) - 1)`. Clearing the field before writing it avoids leaving old bits set. The example replaces bits 2 through 4 of a byte, counting bit 0 as the least significant bit.

```python
value = 0xff
mask = 7 << 2
value = (value & ~mask) | (2 << 2)
print(hex(value))         # 0xeb
print((value >> 2) & 7)   # 2
```

<a id="section-9"></a>

## 6.9. Expression lists

```text
expression_list ::= expression ("," expression)* [","]
```

Expressions in a list are evaluated from left to right. On the right of an assignment or after [`return`](python-06-statements.en.md#section-6), an expression list containing at least one comma yields a tuple. Its length is the number of expressions.

In a call, commas normally separate arguments. `f(1, 2)` passes two integers, `f((1, 2))` one pair and `f((1,))` a one-item tuple. In `f(1,)` the comma ends the argument list, so the argument is an integer.

A comma in a subscription groups expressions into a single key. A dictionary keyed by integer pairs can use this syntax for a sparse table. A list requires an integer or slice. Index a nested list with two successive subscriptions.

```python
cells = {(0, 1): 7, (2, 3): 5}
print(cells[0, 1])          # 7
print(cells.get((1, 0), 0))  # 0
rows = [[3, 7], [4, 5]]
print(rows[0][1])           # 7
```

A single-argument call and a single-item tuple are particularly easy to confuse. The statement `return value,` wraps `value` in a tuple. A caller writing `item, = f()` unpacks the return value, requiring exactly one item. Omitting the comma before the equals sign binds `item` to the entire return value.
