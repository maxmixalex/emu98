# 2. Lexical analysis and the token stream

## From source to program

```text
token   ::= single_byte | prefix second_byte
prefix  ::= 0x7F | 0xE5 | 0xE6 | 0xE7 | 0xF7 | 0xF9
```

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

## Token identity

A printed character, an encoded command and a display cell are distinct units. `IfEnd` occupies one token. The theta variable is stored as `0xCE` and drawn from cell `0xE647`. The cube-root token `0x96` draws a superscript three and a radical in two cells. Editing either cell replaces the entire token.

## Commands and strings

```basic
3→A
"A+1"◢
A+1◢
```

The first display statement prints the three characters A, + and 1. The second reads A, performs an addition and displays 4. Quoting also changes the meaning of a colon. In `"A:B"` the colon belongs to the string.

Outside a string a single quote introduces a comment. A separate comment line keeps the following operation on a line of its own in the calculator listing. Indentation is a property of the listing. Commands such as `Then`, `IfEnd` and `Next` delimit the blocks.

## Exchanging source

A text listing uses ordinary spellings for unambiguous tokens. An explicit escape preserves the original bytes when two tokens look the same. This also matters for program names. If a copied `Prog` statement raises Go ERROR, check that the target exists in main memory and compare the bytes of its [name](basic-08-calls.en.md).
