# Text screen and keyboard

## Input and display

`?→target` requests input and may be preceded by a prompt string. Enter an expression and press [[key:EXE]] to store its result. A string on its own displays a line of text. Append `◢` to pause after displaying a result.

```basic
"WIDTH"?→W
"HEIGHT"?→H
"AREA"
W×H◢
```

## ClrText and Locate

`ClrText` clears the text screen. `Locate column,row,item` writes a string or expression value at a character position. Columns run from 1 to 21 from the left and rows from 1 to 7 from the top. Clear a field with spaces before overwriting a longer value with a shorter one.

```basic
ClrText
Locate 1,1,"COUNT"
For 9→I To 1 Step -1
Locate 8,1,I
Next
```

## Getkey

`Getkey` reads the current key code or 0 if no key is down. Holding a key can produce the same code repeatedly. Wait for the old key to be released and then for a new nonzero code to read one press at a time.

```basic
While Getkey≠0
WhileEnd
Do
Getkey→K
LpWhile K=0
K◢
```

On the standard keyboard [[key:LEFT]], [[key:RIGHT]] and [[key:EXIT]] return 38, 27 and 47 respectively.
