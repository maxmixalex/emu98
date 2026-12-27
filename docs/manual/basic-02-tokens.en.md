# Tokens and character codes

One command can display several characters yet occupy just one or two bytes. The If and List tokens include a trailing space. Preserve case and spacing or use **Insert command**. Arrow keys, Backspace and Delete operate on whole tokens.

## Keyboard notation

| Type in an expression | Native form |
| --- | --- |
| `->`　`=>` | `→`　`⇒` |
| `<=`　`>=` | `≤`　`≥` |
| `!=` or `<>` | `≠` |
| `*`　`/`　`^` | Multiply, divide, raise to a power |

Use **Ω…** to look up a glyph or code. The editor uses calculator glyphs when it can read the font from the current ROM.

## Three horizontal marks

| Token | Byte | Use |
| --- | --- | --- |
| `−` | 99 | Binary subtraction in `A−B` |
| `﹣` | 87 | Unary negation in `﹣A` |
| `-` | 2D | Literal hyphen in quotes |

An ASCII hyphen in an expression selects an operator by context. Quoted characters stay literal. In `Prog "−−ITOS"` the target name must start with two 99 bytes. Width normalization in other editors can change a name.

## Explicit codes

Use exactly two or four hexadecimal digits as in `\x{99}` and `\x{F700}`. The first byte of a pair is 7F, E5, E6, E7, F7 or F9. A single 00 is invalid as an instruction. The legacy minimum command 7F2D uses `\Min(`. Plain `Min(` encodes 7F99.

[Contents](basic.en.md)　[‹ Programs and files](basic-01-program.en.md)　[Values and operators ›](basic-03-values.en.md)
