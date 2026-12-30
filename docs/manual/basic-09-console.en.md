# 9. Text input and output

Use `?` to wait for a reading, or poll `Getkey` in a loop to update the display as keys are pressed. An input prompt accepts an expression. Each call to `Getkey` gives a single key code.

## Input and display

```text
?→target
"prompt"?→target
expression◢
```

`?` suspends execution and displays a question mark after the optional prompt. Type one value or expression and press [[key:EXE]]. The calculator evaluates it before assigning the result to the target. A response cannot contain multiple statements joined by `:`.

`◢` displays the immediately preceding result and waits for [[key:EXE]]. A string on a line by itself writes text. A line break or `:` alone lets execution proceed.

```basic
"LENGTH"?→A
"WIDTH"?→B
"AREA"
A×B◢
"PERIMETER"
2×(A+B)◢
```

Enter `3+2` and `4`. At the first output pause, `A` and `B` hold 5 and 4 and the area is 20. Continuing gives a perimeter of 18. Use [Locate](basic-09-console.en.md#section-3) to place both results on the screen at once.

## Getkey

`Getkey` returns immediately. It gives 0 with no key pressed. Holding a key can yield the same nonzero code on successive reads. When testing several alternatives, store one reading in a variable so that the key cannot change between tests.

| Key | Code |
| --- | --- |
| [[key:F1]]  [[key:F2]]  [[key:F3]]  [[key:F4]]  [[key:F5]]  [[key:F6]] | 79, 69, 59, 49, 39, 29 |
| [[key:LEFT]]  [[key:RIGHT]] | 38, 27 |
| [[key:UP]]  [[key:DOWN]] | 28, 37 |
| [[key:EXIT]]  [[key:EXE]] | 47, 31 |

This example waits for the key used to start the program to be released, then waits for a new press. `K` retains the nonzero reading.

```basic
While Getkey≠0
WhileEnd
Do
Getkey→K
LpWhile K=0
K◢
```

## Locate

```text
Locate column,row,item
```

The text screen has 21 columns and 7 rows. Its upper left corner is `(1,1)`, column first. `item` may be text, a value or a numeric expression. `Locate` overwrites the cells occupied by its output. Writing `9` over `10` leaves the old `0` in the next cell.

`ClrText` clears the text screen. To refresh just one field, overwrite it with spaces first. On the graph screen [Text](basic-12-graphics.en.md#section-2) uses pixels and takes the row first.

## Counting a press once

```basic
ClrText
0→N
Locate 1,1,"LEFT -   RIGHT +"
Do
Locate 1,3,"         "
Locate 1,3,N
While Getkey≠0
WhileEnd
Do
Getkey→K
LpWhile K=0
K=38⇒N-1→N
K=27⇒N+1→N
LpWhile K≠47
```

Press [[key:LEFT]] to subtract one, [[key:RIGHT]] to add one and [[key:EXIT]] to leave. Each pass clears the old reading and waits for the key to come up. Moving the release loop ahead of the outer loop allows a held arrow to repeat.
