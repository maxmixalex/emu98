# 2. Lexical analysis

```text
identifier ::= (letter | "_") (letter | digit | "_")*
integer    ::= decimal | binary | octal | hexadecimal
float      ::= pointfloat [exponent] | decimal exponent
exponent   ::= ("e" | "E") ["+" | "-"] digit+
comment    ::= "#" non_newline*
```

## Names and indentation

Names are case-sensitive. Use letters, digits and underscores, with a letter or underscore first. Reserved words cannot be names. Outside a string, `#` starts a comment to the end of the line.

End a compound header with a colon. Use consistent indentation for its suite. A dedent ends that suite. Prefer four spaces per level. Expressions inside parentheses, brackets or braces can span physical lines.

```python
points = [2, 3,
          5, 7]
if points:
    print(sum(points))  # 17
```

## Literal forms

| Type | Example | Meaning |
| --- | --- | --- |
| int | `10`　`0b1010`　`0o12`　`0xA` | Each equals decimal 10 |
| float | `1.5`　`2e-3` | Decimal and exponent notation |
| bool | `True`　`False` | Truth values |
| str | `'ABC'`　`"ABC"` | Single or double quotes. Triple quotes allow newlines. |
| None | `None` | Singleton representing absence of a value |

A backslash introduces an escape. Use `\n` for a newline, `\t` for a tab and `\\` for a literal backslash.

## Logical lines

Brackets permit implicit line continuation. Newlines inside an open pair of brackets do not terminate a statement. A backslash at the end of a physical line joins it to the next line. Leading spaces establish indentation only at the start of a logical line.

```python
total = (10 + 20
         + 30)
print("total={}".format(total))
```

An f-string and a named expression (`:=`) both raise `SyntaxError` in the tested interpreters. Use `str.format` and a separate assignment.

[Table of contents](python.en.md)　[‹ Source files and the execution environment](python-01-files.en.md)　[Data model and containers ›](python-03-collections.en.md)
