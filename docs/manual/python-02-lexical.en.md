# Lines and literals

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

[Contents](python.en.md)　[‹ Files and entry points](python-01-files.en.md)　[Assignment and operators ›](python-03-expressions.en.md)
