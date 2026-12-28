# 9. Text input and output

```text
prompt ::= [string] "?" "→" target
write  ::= "Locate" column "," row "," expression
key    ::= "Getkey"
```

## Input and display

| Form | Behavior |
| --- | --- |
| `"N"?→A` | Prompt, wait for a number or expression, then store the value in A. |
| `"READY"` | Print a line on the text screen. |
| `A◢` | Display A and wait for EXE. |
| `ClrText` | Clear the text screen. |
| `Locate 3,2,A` | Show A at column 3, row 2. |

For `Locate column,row,item`, columns run from **1 to 21** and rows from **1 to 7** starting at the upper left. The item can be text or a numeric expression. Erase leftover characters before replacing longer text. The graphics command [Text](basic-12-graphics.en.md) reverses the coordinates.

## Getkey

Getkey returns 0 when no key is down. A held key can yield repeated codes. This example waits for release, then polls for the next nonzero key code.

```basic
While Getkey≠0
WhileEnd
Do
Getkey→K
LpWhile K=0
ClrText
Locate 1,1,"KEY"
Locate 5,1,K
K◢
```

[Table of contents](basic.en.md)　[‹ Subprograms and termination](basic-08-calls.en.md)　[Lists and matrices ›](basic-10-arrays.en.md)
