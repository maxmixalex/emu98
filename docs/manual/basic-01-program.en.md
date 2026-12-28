# 1. Programs and archives

```text
program ::= [statement] (separator [statement])*
```

## Names and file formats

Select CASIO BASIC under **Tools → Program editor**. A name occupies **1 to 8 native bytes**. A two-byte symbol takes two positions. Programs reside in the PROGRAM group of main memory.

| Format | Behavior |
| --- | --- |
| `.g1m` | An archive can hold several programs. Choose an entry to edit. Saving retains the other entries. |
| `.bas` | UTF-8 source. Sending encodes it using the calculator token table. |

## Execution order

Separate statements with newlines or colons. Statements on one line run left to right. Commands delimit blocks regardless of indentation. Start a comment with an apostrophe on its own line. An apostrophe in quotes belongs to the string.

```basic
' TRIANGULAR NUMBER
0→S:5→N
For 1→I To N
S+I→S
Next
S◢
```

The first line of code clears S. Summing 1 through 5 produces 15. The display command `◢` waits for EXE. See [For](basic-06-loops.en.md) for counter values.

[Table of contents](basic.en.md)　[Lexical analysis and the token stream ›](basic-02-tokens.en.md)
