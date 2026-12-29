# 5. Expressions

<a id="section-1"></a>

## 5.1. Atoms and displays

```text
atom    ::= identifier | literal | "(" [expression_list] ")"
          | list_display | dict_display | set_display
list_display ::= "[" [expression_list | comprehension] "]"
comprehension ::= expression "for" target "in" iterable [comp_iter]
comp_iter ::= "for" target "in" iterable [comp_iter] | "if" expression [comp_iter]
```

A name evaluates to the object bound to it. A single parenthesized expression without a comma retains its value. A comma forms a nonempty tuple. `{}` creates an empty dictionary. Use `set()` for an empty set. Comprehension clauses nest from left to right.

```python
print((3), (3,))
pairs = [(x, y) for x in range(3) for y in range(x)]
print(pairs)  # [(1, 0), (2, 0), (2, 1)]
```

<a id="section-2"></a>

## 5.2. Primaries

```text
primary      ::= atom | attributeref | subscription | slicing | call
attributeref ::= primary "." identifier
subscription ::= primary "[" expression_list "]"
slicing      ::= primary "[" [lower] ":" [upper] [":" [step]] "]"
call         ::= primary "(" [arguments] ")"
```

Primary operations can be chained. `a[i].f(x)` evaluates `a[i]`, obtains its attribute `f` and calls it with the value of `x`. Sequence indices start at zero. Negative indices count from the end. Slices exclude the stop position. The default step is 1. A zero step raises `ValueError`.

**Implementation note.** Lists support negative and non-unit steps. Strings, bytes and tuples raise `NotImplementedError` for non-unit steps. For example, `"abcd"[::-1]` fails. The following example reverses a list of characters instead.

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

## 5.3. Arithmetic and shifts

`/` performs true division. `//` rounds the quotient down. A nonzero remainder from `%` has the sign of the divisor. For integers, `x == (x // y) * y + x % y`. A left shift by n multiplies by `2**n` and a right shift uses floor division by that power. A negative shift raises `ValueError`.

For positive `y` the integer remainder is in `0 <= r < y`. For negative `y` it is in `y < r <= 0`. Thus `divmod(7, -3)` gives `(-3, -2)`. A zero divisor raises `ZeroDivisionError`. The floating-point operation [math.fmod](python-13-math.en.md#api-math.fmod) uses a different sign rule.

<a id="section-4"></a>

## 5.4. Comparisons and Boolean operations

Comparisons chain. `a < b <= c` evaluates `b` once and evaluates `c` only if the first comparison succeeds. `in` tests membership. For dictionaries it tests keys.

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

<a id="section-5"></a>

## 5.5. Operators from high to low precedence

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

<a id="section-6"></a>

## 5.6. Evaluation order

The operands of a binary operator are evaluated from left to right. Precedence determines which operands an operator combines. Exponentiation associates to the right. A unary minus on its left is applied after the power. Thus `-2**2` is `-4` and `2**-2` is `0.25`.

A call evaluates the callable before the arguments. For example, `f(g(), h())` looks up `f`, calls `g` and `h` in order and finally calls `f`. Assignment evaluates its right-hand side before writing to any [targets](python-06-statements.en.md#section-1).

<a id="section-7"></a>

## 5.7. Comprehensions and generator expressions

A list comprehension collects all its results. A generator expression in parentheses yields results on demand. Successive `for` clauses nest from left to right. Each `if` filters combinations produced by the preceding clauses.

```python
pairs = [(x, y) for x in [1, 2] for y in [2, 3] if x < y]
print(pairs)  # [(1, 2), (1, 3), (2, 3)]
squares = (x * x for x in range(4))
print(sum(squares), list(squares))  # 14 []
```

The call to `sum` exhausts the iterator. Recreate the generator or retain a list if a second pass is necessary and the data fits in memory.

<a id="section-8"></a>

## 5.8. Bitwise operations

For integers, `x & mask` selects the bits set in the mask, `x | mask` sets them, and `x ^ mask` toggles them. Bitwise inversion satisfies `~x == -x - 1`. To keep just the low eight bits, apply `& 0xff` after inversion.

A packed field with width `w` starting at bit `k` can be read as `(value >> k) & ((1 << w) - 1)`. Clearing the field before writing it avoids leaving old bits set. The example replaces bits 2 through 4 of a byte, counting bit 0 as the least significant bit.

```python
value = 0xff
mask = 7 << 2
value = (value & ~mask) | (2 << 2)
print(hex(value))         # 0xeb
print((value >> 2) & 7)   # 2
```
