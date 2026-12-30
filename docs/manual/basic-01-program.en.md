# 1. Programs and archives

In PRGM mode you can give a sequence of calculations a name and run it again with different data. Programs can prompt for input, use existing variables, read lists and matrices, and display results on the text or graphics screen.

## A first program

Given a principal P and a monthly interest rate R, calculate the balance after one month. Open **Tools → Program editor**, create a Casio BASIC program and name it SAVING.

```basic
"PRINCIPAL"?→P
"RATE %"?→R
P×(1+R÷100)◢
```

![Casio BASIC program editor](images/basic.en.png)

The first line prints a prompt and waits for a number. Enter 1000 and press [[key:EXE]]. Enter 0.5 at the next prompt and press [[key:EXE]]. The interest rate is a percentage, so the expression divides it by 100 before adding the interest to the principal. The final `◢` displays 1005 and suspends execution. Press [[key:EXE]] to continue to the end of the program.

Read `→` as “store the value on the left in the variable on the right”. Type `->` on a computer. On the calculator, insert commands and symbols using the appropriate keys and menus. The editor represents them as calculator [tokens](basic-02-tokens.en.md).

## Compounding the interest

To find the balance after N months, use the closing balance of each month as the principal for the next. Keep the first two prompts and replace the last line with the following statements.

```basic
"MONTHS"?→N
0→I
While I<N
P×(1+R÷100)→P
I+1→I
WhileEnd
P◢
```

Assume N is a nonnegative integer. I counts the completed months. Each time control reaches `While`, P is the balance after exactly I months. If N is zero the very first comparison ends the loop and the original principal is displayed. With the previous inputs the balance after two months is 1010.025.

| Month | New P | New I |
| --- | --- | --- |
| 1 | 1005 | 1 |
| 2 | 1010.025 | 2 |

`Fix 2` only changes the display. If the account rounds to cents each month, round the new balance before advancing I and store the rounded result in P. See [Expressions and assignment](basic-03-values.en.md) for the distinction between display and arithmetic precision.

## Program names and files

PRGM looks up a program by name in the PROGRAM group in main memory. A name occupies 1 to 8 calculator bytes. A two-byte symbol occupies two positions. The host filename can differ from the program name. `Prog "SAVING"` uses the name in main memory.

| Format | Contents |
| --- | --- |
| `.bas` | UTF-8 source, encoded into tokens on transfer. |
| `.g1m` | A collection of main-memory records. Editing one program preserves the other records in the archive. |

> [!NOTE]
> Programs share variables with other programs and calculation modes. A second run starts at the first statement with the previous variable values still in memory. This is why the example initialises I on every run.
