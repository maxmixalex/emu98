# 1. Lexical analysis

## Source characters and tokens

The calculator reads a program record one token at a time. A token can represent a variable, digit, punctuation mark, operator or command. Main memory holds calculator token codes. UTF-8 is used for the [source file](basic-files.en.md).

```text
token  ::= single_byte | prefix second_byte
prefix ::= 0x7F | 0xE5 | 0xE6 | 0xE7 | 0xF7 | 0xF9
```

Token count, byte length and display width measure different things. `IfEnd` is one token. The token `CE` for θ uses glyph `E647`. The cube root token `96` occupies two cells, one for the superscript 3 and one for the radical.

## Operators and text

An ASCII hyphen in an expression is interpreted in context. Subtraction takes operands on both sides. Unary minus takes only a right operand. Within quotes the literal character is preserved.

| Character | Code | Example |
| --- | --- | --- |
| `−` | `99` | `A−B` |
| `﹣` | `87` | `﹣A` |
| `-` | `2D` | `"A-B"` |

```basic
5->A:3->B
"A-B"◢
A-B◢
```

The first display contains three characters. The second shows 2. Similarly, a colon inside a string does not separate statements and a subtraction sign in a program name performs no arithmetic.

## Explicit codes

To specify a token exactly, write a form such as `\x{99}` or `\x{F700}`. The braces contain two or four hexadecimal digits. A two-byte code starts with one of the prefixes listed above. A single `00` cannot serve as an instruction. For example, the older list command `\Min(` represents `7F2D`, while the usual spelling `Min(` represents `7F99`.
