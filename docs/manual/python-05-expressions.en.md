# 5. Expressions

```text
primary    ::= atom | primary "." name | primary "[" subscript "]" | call
power      ::= primary ["**" factor]
factor     ::= ("+" | "-" | "~") factor | power
comparison ::= bitwise_or (comp_operator bitwise_or)*
expression ::= or_test ["if" or_test "else" expression] | lambda_expr
```

## Binding and unpacking

`name = expr` binds the result to the name. An attribute or a mutable item can also be a target. Multiple targets unpack an iterable. Evaluate all expressions on the right before assigning from left to right.

```python
a, b = 2, 5
a, b = b, a
a += 1
print(a, b)  # 6 2
```

Augmented assignments such as `+=`, `-=` and `*=` store the result back into the target. On a list, `+=` extends the existing object.

## Operators from high to low precedence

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

Bitwise AND, XOR and OR use `&`, `^` and `|`. The right side of a power accepts a unary minus. Thus `-2**2` is −4 and `2**-2` is 0.25.

## Truth and short circuits

False, None, zero, empty strings and empty containers test false. `a and b` returns a immediately if a is false. `a or b` returns a immediately if a is true. Otherwise they return b. Chain comparisons as in `0 <= x < 128`. Use `is None` for identity and `==` for value equality.

## Evaluation order

The operands of a binary operator are evaluated from left to right. Precedence determines which operands an operator combines. Exponentiation associates to the right. A unary minus on its left is applied after the power. Thus `-2**2` is `-4` and `2**-2` is `0.25`.

In `a < b <= c` the middle operand is evaluated once. If the first comparison fails, `c` is never evaluated. `is` compares identity. `==` compares values.

[Table of contents](python.en.md)　[‹ Execution model and name binding](python-04-scope.en.md)　[Simple statements ›](python-06-statements.en.md)
