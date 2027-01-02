# Program names, source files and main memory

## Program names

PRGM lists records from the PROGRAM group of main memory by name. A program called `circle-area.bas` on the computer might be called `CIRCLE` on the calculator. Call it from another program with `Prog "CIRCLE"`. After renaming it, update the [Prog statements](basic-08-calls.en.md) that refer to that name.

A name occupies 1 to 8 calculator bytes. A two-byte symbol takes two positions. When a call fails to find its target, compare the name with the PRGM entry. Pay particular attention to hyphens, subtraction signs and unary minus signs. The [token table](basic-files.en.md#section-5) assigns a different code to each of these similar shapes.

## File formats

| File | Contents | Typical use |
| --- | --- | --- |
| `.bas` | UTF-8 text | Editing, comparing revisions and exchanging source |
| `.g1m` / `.g2m` | A collection of main memory records | Preserving names and token encodings and transferring data such as lists alongside a program |

Drop the file into the editor. Choose a program from the archive tree on the left to open it in a tab. Writing the record back preserves the other entries. Saving as source gives you only the current program. If it calls another program with `Prog` or reads from a particular list, transfer those records as well.

## Running on the calculator

An existing copy on the calculator can change independently of the file on the computer. Check the destination name before sending the program. Run it in PRGM or press F5 in the editor to start [debugging](basic-15-debug.en.md).

## Source characters and tokens

The calculator reads a program record one token at a time. A token can represent a variable, digit, punctuation mark, operator or command. Main memory holds calculator token codes. UTF-8 is used for the [source file](basic-files.en.md#section-2).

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
